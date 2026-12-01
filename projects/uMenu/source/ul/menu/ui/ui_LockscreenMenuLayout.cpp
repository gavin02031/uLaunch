#include <ul/menu/ui/ui_LockscreenMenuLayout.hpp>
#include <ul/menu/ui/ui_MenuApplication.hpp>
#include <ul/glassnx/LockscreenPrefs.hpp>
#include <cstdio>
#include <algorithm>

extern ul::menu::ui::GlobalSettings g_GlobalSettings;
extern ul::menu::ui::MenuApplication::Ref g_MenuApplication;

namespace ul::menu::ui {
    namespace {
        constexpr int UnlockX=700,UnlockY=890,UnlockW=520,UnlockH=106;
        void UnlockScreen(){
            g_MenuApplication->LoadMenu(accountUidIsValid(&g_GlobalSettings.system_status.selected_user)?MenuType::Main:MenuType::Startup,false);
        }
        bool ReadClockFormat(){
            const auto path=g_GlobalSettings.ams_is_emummc?"sdmc:/glassnx/glassnx-emu.prefs":"sdmc:/glassnx/glassnx-sys.prefs";
            auto fp=fopen(path,"rb");if(!fp)return false;
            char line[256]{};int value=0;bool result=false;
            for(unsigned i=0;i<1100&&fgets(line,sizeof(line),fp);++i)if(sscanf(line,"Clock %d",&value)==1){result=value==1;break;}
            fclose(fp);return result;
        }
        class UnlockKey : public pu::ui::elm::Element {
            pu::ui::elm::TextBlock::Ref label;
        public:
            UnlockKey(pu::ui::elm::TextBlock::Ref v):label(v){}
            s32 GetX() override{return 810;}
            s32 GetY() override{return 922;}
            s32 GetWidth() override{return 44;}
            s32 GetHeight() override{return 44;}
            void OnRender(pu::ui::render::Renderer::Ref &r,const s32 x,const s32 y) override{
                r->RenderCircleFill({247,249,255,255},x+22,y+22,22);
                label->OnRender(r,x+22-label->GetWidth()/2,y+2);
            }
            void OnInput(const u64,const u64,const u64,const pu::ui::TouchPoint) override{}
        };
    }
    LockscreenMenuLayout::LockscreenMenuLayout():IMenuLayout(){
        prism_wallpaper=GlassSystemWallpaper::New();Add(prism_wallpaper);
        auto custom=pu::ui::render::LoadImageFromFile("sdmc:/glassnx/lockscreen.jpg");
        if(custom)custom_wallpaper=pu::sdl2::TextureHandle::New(custom);
        auto label=[this](int x,int y,const std::string &value,int size,bool center){
            auto t=pu::ui::elm::TextBlock::New(x,y,value);
            t->SetColor({255,255,255,255});t->SetFont(pu::ui::MakeDefaultFontName(size));
            if(center)t->SetHorizontalAlign(pu::ui::elm::HorizontalAlign::Center);
            Add(t);return t;
        };
        label(65,43,"GlassNX",37,false);
        date_text=label(0,145," ",45,true);
        clock_text=label(0,205,"00:00",220,true);
        battery_text=label(1510,48," ",37,false);
        notification_panel=GlassSystemPanel::New(500,540,920,140);
        notification_panel->SetVisible(false);Add(notification_panel);
        notification_heading=label(0,555," ",30,true);
        notification_text=label(0,607," ",37,true);notification_text->SetClampWidth(850);
        older_panel=GlassSystemPanel::New(500,700,920,126);older_panel->SetVisible(false);Add(older_panel);
        older_notification=label(0,744," ",30,true);older_notification->SetClampWidth(850);older_notification->SetVisible(false);
        Add(GlassSystemPanel::New(UnlockX,UnlockY,UnlockW,UnlockH));
        auto key=pu::ui::elm::TextBlock::New(0,0,"A");key->SetColor({35,48,73,255});key->SetFont(pu::ui::MakeDefaultFontName(37));
        Add(std::make_shared<UnlockKey>(key));
        info_text=label(875,916,"Unlock",45,false);
    }
    void LockscreenMenuLayout::RefreshStatus(){
        const auto now=os::GetCurrentTime();
        char clock[32]{};
        if(clock_12h)snprintf(clock,sizeof(clock),"%d:%02d",int(now.h)%12?int(now.h)%12:12,int(now.min));
        else snprintf(clock,sizeof(clock),"%02d:%02d",int(now.h),int(now.min));
        if(clock_text->GetText()!=clock)clock_text->SetText(clock);
        const auto date=os::GetCurrentDate();
        constexpr const char *months[]={"January","February","March","April","May","June","July","August","September","October","November","December"};
        const auto weekday=GetLanguageString("week_day_short_"+std::to_string(date.weekday_idx));
        const auto text=weekday+", "+months[std::clamp(int(date.month),1,12)-1]+" "+std::to_string(date.day)+(clock_12h?(now.h<12?"  ·  AM":"  ·  PM"):"");
        if(date_text->GetText()!=text)date_text->SetText(text);
        const auto pct=os::GetBatteryLevel();const bool charging=os::IsConsoleCharging();
        const auto battery=std::to_string(pct)+"%"+(charging?"  Charging":"");
        if(battery_text->GetText()!=battery)battery_text->SetText(battery);
        g_MenuApplication->CheckBatteryNotification(pct,charging);
    }
    void LockscreenMenuLayout::RefreshNotifications(){
        const auto &history=g_MenuApplication->GetNotificationHistory();
        const bool has=!history.empty();
        notification_panel->SetVisible(has);
        notification_heading->SetVisible(has);notification_text->SetVisible(has);
        if(has){
            const auto heading=std::to_string(history.size())+" saved alerts";
            const auto message=hide_previews?std::string("Notification previews hidden"):history.back();
            if(notification_heading->GetText()!=heading)notification_heading->SetText(heading);
            if(notification_text->GetText()!=message)notification_text->SetText(message);
        }
        const bool older=!hide_previews&&history.size()>1;
        older_panel->SetVisible(older);older_notification->SetVisible(older);
        if(older&&older_notification->GetText()!=history[history.size()-2])older_notification->SetText(history[history.size()-2]);
    }
    void LockscreenMenuLayout::Enter(const pu::sdl2::TextureHandle::Ref &wallpaper){
        prism_wallpaper->SetWallpaper(custom_wallpaper?custom_wallpaper:wallpaper);
        touch_latched=true;unlock_armed=false;entered=std::chrono::steady_clock::now();next_status=entered+std::chrono::seconds(1);
        hide_previews=ul::glassnx::HideLockscreenPreviews();clock_12h=ReadClockFormat();
        RefreshStatus();RefreshNotifications();
    }
    bool LockscreenMenuLayout::SleepGuardActive() const {
        return std::chrono::steady_clock::now()<sleep_guard_until;
    }
    void LockscreenMenuLayout::GuardUntilSleep(){
        // Bounded fallback: an interrupted sleep request must not trap the user.
        sleep_guard_until=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        unlock_armed=false;touch_latched=true;
    }
    void LockscreenMenuLayout::RearmAfterWake(){
        sleep_guard_until={};
        entered=std::chrono::steady_clock::now();
        next_status=entered;
        unlock_armed=false;touch_latched=true;
        RefreshStatus();RefreshNotifications();
    }
    void LockscreenMenuLayout::OnMenuInput(const u64 down,const u64,const u64 held,const pu::ui::TouchPoint touch){
        const auto now=std::chrono::steady_clock::now();
        if(now>=next_status){next_status=now+std::chrono::seconds(1);RefreshStatus();RefreshNotifications();}
        if(SleepGuardActive()){unlock_armed=false;touch_latched=!touch.IsEmpty();return;}
        if(!unlock_armed){
            if(!(held&HidNpadButton_A)&&touch.IsEmpty()&&now-entered>=std::chrono::milliseconds(300))unlock_armed=true;
            touch_latched=!touch.IsEmpty();return;
        }
        const bool tap=!touch_latched&&touch.HitsRegion(UnlockX,UnlockY,UnlockW,UnlockH);
        touch_latched=!touch.IsEmpty();
        if((down&HidNpadButton_A)||tap)UnlockScreen();
    }
    bool LockscreenMenuLayout::OnHomeButtonPress(){
        if(unlock_armed&&!SleepGuardActive())UnlockScreen();
        return true;
    }
    void LockscreenMenuLayout::LoadSfx(){}
    void LockscreenMenuLayout::DisposeSfx(){}
}
