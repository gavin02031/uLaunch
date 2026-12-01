#include <ul/menu/ui/ui_MenuApplication.hpp>
#include <cstdio>
#include <atomic>
#include <ul/menu/smi/smi_Commands.hpp>

extern ul::menu::ui::GlobalSettings g_GlobalSettings;
extern ul::menu::ui::MenuApplication::Ref g_MenuApplication;

namespace ul::menu::ui {
    namespace {
        const char *HistoryPath() {
            return g_GlobalSettings.ams_is_emummc?"sdmc:/glassnx/glassnx-emu.alerts":"sdmc:/glassnx/glassnx-sys.alerts";
        }
        void ReadHistory(std::vector<std::string> &out) {
            auto fp=fopen(HistoryPath(),"rb");if(!fp)return;
            unsigned count=0;
            if(fread(&count,sizeof(count),1,fp)==1 && count<=24)for(unsigned i=0;i<count;i++){
                unsigned len=0;if(fread(&len,sizeof(len),1,fp)!=1||len==0||len>2048)break;
                std::string item(len,'\0');if(fread(item.data(),1,len,fp)!=len)break;
                out.push_back(item);
            }
            fclose(fp);
        }
        void WriteHistory(const std::vector<std::string> &history) {
            const std::string temp=std::string(HistoryPath())+".tmp";
            auto fp=fopen(temp.c_str(),"wb");if(!fp)return;
            unsigned count=static_cast<unsigned>(history.size());bool ok=fwrite(&count,sizeof(count),1,fp)==1;
            for(const auto &item:history){unsigned len=static_cast<unsigned>(item.size());if(fwrite(&len,sizeof(len),1,fp)!=1||fwrite(item.data(),1,len,fp)!=len)ok=false;}
            if(fclose(fp)!=0)ok=false;
            if(ok && rename(temp.c_str(),HistoryPath())==0)return;
            remove(temp.c_str());
        }
    }

    namespace {

        std::queue<smi::MenuMessageContext> g_PendingInitialMessageQueue;
        std::atomic<bool> g_WakePending{false};
        std::atomic<u64> g_PrepareSleepToken{0};
        
    }

    std::string GetLanguageString(const std::string &name) {
        return cfg::GetLanguageString(g_GlobalSettings.main_lang, g_GlobalSettings.default_lang, name);
    }

    void OnMessage(const smi::MenuMessageContext &msg_ctx) {
        // Wake events bypass the per-layout queue; all UI mutations stay on the render thread.
        if(msg_ctx.msg==smi::MenuMessage::PrepareSleepScreen){g_PrepareSleepToken.store(msg_ctx.prepare_sleep.token,std::memory_order_release);return;}
        if(msg_ctx.msg==smi::MenuMessage::FinishedSleep){g_WakePending.store(true,std::memory_order_release);return;}
        auto ptr = g_MenuApplication->GetLayout<IMenuLayout>();
        if(ptr == nullptr) {
            UL_LOG_WARN("[MenuApplication] Layout not ready, queuing message of type %d for later processing...", (u32)msg_ctx.msg);
            g_PendingInitialMessageQueue.push(msg_ctx);
        }
        else {
            UL_LOG_INFO("[MenuApplication] Forwarding message of type %d to layout...", (u32)msg_ctx.msg);
            ptr->NotifyMessageContext(msg_ctx);    
        }        
    }

    MenuBgmEntry &MenuApplication::GetCurrentMenuBgm() {
        switch(this->loaded_menu) {
            case MenuType::Main:
                return g_GlobalSettings.main_menu_bgm;
            case MenuType::Startup:
                return g_GlobalSettings.startup_menu_bgm;
            case MenuType::Themes:
                return g_GlobalSettings.themes_menu_bgm;
            case MenuType::Settings:
                return g_GlobalSettings.settings_menu_bgm;
            case MenuType::Lockscreen:
                return g_GlobalSettings.lockscreen_menu_bgm;
        }

        UL_ASSERT_FAIL("Invalid current menu?");
    }

    void MenuApplication::EnsureLayoutCreated(const MenuType type) {
        switch(type) {
            case MenuType::Startup:
                if(this->startup_menu_lyt == nullptr) {
                    this->startup_menu_lyt = StartupMenuLayout::New();
                    this->startup_menu_lyt->LoadSfx();
                    TryParseBgmEntry("startup_menu", "Startup", g_GlobalSettings.startup_menu_bgm);
                }
                break;
            case MenuType::Main:
                if(this->main_menu_lyt == nullptr) {
                    this->main_menu_lyt = MainMenuLayout::New();
                    this->main_menu_lyt->LoadSfx();
                    TryParseBgmEntry("main_menu", "Main", g_GlobalSettings.main_menu_bgm);
                    this->main_menu_lyt->Initialize();
                }
                break;
            case MenuType::Themes:
                if(this->themes_menu_lyt == nullptr) {
                    this->themes_menu_lyt = ThemesMenuLayout::New();
                    this->themes_menu_lyt->LoadSfx();
                    TryParseBgmEntry("themes_menu", "Themes", g_GlobalSettings.themes_menu_bgm);
                }
                break;
            case MenuType::Settings:
                if(this->settings_menu_lyt == nullptr) {
                    this->settings_menu_lyt = SettingsMenuLayout::New();
                    this->settings_menu_lyt->LoadSfx();
                    TryParseBgmEntry("settings_menu", "Settings", g_GlobalSettings.settings_menu_bgm);
                }
                break;
            case MenuType::Lockscreen:
                if(this->lockscreen_menu_lyt == nullptr) {
                    this->lockscreen_menu_lyt = LockscreenMenuLayout::New();
                    this->lockscreen_menu_lyt->LoadSfx();
                    TryParseBgmEntry("lockscreen_menu", "Lockscreen", g_GlobalSettings.lockscreen_menu_bgm);
                }
                break;
        }
    }

    void MenuApplication::OnLoad() {
        UL_LOG_INFO("MenuApplication::OnLoad start...");
        const auto time = std::chrono::system_clock::now();

        #define _LOG_SOFAR(kind) UL_LOG_INFO("MenuApplication::OnLoad -> " kind ", so far took %lld ms", std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now() - time).count());

        ReadHistory(this->glassnx_notifications);
        this->launch_failed = false;
        this->pending_gc_mount_rc = ResultSuccess;
        this->needs_app_records_reload = false;
        this->needs_app_entries_reload = false;
        memset(this->chosen_hb, 0, sizeof(this->chosen_hb));
        this->verify_finished_app_id = 0;
        this->verify_rc = ResultSuccess;
        this->verify_detail_rc = ResultSuccess;
        this->active_theme_load_rc = ResultSuccess;
        this->active_theme_outdated = false;

        this->startup_menu_lyt = nullptr;
        this->main_menu_lyt = nullptr;
        this->themes_menu_lyt = nullptr;
        this->settings_menu_lyt = nullptr;
        this->lockscreen_menu_lyt = nullptr;

        // TODO: customize
        this->SetFadeAlphaIncrementStepCount(FastFadeAlphaIncrementSteps);

        InitializeResources();

        _LOG_SOFAR("done initializing resources");

        InitializeScreenCaptures(this->start_mode);

        _LOG_SOFAR("done screen capture buffers");

        // BGM

        bool global_bgm_loop;
        if(TryGetBgmValue("bgm_loop", global_bgm_loop)) {
            g_GlobalSettings.main_menu_bgm.bgm_loop = global_bgm_loop;
            g_GlobalSettings.startup_menu_bgm.bgm_loop = global_bgm_loop;
            g_GlobalSettings.themes_menu_bgm.bgm_loop = global_bgm_loop;
            g_GlobalSettings.settings_menu_bgm.bgm_loop = global_bgm_loop;
            g_GlobalSettings.lockscreen_menu_bgm.bgm_loop = global_bgm_loop;
        }

        u32 global_bgm_fade_in_ms;
        if(TryGetBgmValue("bgm_fade_in_ms", global_bgm_fade_in_ms)) {
            g_GlobalSettings.main_menu_bgm.bgm_fade_in_ms = global_bgm_fade_in_ms;
            g_GlobalSettings.startup_menu_bgm.bgm_fade_in_ms = global_bgm_fade_in_ms;
            g_GlobalSettings.themes_menu_bgm.bgm_fade_in_ms = global_bgm_fade_in_ms;
            g_GlobalSettings.settings_menu_bgm.bgm_fade_in_ms = global_bgm_fade_in_ms;
            g_GlobalSettings.lockscreen_menu_bgm.bgm_fade_in_ms = global_bgm_fade_in_ms;
        }

        u32 global_bgm_fade_out_ms;
        if(TryGetBgmValue("bgm_fade_out_ms", global_bgm_fade_out_ms)) {
            g_GlobalSettings.main_menu_bgm.bgm_fade_out_ms = global_bgm_fade_out_ms;
            g_GlobalSettings.startup_menu_bgm.bgm_fade_out_ms = global_bgm_fade_out_ms;
            g_GlobalSettings.themes_menu_bgm.bgm_fade_out_ms = global_bgm_fade_out_ms;
            g_GlobalSettings.settings_menu_bgm.bgm_fade_out_ms = global_bgm_fade_out_ms;
            g_GlobalSettings.lockscreen_menu_bgm.bgm_fade_out_ms = global_bgm_fade_out_ms;
        }

        _LOG_SOFAR("done loading bgm");

        // UI

        const auto toast_text_clr = GetRequiredUiValue<pu::ui::Color>("toast_text_color");
        const auto toast_base_clr = GetRequiredUiValue<pu::ui::Color>("toast_base_color");

        auto notif_toast_text = pu::ui::elm::TextBlock::New(0, 0, "...");
        notif_toast_text->SetFont(pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Medium));
        notif_toast_text->SetColor(toast_text_clr);
        notif_toast_text->SetClampWidth(760);
        this->notif_toast = pu::ui::extras::Toast::New(notif_toast_text, toast_base_clr);

        this->text_clr = GetRequiredUiValue<pu::ui::Color>("text_color");

        this->menu_focus_clr = GetRequiredUiValue<pu::ui::Color>("menu_focus_color");
        this->menu_bg_clr = GetRequiredUiValue<pu::ui::Color>("menu_bg_color");

        this->dialog_title_clr = GetRequiredUiValue<pu::ui::Color>("dialog_title_color");
        this->dialog_cnt_clr = GetRequiredUiValue<pu::ui::Color>("dialog_cnt_color");
        this->dialog_opt_clr = GetRequiredUiValue<pu::ui::Color>("dialog_opt_color");
        this->dialog_clr = GetRequiredUiValue<pu::ui::Color>("dialog_color");
        this->dialog_over_clr = GetRequiredUiValue<pu::ui::Color>("dialog_over_color");

        switch(this->start_mode) {
            case smi::MenuStartMode::StartupMenu:
            case smi::MenuStartMode::StartupMenuPostBoot: {
                break;
            }
            default: {
                LoadSelectedUserIconTexture();
                break;
            }
        }

        _LOG_SOFAR("done loading ui");

        this->loaded_menu = MenuType::Main;
        switch(this->start_mode) {
            case smi::MenuStartMode::StartupMenu:
            case smi::MenuStartMode::StartupMenuPostBoot: {
                this->LoadMenu(MenuType::Startup, false);
                break;
            }
            case smi::MenuStartMode::SettingsMenu: {
                this->LoadMenu(MenuType::Settings, false);
                break;
            }
            default: {
                this->LoadMenu(MenuType::Main, false);
                break;
            }
        }
        this->StartPlayBgm();

        for(; !g_PendingInitialMessageQueue.empty(); ) {
            const auto pending_msg_ctx = g_PendingInitialMessageQueue.front();
            UL_LOG_INFO("[MenuApplication] Forwarding initial queued message of type %d to layout...", (u32)pending_msg_ctx.msg);
            this->GetLayout<IMenuLayout>()->NotifyMessageContext(pending_msg_ctx);
            g_PendingInitialMessageQueue.pop();
        }

        this->AddRenderCallback([this,token=u64{0},frames=0]() mutable {
            if(g_WakePending.exchange(false,std::memory_order_acq_rel)){
                token=0;frames=0;g_PrepareSleepToken.store(0,std::memory_order_release);
                this->HandleFinishedSleep();return;
            }
            if(const auto request=g_PrepareSleepToken.exchange(0,std::memory_order_acq_rel)){
                this->PrepareSleepScreen();token=request;frames=2;return;
            }
            // Layout change can skip elements on its first render. Wait for a full
            // subsequent frame before acknowledging the pre-sleep request.
            if(token&&--frames<=0){
                const auto ready=token;token=0;
                const auto rc=smi::SendCommand(smi::SystemMessage::SleepScreenReady,
                    [ready](smi::ScopedStorageWriter &writer){return writer.Push(ready);},
                    [](smi::ScopedStorageReader &){return ResultSuccess;});
                if(R_FAILED(rc))UL_LOG_WARN("Sleep screen acknowledgement failed: 0x%X",rc);
            }
        });
        _LOG_SOFAR("done everything");
    }

    void MenuApplication::Finalize() {
        UL_LOG_INFO("Finalizing...");

        /*
        this->ResetFade();
        this->FadeOut();

        this->StopPlayBgm();

        this->StopPlayBgm();
        this->DisposeAllSfx();
        ul::menu::ui::DisposeAllBgm();
        pu::audio::Finalize();

        this->Close(true);
        */

        // This might look very ugly, but it is a simple and quick way to exit fast: let uSystem terminate us directly (the OS itself deals with the cleanup)
        // Most importantly, this allows us to exit without cleaning the screen to black when exiting SDL2 stuff (as regular homebrew apps do) so we can do cool transitions with applets/games
        ul::menu::smi::TerminateMenu();
    }

    void MenuApplication::HandleFinishedSleep(){
        bool enabled=false;
        UL_ASSERT_TRUE(g_GlobalSettings.config.GetEntry(cfg::ConfigEntryId::LockscreenEnabled,enabled));
        // Restore the lock layout first, retaining the pre-rendered layout when possible.
        if(enabled){
            this->ResetFade();
            if(this->loaded_menu!=MenuType::Lockscreen)
                this->LoadMenu(MenuType::Lockscreen,false);
            if(this->lockscreen_menu_lyt)this->lockscreen_menu_lyt->RearmAfterWake();
        }
        // Release local audio handles before closing the mixer.
        if(this->main_menu_lyt)this->main_menu_lyt->StopGlassAudio();
        this->StopPlayBgm();
        this->DisposeAllSfx();
        ul::menu::ui::DisposeAllBgm();
        pu::audio::Finalize();
        UL_ASSERT_TRUE(pu::audio::Initialize(MIX_INIT_MP3));
        this->LoadBgmSfxForCreatedMenus();
        this->StartPlayBgm();
    }

    void MenuApplication::PrepareSleepScreen(){
        bool enabled=false;
        UL_ASSERT_TRUE(g_GlobalSettings.config.GetEntry(cfg::ConfigEntryId::LockscreenEnabled,enabled));
        if(enabled){
            if(this->loaded_menu!=MenuType::Lockscreen){
                this->ResetFade();
                this->LoadMenu(MenuType::Lockscreen,false);
            }
            if(this->lockscreen_menu_lyt)this->lockscreen_menu_lyt->GuardUntilSleep();
        }
    }

    void MenuApplication::SetBackgroundFade() {
        this->SetFadeAlphaIncrementStepCount(FastFadeAlphaIncrementSteps);
        if(!this->HasFadeBackgroundImage()) {
            this->SetFadeBackgroundImage(GetBackgroundTexture());
        }
    }

    void MenuApplication::LoadMenu(const MenuType type, const bool fade, MenuFadeCallback fade_cb) {
        if(this->main_menu_lyt)this->main_menu_lyt->StopGlassAudio();
        this->StopPlayBgm();

        if(fade) {
            this->SetBackgroundFade();
            this->FadeOut();

            if(fade_cb) {
                fade_cb();
            }
        }

        this->EnsureLayoutCreated(type);
        if(type!=MenuType::Settings&&this->settings_menu_lyt)this->settings_menu_lyt->SetPrismWallpaper({});
        if(type!=MenuType::Themes&&this->themes_menu_lyt)this->themes_menu_lyt->SetPrismWallpaper({});
        if(type!=MenuType::Lockscreen&&this->lockscreen_menu_lyt)this->lockscreen_menu_lyt->Leave();
        
        switch(type) {
            case MenuType::Startup: {
                this->startup_menu_lyt->ReloadMenu();
                this->LoadLayout(this->startup_menu_lyt);
                break;
            }
            case MenuType::Main: {
                this->main_menu_lyt->Reload();
                this->LoadLayout(this->main_menu_lyt);
                break;
            }
            case MenuType::Settings: {
                this->settings_menu_lyt->SetPrismWallpaper(this->main_menu_lyt?this->main_menu_lyt->AppearanceWallpaper():GetBackgroundTexture());
                this->settings_menu_lyt->Rewind();
                this->settings_menu_lyt->Reload(false);
                this->LoadLayout(this->settings_menu_lyt);
                break;
            }
            case MenuType::Themes: {
                this->themes_menu_lyt->SetPrismWallpaper(this->main_menu_lyt?this->main_menu_lyt->AppearanceWallpaper():GetBackgroundTexture());
                this->themes_menu_lyt->Reload();
                this->LoadLayout(this->themes_menu_lyt);
                break;
            }
            case MenuType::Lockscreen: {
                this->lockscreen_menu_lyt->Enter(this->main_menu_lyt?this->main_menu_lyt->AppearanceWallpaper():GetBackgroundTexture());
                this->LoadLayout(this->lockscreen_menu_lyt);
                break;
            }
        }

        this->loaded_menu = type;

        this->StartPlayBgm();

        if(fade) {
            this->FadeIn();
        }
    }

    void MenuApplication::ShowNotification(const std::string &text, const u64 timeout) {
        if(text.empty()) return;
        if(this->glassnx_notifications.empty() || this->glassnx_notifications.back() != text) {
            if(this->glassnx_notifications.size() >= 24) {
                this->glassnx_notifications.erase(this->glassnx_notifications.begin());
            }
            this->glassnx_notifications.push_back(text.substr(0,2048));
            WriteHistory(this->glassnx_notifications);
        }
        if(glassnx_quiet && text.rfind("Low battery:",0)!=0)return;
        this->EndOverlay();
        this->notif_toast->SetText("GlassNX  ·  "+text);
        this->notif_toast->SetX(1920-this->notif_toast->GetWidth()-46);
        this->notif_toast->SetY(118);
        this->StartOverlayWithTimeout(this->notif_toast, timeout);
    }

    void MenuApplication::CheckBatteryNotification(const u32 percent, const bool charging) {
        if(charging || percent >= 25) {
            this->glassnx_low_battery_notified = false;
        }
        else if(percent <= 15 && !this->glassnx_low_battery_notified) {
            this->glassnx_low_battery_notified = true;
            this->ShowNotification("Low battery: " + std::to_string(percent) + "% remaining.");
        }
    }

    void MenuApplication::DismissNotification(const std::string &message){
        // The dialog may have processed new events; match the displayed text
        // instead of an index that may have shifted.
        for(size_t i=this->glassnx_notifications.size();i>0;--i){
            if(this->glassnx_notifications[i-1]==message){
                this->glassnx_notifications.erase(this->glassnx_notifications.begin()+i-1);
                WriteHistory(this->glassnx_notifications);break;
            }
        }
    }

    void MenuApplication::ClearNotificationHistory() {
        this->EndOverlay();
        this->glassnx_notifications.clear();
        WriteHistory(this->glassnx_notifications);
    }

    void MenuApplication::ShowNotificationHistory() {
        this->EndOverlay();
        // Snapshot because a dialog can process input and service events.
        const auto history = this->glassnx_notifications;
        if(history.empty()) {
            this->DisplayDialog("Notifications", "You're all caught up.", {"Close"}, true);
            return;
        }
        size_t index = history.size() - 1;
        while(true) {
            const auto title = "Notifications  " + std::to_string(history.size()-index) + "/" + std::to_string(history.size());
            const auto option = this->DisplayDialog(title, history[index], {"Older", "Newer", "Clear history", "Close"}, true);
            if(option == 0 && index > 0) --index;
            else if(option == 1 && index + 1 < history.size()) ++index;
            else if(option == 2) {
                this->glassnx_notifications.clear();
                WriteHistory(this->glassnx_notifications);
                return;
            }
            else if(option != 0 && option != 1) return;
        }
    }

    void MenuApplication::StartPlayBgm() {
        const auto &bgm = this->GetCurrentMenuBgm();
        if(bgm.bgm != nullptr) {
            const int loops = bgm.bgm_loop ? -1 : 1;
            if(bgm.bgm_fade_in_ms > 0) {
                pu::audio::PlayMusicWithFadeIn(bgm.bgm, loops, bgm.bgm_fade_in_ms);
            }
            else {
                pu::audio::PlayMusic(bgm.bgm, loops);
            }
        }
    }

    void MenuApplication::StopPlayBgm() {
        const auto &bgm = this->GetCurrentMenuBgm();
        if(bgm.bgm_fade_out_ms > 0) {
            pu::audio::FadeOutMusic(bgm.bgm_fade_out_ms);
        }
        else {
            pu::audio::StopMusic();
        }
    }

    void MenuApplication::LoadBgmSfxForCreatedMenus() {
        if(this->main_menu_lyt != nullptr) {
            this->main_menu_lyt->LoadSfx();
            TryParseBgmEntry("main_menu", "Main", g_GlobalSettings.main_menu_bgm);
        }
        if(this->startup_menu_lyt != nullptr) {
            this->startup_menu_lyt->LoadSfx();
            TryParseBgmEntry("startup_menu", "Startup", g_GlobalSettings.startup_menu_bgm);
        }
        if(this->themes_menu_lyt != nullptr) {
            this->themes_menu_lyt->LoadSfx();
            TryParseBgmEntry("themes_menu", "Themes", g_GlobalSettings.themes_menu_bgm);
        }
        if(this->settings_menu_lyt != nullptr) {
            this->settings_menu_lyt->LoadSfx();
            TryParseBgmEntry("settings_menu", "Settings", g_GlobalSettings.settings_menu_bgm);
        }
        if(this->lockscreen_menu_lyt != nullptr) {
            this->lockscreen_menu_lyt->LoadSfx();
            TryParseBgmEntry("lockscreen_menu", "Lockscreen", g_GlobalSettings.lockscreen_menu_bgm);
        }
    }

    void MenuApplication::DisposeAllSfx() {
        if(this->main_menu_lyt != nullptr) {
            this->main_menu_lyt->DisposeSfx();
        }
        if(this->startup_menu_lyt != nullptr) {
            this->startup_menu_lyt->DisposeSfx();
        }
        if(this->themes_menu_lyt != nullptr) {
            this->themes_menu_lyt->DisposeSfx();
        }
        if(this->settings_menu_lyt != nullptr) {
            this->settings_menu_lyt->DisposeSfx();
        }
        if(this->lockscreen_menu_lyt != nullptr) {
            this->lockscreen_menu_lyt->DisposeSfx();
        }
    }

    int MenuApplication::DisplayDialog(const std::string &title, const std::string &content, const std::vector<std::string> &opts, const bool use_last_opt_as_cancel, pu::sdl2::TextureHandle::Ref icon) {
        return this->CreateShowDialog(title, content, opts, use_last_opt_as_cancel, icon, [&](pu::ui::Dialog::Ref &dialog) {
            dialog->SetTitleColor(this->dialog_title_clr);
            dialog->SetContentColor(this->dialog_cnt_clr);
            dialog->SetDialogBorderRadius(60);
            dialog->SetMaxScreenFadeAlpha(100);
            dialog->SetSpaceBetweenOptions(24);
            dialog->SetSpaceBetweenContentAndOptions(42);
            dialog->SetOptionBorderRadius(40);
            dialog->SetOptionColor(this->dialog_opt_clr);
            dialog->SetDialogColor(this->dialog_clr);
            dialog->SetOverColor(this->dialog_over_clr);
        });
    }

}
