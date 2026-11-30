#pragma once
#include <ul/menu/ui/ui_EntryMenu.hpp>
#include <map>
#include <array>
#include <memory>
#include <SDL2/SDL_mixer.h>
#include <ul/glassnx/FileBrowser.hpp>
#include <ul/glassnx/AchievementJournal.hpp>
#include <ul/menu/ui/ui_ArtworkClient.hpp>
#include <ul/menu/ui/ui_LiquidGlass.hpp>

namespace ul::menu::ui {
    class GlassShell : public pu::ui::elm::Element {
        enum class Page : int { Home, Library, Apps, Settings, Control, Notifications };
        using Renderer = pu::ui::render::Renderer::Ref;
        using Font = pu::ui::DefaultFontSize;
        EntryMenu::Ref entries;
        std::function<void(u32)> launch;
        std::function<void()> legacy;
        std::function<void()> folder_back;
        std::function<void()> close_suspended;
        int alert_offset=0, drag_slider=-1;
        float nav_position=0.f, nav_velocity=0.f, focus_lift=0.f, focus_velocity=0.f;
        int animated_focus=-1;
        std::chrono::steady_clock::time_point animation_tick{}, slider_tick{};
        float StepSpring(float current,float &velocity,float target,float dt);
        void UpdateMotion();
        void ScrollAlerts(int amount);
        void Back();
        Page page = Page::Home;
        Page previous = Page::Home;
        int previous_focus=0,previous_offset=0,previous_filter=0,previous_section=0;
        std::string previous_search;
        int focus = 0;
        int offset = 0;
        int theme = 0;
        int accent_index=0;
        bool clock_12h=false;
        pu::ui::Color AccentColor(pu::ui::Color base) const;
        void OpenThemeStudio();
        void ApplyAccent(int index);
        void ToggleClockFormat();
        void RenderThemeStudio(Renderer &r);
        int glass = 65;
        int filter = 0;
        int setting_section = 0;
        void Section(int i);
        void RoundedArt(Renderer &r,const pu::sdl2::TextureHandle::Ref &t,int x,int y,int w,int h,int radius);
        void Segment(Renderer &r,int x,int y,int w,int h,const std::string &kind,const std::string &label,bool selected,std::function<void()> cb);
        std::string StorageText() const;
        int blur = 65;
        bool motion = true;
        bool sort_name = false;
        std::string search;
        std::vector<u64> favorites;
        std::vector<u64> recent;
        std::map<u64,int> title_categories;
        void LoadCategories();
        bool SaveCategories();
        void TitleOptions();
        bool IsGameEntry(u32 index);
        void OpenEntry(u32 index);
        std::map<u64,unsigned> launch_prefs;
        unsigned LaunchFlags(u64 id) const;
        void LaunchTitle(u32 index);
        void ToggleLaunchFlag(unsigned flag);
        void RenderGameSettings(Renderer &r);
        bool system_sounds=false;
        Mix_Chunk *prism_sound=nullptr;
        int prism_channel=-1;
        void PlayPrismSound(int kind);
        void ReleasePrismSound();
        void ToggleSystemSounds();
        std::vector<std::string> music_tracks;
        int music_focus=0,music_current=-1,music_volume=65,music_previous_volume=MIX_MAX_VOLUME;
        bool music_owned=false;
        Mix_Music *music_handle=nullptr;
        std::string music_error;
        void OpenMusic();
        void ScanMusic();
        void StopMusic(bool restore);
        void PlayMusicTrack(int index);
        void MusicInput(u64 down);
        void RenderMusic(Renderer &r);
        void OpenGamePage(u32 index);
        u64 hub_last_played=0,hub_first_played=0;
        bool hub_stats_pending=false,hub_album_checked=false;
        bool hub_gradient_attempted=false,hub_play_attempted=false;
        pu::sdl2::TextureHandle::Ref hub_gradient,hub_play_icon;
        void GameHeroFade(Renderer &r,int y,int height);
        void GamePlayIcon(Renderer &r,int x,int y,int size);
        std::string HubDate(u64 timestamp) const;
        // Native Game Hub and collection overview; never retain raw entry pointers.
        int hub_mode=0,hub_focus=0,power_pending=0;
        void OpenPowerSheet();
        bool files_open=false,files_detail=false;
        int files_focus=0;
        std::string files_path="sdmc:/",files_error,files_info;
        ul::glassnx::DirectorySnapshot files_snapshot;
        void OpenFiles();
        void CloseFiles();
        void LoadFiles(const std::string &path);
        void FilesBack();
        void FilesActivate();
        void FilesInput(u64 down,pu::ui::TouchPoint touch);
        void RenderFiles(Renderer &r);
        u64 hub_id=0;
        bool hub_stats_valid=false,hub_album_partial=false,hub_album_available=false;
        u64 hub_play_ns=0,hub_launches=0;
        std::vector<CapsAlbumFileId> hub_screens;
        std::array<pu::sdl2::TextureHandle::Ref,4> hub_thumbnails{};
        size_t hub_screen_page=0;
        ul::glassnx::AchievementJournal achievement_journal;
        std::string achievement_path;
        bool achievement_ready=false,achievement_dirty=false;
        size_t activity_page=0,media_focus=0;
        pu::sdl2::TextureHandle::Ref full_capture;
        bool EnsureAchievementJournal();
        void ObserveAchievements();
        bool SaveAchievementJournal();
        const ul::glassnx::TitleProgress *HubProgress() const;
        void RenderGamingActivity(Renderer &r);
        void OpenGamingActivity();
        void OpenCapture(size_t index);
        void RenderFullCapture(Renderer &r);
        void ReadHubStats();
        void OpenHubScreens();
        void LoadHubThumbnails();
        void ReturnGamePage(int focus_index);
        void RenderGamePage(Renderer &r);
        void RenderHubScreens(Renderer &r);
        void RenderHubMilestones(Renderer &r);
        std::string HubPlaytime() const;
        size_t profile_unlocks=0,profile_tracked=0;
        u64 profile_minutes=0,profile_launches=0;
        std::vector<std::pair<u64,u64>> profile_showcase;
        void OpenProfileOverview();
        void CloseHub();
        void HubInput(u64 down,pu::ui::TouchPoint touch);
        void RenderHub(Renderer &r);
        void HubAction(int action);
        int HubEntry();
        void SetHubCategory(int category);
        bool SetArtworkKey();
        void EditArtwork(u64 id,const std::string &name);
        struct ArtworkGallery {
            bool active=false,hero=false,matching=true;
            u64 id=0;
            size_t index=0;
            std::string title,error;
            std::vector<art::ArtworkGame> games;
            std::vector<art::ArtworkHero> pictures;
            std::shared_ptr<SDL_Surface> image;
            pu::sdl2::TextureHandle::Ref preview;
        } gallery;
        void CloseGallery();
        void GalleryInput(u64 down,pu::ui::TouchPoint touch);
        void RenderGallery(Renderer &r);
        void GalleryMove(int delta);
        void GallerySelect();
        void GalleryPreview();
        pu::sdl2::TextureHandle::Ref CustomIcon(u64 id);
        std::map<u64,pu::sdl2::TextureHandle::Ref> custom_icons;
        void HeroShade(int x,int y,int w,int h);
        void BatteryGlyph(Renderer &r,int x,int y,int size);
        void Glyph(Renderer &r,const std::string &kind,int x,int y,int size);
        pu::sdl2::TextureHandle::Ref SystemSymbol(const std::string &kind,bool tile);
        std::map<std::string,pu::sdl2::TextureHandle::Ref> system_symbols;
        unsigned symbol_budget=3;
        void IconButton(Renderer &r,int x,int y,int w,int h,const std::string &kind,const std::string &label,bool selected,std::function<void()> cb);
        void ReadRecent();
        void SaveRecent();
        std::vector<u8> backdrop,blurred_backdrop;
        int backdrop_blur=-1;
        void PrepareBackdropBlur();
        pu::sdl2::TextureHandle::Ref theme_wallpaper;
        std::map<int,pu::sdl2::TextureHandle::Ref> theme_previews;
        pu::sdl2::TextureHandle::Ref LoadWallpaper(int index,bool preview);
        pu::sdl2::TextureHandle::Ref ActiveWallpaper();
        pu::ui::Color WallpaperTint() const;
        void FrameDiagnostics();
        bool diagnostics=false;
        std::chrono::steady_clock::time_point frame_tick{},frame_window{},last_diag_log{};
        unsigned frame_count=0,frame_late=0;
        std::array<unsigned,251> frame_bins{};
        float render_cpu_ms=0;
        float display_p95=0,display_late=0;
        float frame_ms=0,frame_max=0,display_fps=0,display_max=0;
        std::chrono::steady_clock::time_point transition{};
        pu::sdl2::TextureHandle::Ref banner,hero_frost;
        u64 banner_id = 0;
        bool banner_checked = false;
        void LoadPreferences();
        void SavePreferences();
        void SetTheme(int index);
        void Search();
        void NativeSearch(const std::string &initial);
        bool keyboard_open=false,keyboard_shift=false,close_sheet=false;
        int key_focus=0,close_focus=0,dock_focus=-1;
        bool keyboard_symbols=false;
        std::array<float,5> dock_lift{},dock_velocity{};
        int dock_shortcut=0;
        void ApplySearch(const std::string &query);
        void CycleDockShortcut();
        std::string keyboard_draft;
        void RenderKeyboard(Renderer &r);
        void KeyboardInput(u64 down,pu::ui::TouchPoint touch);
        void KeyboardKey(int key);
        void FinishKeyboard(bool apply);
        void OpenCloseSheet();
        void FinishCloseSheet(bool confirm);
        void RenderCloseSheet(Renderer &r);
        void CloseSheetInput(u64 down,pu::ui::TouchPoint touch);
        void RenderDock(Renderer &r);
        void ActivateDock(int index);
        void ToggleFavorite();
        bool Favorite(u64 id) const;
        void LoadBackdrop();
        pu::sdl2::TextureHandle::Ref Banner(u64 id);
        void Cover(Renderer &r,const pu::sdl2::TextureHandle::Ref &t,int x,int y,int w,int h);
        bool touched = false;
        bool icon_budget = true;
        bool safe_mode = false;
        bool hide_lockscreen_previews=false;
        bool enhanced_glass = false;
        bool quality_render=false;
        void ToggleRenderProfile();
        std::chrono::steady_clock::time_point next_status{};
        int battery_pct=0;
        std::string clock_text="--:--",battery_text="--%";
        void ReadStatus();
        LiquidGlass liquid_glass;
        void ToggleEnhancedGlass();
        size_t material_bytes = 0;
        bool geometry_supported=true;
        bool last_conservative=false;
        unsigned material_budget=2;
        void ClearMaterials();
        std::map<std::string,pu::sdl2::TextureHandle::Ref> surface_cache;
        unsigned surface_budget=2;
        size_t surface_bytes=0;
        void Surface(Renderer &r,int x,int y,int w,int h,int radius,pu::ui::Color tint,bool selected=false);
        bool Conservative() const;
        void ToggleSafeMode();
        float brightness = -1, volume = -1;
        int temperature = -1;
        s64 free_bytes = -1, total_bytes = -1;
        std::chrono::steady_clock::time_point next_metrics{};
        std::map<std::string, pu::sdl2::TextureHandle::Ref> materials;
        void ReadMetrics();
        void AdjustSlider(bool display, float target);
        void Slider(Renderer &r,int x,int y,int w,int h,const std::string &name,float value,bool selected);
        pu::sdl2::TextureHandle::Ref Material(int x,int y,int w,int h,bool selected);
        std::map<std::string, pu::ui::elm::TextBlock::Ref> texts;
        struct Hit { int x,y,w,h; std::function<void()> action; };
        std::vector<Hit> hits;
        struct Choice { int x,y,w,h; std::string label, detail; std::function<void()> action; };
        std::vector<u32> cached_list;
        std::vector<std::string> cached_names;
        bool list_dirty=true;
        Page list_page=Page::Home;
        int list_filter=-1;
        bool list_sort=false,list_suspended=false;
        u64 list_revision=0;
        std::string list_search;
        const std::vector<u32> &List();
        std::string DisplayName(u32 index);
        std::map<std::array<int,8>,pu::sdl2::TextureHandle::Ref> shape_cache;
        size_t shape_bytes=0;
        unsigned shape_budget=4;
        void Shape(Renderer &r,pu::ui::Color color,int x,int y,int w,int h,int radius,bool outline);
        void FillShape(Renderer &r,pu::ui::Color c,int x,int y,int w,int h,int radius){Shape(r,c,x,y,w,h,radius,false);}
        void OutlineShape(Renderer &r,pu::ui::Color c,int x,int y,int w,int h,int radius){Shape(r,c,x,y,w,h,radius,true);}
        void FillCircle(Renderer &r,pu::ui::Color c,int x,int y,int radius){if(radius<=0)return;if(quality_render||Conservative())r->RenderCircleFill(c,x,y,radius);else Shape(r,c,x-radius,y-radius,2*radius,2*radius,radius,false);}
        void OutlineCircle(Renderer &r,pu::ui::Color c,int x,int y,int radius){if(radius<=0)return;if(quality_render||Conservative())r->RenderCircle(c,x,y,radius);else Shape(r,c,x-radius,y-radius,2*radius,2*radius,radius,true);}
        std::vector<Choice> Choices();
        void SetPage(Page p);
        void Activate();
        void Move(int amount);
        void Card(Renderer &r, int x,int y,int w,int h,bool selected=false);
        void Label(Renderer &r, const std::string &s,int x,int y,int size=30,int maxw=0,bool center=false,bool dark=false);
        void Hint(Renderer &r,int x,int y,int w,const std::string &key,const std::string &action);
        void Picture(Renderer &r, const pu::sdl2::TextureHandle::Ref &t,int x,int y,int w,int h);
        void Tile(Renderer &r,u32 index,int x,int y,int w,int h,bool selected);
        void Button(Renderer &r,int x,int y,int w,int h,const std::string &label,bool selected,std::function<void()> cb);
        void ToggleRadio(bool wifi);
    public:
        GlassShell(EntryMenu::Ref entries, std::function<void(u32)> launch, std::function<void()> legacy,std::function<void()> back,std::function<void()> close);
        ~GlassShell();
        PU_SMART_CTOR(GlassShell)
        s32 GetX() override {return 0;}
        s32 GetY() override {return 0;}
        s32 GetWidth() override {return 1920;}
        s32 GetHeight() override {return 1080;}
        pu::sdl2::TextureHandle::Ref AppearanceWallpaper(){return ActiveWallpaper();}
        void MarkListDirty(){list_dirty=true;cached_names.clear();}
        void RecordLaunch(u64 id);
        void PrepareTransition();
        void StopAudioForTransition();
        void Invalidate() {StopAudioForTransition();CloseFiles();MarkListDirty();CloseHub();CloseGallery();keyboard_open=false;keyboard_draft.clear();close_sheet=false;dock_focus=-1;focus=0;offset=0;animated_focus=-1;alert_offset=0;texts.clear();hits.clear();custom_icons.clear();banner.reset();hero_frost.reset();banner_checked=false;}
        void HandleInput(u64 down, pu::ui::TouchPoint touch);
        void OnRender(Renderer &r,const s32 x,const s32 y) override;
        void OnInput(const u64,const u64,const u64,const pu::ui::TouchPoint) override {}
    };
}
