#include <ul/menu/ui/ui_GlassShell.hpp>
#include <ul/menu/ui/ui_ArtworkClient.hpp>
#include <ul/glassnx/Artwork.hpp>
#include <ul/glassnx/ReleaseVersion.hpp>
#include <ul/menu/menu_Cache.hpp>
#include <ul/glassnx/Brand.hpp>
#include <ul/menu/smi/smi_Commands.hpp>
#include <sys/stat.h>
#include <switch/services/ns.h>
#include <ul/glassnx/Surface.hpp>
#include <ul/glassnx/ShapeRaster.hpp>
#include <ul/glassnx/FrontendTile.hpp>
#include <ul/glassnx/GameCenterLayout.hpp>
#include <ul/glassnx/LockscreenPrefs.hpp>
#include <ul/glassnx/ClockControl.hpp>
#include <ul/menu/ui/ui_MenuApplication.hpp>
#include <ul/menu/ui/ui_Common.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cmath>
#include <cctype>
#include <tuple>
#include <ctime>
#include <switch/services/pdm.h>
#include <switch/services/capsa.h>
#include <sys/statvfs.h>
#include <SDL2/SDL_image.h>
#include <ul/glassnx/StoreArtwork.hpp>
#include <ul/glassnx/StoreParts.hpp>
#include <switch/runtime/devices/fs_dev.h>

extern ul::menu::ui::GlobalSettings g_GlobalSettings;
extern ul::menu::ui::MenuApplication::Ref g_MenuApplication;

namespace ul::menu::ui {
    namespace {
        constexpr const char *TrailerPrefsPath="sdmc:/glassnx/trailer-autoplay.cfg";
        constexpr const char *TrailerPrefsTemp="sdmc:/glassnx/trailer-autoplay.cfg.tmp";
        constexpr int GameCustomizationRows=5;
        constexpr const char *Themes[] = {"Pastel Dream","Midnight Glass","Frosted White","Aurora"};
        constexpr pu::ui::Color Tints[] = {{36,32,74,0},{12,18,46,158},{196,206,242,40},{21,83,95,100}};
        constexpr pu::ui::Color GlassColors[] = {{93,87,155,255},{40,59,106,255},{115,132,184,255},{43,110,125,255}};
        std::string EntryName(Entry &e) {
            if(e.Is<EntryType::Folder>()) return e.folder_info.name;
            if(e.Is<EntryType::Application>() || e.Is<EntryType::Homebrew>()) {
                if(e.control.name.empty()) e.TryLoadNacp();
                return e.control.name.empty() ? (e.Is<EntryType::Homebrew>() ? "Homebrew" : "Game") : e.control.name;
            }
            switch(e.type) {
                case EntryType::SpecialEntryMiiEdit:return "Mii Editor";
                case EntryType::SpecialEntryWebBrowser:return "Web Browser";
                case EntryType::SpecialEntryUserPage:return "Profile";
                case EntryType::SpecialEntrySettings:return "System Settings";
                case EntryType::SpecialEntryThemes:return "Themes";
                case EntryType::SpecialEntryControllers:return "Controllers";
                case EntryType::SpecialEntryAlbum:return "Album";
                case EntryType::SpecialEntryAmiibo:return "amiibo";
                default:return "System shortcut";
            }
        }
        std::string Clock(bool twelve_hour) {
            const auto t=os::GetCurrentTime(); char b[24]={};
            if(twelve_hour)snprintf(b,sizeof(b),"%d:%02d %s",int(t.h)%12==0?12:int(t.h)%12,int(t.min),int(t.h)<12?"AM":"PM");
            else snprintf(b,sizeof(b),"%02d:%02d",int(t.h),int(t.min));
            return b;
        }
        constexpr const char *AccentNames[]={"Original","Ocean","Mint","Rose","Lavender","Amber","Ice"};
        constexpr pu::ui::Color AccentValues[]={{151,171,234,255},{74,157,248,255},{86,211,174,255},{239,126,178,255},{181,146,249,255},{245,184,106,255},{172,221,244,255}};
    }
    GlassShell::GlassShell(EntryMenu::Ref e,std::function<void(u32)> l,std::function<void()> old,std::function<void()> back,std::function<void()> close)
        :entries(e),launch(l),legacy(old),folder_back(back),close_suspended(close) {LoadPreferences();LoadBackdrop();ReadRecent();LoadCategories();
        if(auto fp=fopen(TrailerPrefsPath,"rb")){ul::glassnx::ReadTrailerOptOuts(fp,trailer_opt_outs);fclose(fp);}
        if(auto fp=fopen("sdmc:/glassnx/safe-mode","rb")){safe_mode=true;fclose(fp);}
        if(auto fp=fopen("sdmc:/glassnx/enhanced-glass","rb")){enhanced_glass=true;fclose(fp);}
        hide_lockscreen_previews=ul::glassnx::HideLockscreenPreviews();
        if(auto fp=fopen("sdmc:/glassnx/quality-render","rb")){quality_render=true;fclose(fp);}
        last_conservative=Conservative();}

    GlassShell::~GlassShell(){StopAudioForTransition();}
    void GlassShell::StopAudioForTransition(){StopTrailer();trailer_attempted=true;StopStoreWork();StopMusic(false);ReleasePrismSound();if(hub_mode==13){hub_mode=0;music_tracks.clear();hits.clear();touched=true;}}
    unsigned GlassShell::LaunchFlags(u64 id) const{
        const auto it=launch_prefs.find(id);return it==launch_prefs.end()?0:it->second;
    }
    void GlassShell::LaunchTitle(u32 index){
        auto &all=entries->GetEntries();if(index>=all.size())return;
        if(!safe_mode&&IsGameEntry(index)&&(LaunchFlags(all[index].app_info.app_id)&2)&&!g_GlobalSettings.IsEntrySuspended(all[index])){
            if(g_MenuApplication->DisplayDialog("Launch game?",DisplayName(index),{"Play","Cancel"},true)!=0)return;
        }
        CloseHub();launch(index);
    }
    void GlassShell::ToggleLaunchFlag(unsigned flag){
        if(!hub_id||(!launch_prefs.count(hub_id)&&launch_prefs.size()>=512))return;
        const auto next=LaunchFlags(hub_id)^flag;
        if(next)launch_prefs[hub_id]=next;else launch_prefs.erase(hub_id);
        SavePreferences();
    }
    void GlassShell::RenderGameSettings(Renderer &r){
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        const auto idx=HubEntry();if(idx<0){CloseHub();return;}
        Label(r,"Game customization",100,85,64,1500);
        Label(r,DisplayName(static_cast<u32>(idx)),100,180,37,1400);
        Button(r,1510,95,300,80,"B  Back",false,[this](){ReturnGamePage(3);});
        const auto flags=LaunchFlags(hub_id);
        const char *names[]={"Artwork Studio","Open from HOME","Launch confirmation","Library category","Trailer autoplay"};
        const auto cat=title_categories.find(hub_id);
        const std::string descriptions[]={"Change individual cover and banner",flags&1?"Quick launch":"Game page (default)",flags&2?"Ask before starting a game":"Off",
            cat==title_categories.end()?"Automatic":cat->second==1?"Game":"App",
            ul::glassnx::TrailerAutoplay(trailer_opt_outs,hub_id)?"On  /  Play a local trailer after 10 seconds idle":"Off  /  Keep artwork visible"};
        for(int i=0;i<GameCustomizationRows;++i){
            const int y=251+i*140;
            FillShape(r,hub_focus==i?AccentColor({52,79,113,255}):pu::ui::Color{29,42,61,255},100,y,1720,122,26);
            if(hub_focus==i)OutlineShape(r,{225,239,255,235},100,y,1720,122,26);
            Label(r,names[i],132,y+12,45,1600);Label(r,descriptions[i],132,y+69,30,1600);
            hits.push_back({100,y,1720,122,[this,i](){hub_focus=i;HubAction(i);}});
        }
        Hint(r,100,965,240,"A","Change");Hint(r,370,965,220,"B","Back");
    }
    void GlassShell::ReleasePrismSound(){
        int hz=0,ch=0;Uint16 fmt=0;
        if(prism_sound&&prism_channel>=0&&Mix_QuerySpec(&hz,&fmt,&ch)&&Mix_GetChunk(prism_channel)==prism_sound)Mix_HaltChannel(prism_channel);
        for(auto &chunk:prism_sounds){if(chunk)Mix_FreeChunk(chunk);chunk=nullptr;}
        prism_sound=nullptr;prism_channel=-1;
    }
    void GlassShell::PlayPrismSound(int kind){
        if(!system_sounds||Conservative())return;
        int hz=0,ch=0;Uint16 fmt=0;if(!Mix_QuerySpec(&hz,&fmt,&ch))return;
        if(kind<0||kind>=static_cast<int>(prism_sounds.size()))return;
        const bool active=prism_sound&&prism_channel>=0&&Mix_GetChunk(prism_channel)==prism_sound&&Mix_Playing(prism_channel);
        if(active&&kind==0)return;
        if(active)Mix_HaltChannel(prism_channel);
        prism_channel=-1;
        if(prism_sounds[kind]){
            prism_sound=prism_sounds[kind];prism_channel=Mix_PlayChannel(-1,prism_sound,0);return;
        }
        // Decode each original cue only once per audio lifecycle.
        constexpr int rate=22050;
        const int n=kind==2?4400:kind==1?1800:950;
        std::vector<u8> wav(44+n*2,0);
        auto put=[&](int off,u32 value,int bytes){for(int i=0;i<bytes;++i)wav[off+i]=static_cast<u8>(value>>(8*i));};
        auto tag=[&](int off,const char *str){for(int i=0;i<4;++i)wav[off+i]=static_cast<u8>(str[i]);};
        tag(0,"RIFF");put(4,36+n*2,4);tag(8,"WAVE");tag(12,"fmt ");put(16,16,4);put(20,1,2);put(22,1,2);
        put(24,rate,4);put(28,rate*2,4);put(32,2,2);put(34,16,2);tag(36,"data");put(40,n*2,4);
        const double pi=3.141592653589793;
        for(int i=0;i<n;++i){
            const double t=double(i)/rate,env=std::min(1.0,double(i)/80.0)*std::pow(1.0-double(i)/n,2.0);
            const double freq=kind==2?660.0:kind==1?540.0:390.0;
            const double tone=std::sin(2*pi*freq*t)+.35*std::sin(2*pi*(kind==2?990.0:freq*2)*t);
            const auto sample=static_cast<std::int16_t>(tone*env*2500.0);
            put(44+i*2,static_cast<u16>(sample),2);
        }
        auto rw=SDL_RWFromConstMem(wav.data(),static_cast<int>(wav.size()));if(!rw)return;
        prism_sounds[kind]=Mix_LoadWAV_RW(rw,1);prism_sound=prism_sounds[kind];if(!prism_sound)return;
        prism_channel=Mix_PlayChannel(-1,prism_sound,0);
    }
    void GlassShell::ToggleSystemSounds(){
        system_sounds=!system_sounds;SavePreferences();
        if(system_sounds)PlayPrismSound(1);else ReleasePrismSound();
    }
    void GlassShell::ScanMusic(){
        music_tracks.clear();music_queue.Clear();music_focus=0;music_error.clear();
        const auto scan=ul::glassnx::ScanDirectory("sdmc:/glassnx/music");
        if(scan.error){music_error="Create /glassnx/music and copy your audio files there.";return;}
        for(const auto &e:scan.entries)if(e.regular){
            const auto dot=e.name.find_last_of('.');
            if(dot==std::string::npos)continue;
            auto ext=e.name.substr(dot);for(auto &c:ext)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if(ext==".mp3"||ext==".wav"||ext==".ogg"||ext==".flac")music_tracks.push_back(e.name);
        }
        if(music_tracks.empty())music_error="No supported audio files found.";
        else if(scan.truncated)music_error="Directory listing limited to 512 entries.";
    }
    void GlassShell::OpenMusic(){
        if(Conservative()){g_MenuApplication->ShowNotification("Close the game and disable Safe Mode to use Music");return;}
        CloseHub();hub_mode=13;hits.clear();touched=true;
        if(!music_owned)ScanMusic();else music_focus=music_current;
        RefreshSpotify();
    }
    namespace {
        constexpr const char *SwitifyPath="sdmc:/switch/Switify/Switify.nro";
        bool ExternalMusicPresent(){
            struct stat info{};
            return stat(SwitifyPath,&info)==0&&S_ISREG(info.st_mode)&&info.st_size>0;
        }
    }
    void GlassShell::RefreshSpotify(){spotify_installed=ExternalMusicPresent();}
    void GlassShell::OpenSpotify(){
        if(Conservative()){
            g_MenuApplication->ShowNotification("Close the game and disable Safe Mode first");return;
        }
        RefreshSpotify();
        if(!spotify_installed){
            g_MenuApplication->DisplayDialog("Spotify companion",
                "Install Switify separately from its official project release. Expected file: /switch/Switify/Switify.nro. A Premium account is required. GlassNX does not include or authenticate this player.",
                {"OK"},true);
            return;
        }
        if(g_GlobalSettings.cache_hb_takeover_app_id==os::InvalidApplicationId){
            g_MenuApplication->DisplayDialog("Full memory required",
                "Configure a homebrew takeover application in GlassNX first. Switify requires full application memory.",
                {"OK"},true);return;
        }
        if(g_MenuApplication->DisplayDialog("Open Switify?",
            "Launch the independently installed unofficial Spotify player. Local music will stop.",
            {"Cancel","Open"},true)!=1)return;
        if(!ExternalMusicPresent()||Conservative())return;
        StopMusic(false);ReleasePrismSound();
        g_MenuApplication->FadeOutToNonLibraryApplet();
        const auto rc=smi::LaunchHomebrewApplication(SwitifyPath,SwitifyPath);
        if(R_SUCCEEDED(rc)){g_MenuApplication->Finalize();return;}
        g_MenuApplication->FadeIn();g_MenuApplication->ResetFade();
        g_MenuApplication->StartPlayBgm();
        g_MenuApplication->ShowNotification("Spotify companion could not launch");
    }
    void GlassShell::SetMusicVolume(int value){
        music_volume=std::clamp(value,0,100);
        if(music_owned)Mix_VolumeMusic(music_volume*MIX_MAX_VOLUME/100);
        SavePreferences();
    }
    void GlassShell::ToggleMusicShuffle(){
        music_shuffle=!music_shuffle;music_queue.Clear();
        if(music_shuffle&&music_owned)music_queue.Reset(music_tracks.size(),music_current,music_rng);
        SavePreferences();
    }
    void GlassShell::StopMusic(bool restore){
        if(!music_owned&&!music_handle)return;
        int hz=0,ch=0;Uint16 fmt=0;
        if(Mix_QuerySpec(&hz,&fmt,&ch)){
            Mix_HaltMusic();Mix_VolumeMusic(music_previous_volume);
        }
        if(music_handle){Mix_FreeMusic(music_handle);music_handle=nullptr;}
        const bool was_owned=music_owned;music_owned=false;music_current=-1;music_queue.Clear();
        if(restore&&was_owned&&!Conservative())g_MenuApplication->StartPlayBgm();
    }
    void GlassShell::PlayMusicTrack(int index){
        if(Conservative()||index<0||index>=static_cast<int>(music_tracks.size()))return;
        int hz=0,ch=0;Uint16 fmt=0;
        if(!Mix_QuerySpec(&hz,&fmt,&ch)){music_error="Audio device unavailable";return;}
        if(music_owned&&music_current==index&&Mix_PlayingMusic()){
            if(Mix_PausedMusic())Mix_ResumeMusic();else Mix_PauseMusic();return;
        }
        const auto path=ul::glassnx::JoinSdPath("sdmc:/glassnx/music",music_tracks[index]);
        if(path.empty())return;
        auto next=Mix_LoadMUS(path.c_str());if(!next){music_error="Unable to decode this audio file";return;}
        if(!music_owned){music_previous_volume=Mix_VolumeMusic(-1);music_owned=true;}
        Mix_HaltMusic();if(music_handle)Mix_FreeMusic(music_handle);
        music_handle=next;music_current=index;music_focus=index;
        if(music_shuffle&&!music_queue.Matches(music_tracks.size(),index))
            music_queue.Reset(music_tracks.size(),index,music_rng);
        Mix_VolumeMusic(music_volume*MIX_MAX_VOLUME/100);
        if(Mix_PlayMusic(music_handle,0)!=0){StopMusic(true);music_error="Unable to play this audio file";return;}
        music_error.clear();
    }
    void GlassShell::ToggleMiniMusic(){
        if(Conservative()){OpenMusic();return;}
        if(music_owned&&music_current>=0)PlayMusicTrack(music_current);
        else OpenMusic();
    }
    void GlassShell::NextMiniMusic(){
        if(Conservative()||!music_owned||music_tracks.empty())return;
        int next=-1;
        if(music_shuffle){
            if(!music_queue.Matches(music_tracks.size(),music_current))
                music_queue.Reset(music_tracks.size(),music_current,music_rng);
            next=music_queue.Next();
            if(next<0&&music_repeat)next=music_queue.Restart(music_rng);
        }else{
            next=music_current+1;
            if(next>=static_cast<int>(music_tracks.size()))next=music_repeat?0:-1;
        }
        if(next>=0){
            // Repeating a one-track library must restart, not trigger the
            // play/pause toggle used when the user selects the current row.
            if(next==music_current&&music_owned&&music_handle&&Mix_PlayingMusic()){
                Mix_RewindMusic();
                if(Mix_PausedMusic())Mix_ResumeMusic();
            }else PlayMusicTrack(next);
            if(music_current!=next||!Mix_PlayingMusic()){
                StopMusic(true);music_error="Unable to play next track";
            }
        }else StopMusic(true);
    }
    void GlassShell::PreviousMiniMusic(){
        if(Conservative()||music_tracks.empty())return;
        const int current=music_owned?music_current:music_focus;
        int previous=current>0?current-1:static_cast<int>(music_tracks.size())-1;
        if(music_shuffle&&music_owned){
            if(!music_queue.Matches(music_tracks.size(),current))
                music_queue.Reset(music_tracks.size(),current,music_rng);
            previous=music_queue.Previous();if(previous<0)previous=current;
        }
        if(music_owned&&previous==music_current){
            Mix_RewindMusic();if(Mix_PausedMusic())Mix_ResumeMusic();
        }else PlayMusicTrack(previous);
    }
    void GlassShell::UpdateMusic(){
        if(!music_owned||!music_handle||Conservative()||Mix_PlayingMusic()||Mix_PausedMusic())return;
        if(music_repeat_one&&music_current>=0){
            PlayMusicTrack(music_current);
            if(!Mix_PlayingMusic())StopMusic(true);
            return;
        }
        NextMiniMusic();
    }
    void GlassShell::CycleMusicRepeat(){
        if(music_repeat_one){music_repeat_one=false;music_repeat=false;}
        else if(music_repeat){music_repeat_one=true;music_repeat=false;}
        else music_repeat=true;
        SavePreferences();
    }
    void GlassShell::MusicInput(u64 down){
        if(down&HidNpadButton_ZR){OpenSpotify();return;}
        if(down&HidNpadButton_ZL){ToggleMusicShuffle();return;}
        if(down&HidNpadButton_Plus){CycleMusicRepeat();return;}
        if(down&HidNpadButton_X){StopMusic(true);return;}
        if(down&HidNpadButton_Y){StopMusic(true);ScanMusic();RefreshSpotify();return;}
        if(down&HidNpadButton_A){PlayMusicTrack(music_focus);return;}
        if(down&(HidNpadButton_Left|HidNpadButton_Right|HidNpadButton_StickLLeft|HidNpadButton_StickLRight)){
            SetMusicVolume(music_volume+((down&(HidNpadButton_Right|HidNpadButton_StickLRight))?5:-5));
            return;
        }
        if(music_tracks.empty())return;
        if(down&HidNpadButton_L){PreviousMiniMusic();}
        else if(down&HidNpadButton_R){
            if(music_owned)NextMiniMusic();
            else if(music_focus+1<static_cast<int>(music_tracks.size()))PlayMusicTrack(music_focus+1);
        }
        else if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))music_focus=std::max(0,music_focus-1);
        else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))music_focus=std::min(static_cast<int>(music_tracks.size())-1,music_focus+1);
    }
    void GlassShell::RenderMusic(Renderer &r){
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,"GlassNX Music",100,80,64,950);
        Label(r,"Local library  /  "+std::to_string(music_tracks.size())+" tracks",100,175,30,950);
        Button(r,1050,90,430,80,spotify_installed?"ZR  Open Spotify":"ZR  Spotify setup",false,[this](){OpenSpotify();});
        Button(r,1510,90,300,80,"B  Back",false,[this](){CloseHub();});
        Label(r,spotify_installed?"Switify detected":"Optional external player",1265,185,27,500,true);
        const int start=(music_focus/6)*6;
        if(music_tracks.empty()){
            Surface(r,100,250,1050,350,28,{40,58,89,200});
            Glyph(r,"volume",570,290,95);
            Label(r,"Your music library is empty",625,410,42,950,true);
            Label(r,"Copy MP3, FLAC, OGG or WAV files to /glassnx/music",625,478,27,940,true);
            Button(r,420,530,410,60,"Y  Refresh library",false,[this](){ScanMusic();RefreshSpotify();});
        }
        for(int i=0;i<6&&start+i<static_cast<int>(music_tracks.size());++i){
            const int idx=start+i,y=250+i*110;
            FillShape(r,idx==music_focus?AccentColor({52,79,113,255}):pu::ui::Color{29,42,61,255},100,y,1050,97,22);
            if(idx==music_focus)OutlineShape(r,{225,239,255,235},100,y,1050,97,22);
            auto title=music_tracks[idx];const auto dot=title.find_last_of('.');
            if(dot!=std::string::npos)title.resize(dot);
            Label(r,title,130,y+25,37,920);
            if(idx==music_current&&music_owned)Label(r,Mix_PausedMusic()?"II":Mix_PlayingMusic()?">":"-",1090,y+32,27,55);
            hits.push_back({100,y,1050,97,[this,idx](){music_focus=idx;PlayMusicTrack(idx);}});
        }
        FillShape(r,{29,42,61,255},1190,250,630,650,32);
        Surface(r,1375,285,260,170,34,{75,104,151,210});
        Glyph(r,"volume",1445,309,120);
        Button(r,1230,475,265,62,music_repeat_one?"Repeat: One":music_repeat?"Repeat: All":"Repeat: Off",false,[this](){CycleMusicRepeat();});
        Button(r,1515,475,265,62,music_shuffle?"Shuffle: On":"Shuffle: Off",false,[this](){ToggleMusicShuffle();});
        Label(r,"Now playing",1230,550,37,550);
        const bool playing=music_owned&&Mix_PlayingMusic();
        Label(r,playing&&music_current>=0&&music_current<static_cast<int>(music_tracks.size())?music_tracks[music_current]:"No track playing",1230,600,37,550);
        Label(r,playing?(Mix_PausedMusic()?"Paused":"Playing"):"Stopped",1230,660,30,550);
        Label(r,"Volume  "+std::to_string(music_volume)+"%",1505,715,30,370,true);
        FillShape(r,{65,78,99,255},1230,762,550,9,4);
        if(music_volume)FillShape(r,{110,207,162,255},1230,762,550*music_volume/100,9,4);
        // Touch volume is adjusted in steps to avoid SD writes for every drag frame.
        Button(r,1230,705,80,45,"-",false,[this](){SetMusicVolume(music_volume-5);});
        Button(r,1700,705,80,45,"+",false,[this](){SetMusicVolume(music_volume+5);});
        Button(r,1230,800,125,75,"Prev",false,[this](){PreviousMiniMusic();});
        Button(r,1365,800,145,75,playing&&!Mix_PausedMusic()?"Pause":"Play",false,[this](){PlayMusicTrack(music_owned&&music_current>=0?music_current:music_focus);});
        Button(r,1520,800,125,75,"Next",false,[this](){if(music_owned)NextMiniMusic();else if(music_focus+1<static_cast<int>(music_tracks.size()))PlayMusicTrack(music_focus+1);});
        Button(r,1655,800,125,75,"Stop",false,[this](){StopMusic(true);});
        if(!music_error.empty())Label(r,music_error,100,925,30,1710);
        Hint(r,100,1010,260,"A","Play / pause");Hint(r,380,1010,240,"LR","Tracks");Hint(r,640,1010,260,"X","Stop");Hint(r,920,1010,260,"Y","Refresh");
        Label(r,"ZL Shuffle  /  + Repeat  /  Left-right volume",1190,1016,27,650);
    }
    bool GlassShell::Conservative() const {return safe_mode||g_GlobalSettings.IsSuspended();}
    void GlassShell::ClearMaterials(){materials.clear();material_bytes=0;surface_cache.clear();surface_bytes=0;}
    void GlassShell::PrepareTransition(){
        StopAudioForTransition();CloseFiles();MarkListDirty();shape_cache.clear();shape_bytes=0;
        CloseHub();CloseGallery();keyboard_open=false;keyboard_draft.clear();close_sheet=false;dock_focus=-1;
        liquid_glass.Release();ClearMaterials();texts.clear();custom_icons.clear();banner.reset();hero_frost.reset();banner_checked=false;
        theme_previews.clear();drag_slider=-1;focus_lift=0;focus_velocity=0;nav_velocity=0;dock_lift.fill(0);dock_velocity.fill(0);
        next_metrics=std::chrono::steady_clock::now()+std::chrono::seconds(30);
    }
    void GlassShell::ToggleEnhancedGlass(){
        if(enhanced_glass) {
            if(remove("sdmc:/glassnx/enhanced-glass")!=0){g_MenuApplication->ShowNotification("Could not save glass mode");return;}
            enhanced_glass=false;
        } else {
            if(g_MenuApplication->DisplayDialog("Experimental GPU glass","Not yet tested on Switch hardware. Disable if unstable. Safe Mode always overrides this option.",{"Enable","Cancel"},true)!=0)return;
            auto fp=fopen("sdmc:/glassnx/enhanced-glass","wb");
            if(!fp){g_MenuApplication->ShowNotification("Could not save glass mode");return;}
            fclose(fp);enhanced_glass=true;
        }
        PrepareTransition();
    }
    void GlassShell::ToggleRenderProfile(){
        const char *path="sdmc:/glassnx/quality-render";
        if(quality_render){if(remove(path)!=0){g_MenuApplication->ShowNotification("Could not save rendering profile");return;}}
        else {auto fp=fopen(path,"wb");if(!fp){g_MenuApplication->ShowNotification("Could not save rendering profile");return;}if(fclose(fp)!=0){g_MenuApplication->ShowNotification("Could not save rendering profile");return;}}
        quality_render=!quality_render;
        PrepareTransition();frame_tick={};display_fps=display_max=0;
        g_MenuApplication->ShowNotification(quality_render?"Quality rendering selected":"Performance rendering selected");
    }
    void GlassShell::ToggleSafeMode(){
        if(safe_mode){
            if(remove("sdmc:/glassnx/safe-mode")!=0){g_MenuApplication->ShowNotification("Could not disable safe mode");return;}
            safe_mode=false;
        } else {
            auto fp=fopen("sdmc:/glassnx/safe-mode","wb");
            if(!fp){g_MenuApplication->ShowNotification("Could not save safe mode");return;}
            fclose(fp);safe_mode=true;
        }
        PrepareTransition();
        g_MenuApplication->ShowNotification(safe_mode?"Safe rendering enabled":"Standard rendering enabled");
    }
    float GlassShell::StepSpring(float value,float &velocity,float target,float dt) {
        // Critically damped analytic spring; independent of frame rate.
        constexpr float omega=19.f;
        const float change=value-target;
        const float term=velocity+omega*change;
        const float decay=expf(-omega*dt);
        velocity=(velocity-omega*term*dt)*decay;
        return target+(change+term*dt)*decay;
    }
    void GlassShell::UpdateMotion() {
        const auto now=std::chrono::steady_clock::now();
        const float dt=animation_tick.time_since_epoch().count()==0?.016f:std::clamp(std::chrono::duration<float>(now-animation_tick).count(),0.f,.05f);
        animation_tick=now;
        const int p=static_cast<int>(page);
        const float target=p<4?float(p):float(std::clamp(static_cast<int>(previous),0,3));
        if(animated_focus!=focus){animated_focus=focus;focus_lift=0;focus_velocity=0;}
        if(!motion||Conservative()||!quality_render){nav_position=target;nav_velocity=0;focus_lift=0;focus_velocity=0;dock_lift.fill(0);dock_velocity.fill(0);return;}
        for(int i=0;i<5;i++)dock_lift[i]=std::clamp(StepSpring(dock_lift[i],dock_velocity[i],page==Page::Home&&dock_focus==i?1.f:0.f,dt),0.f,1.f);
        nav_position=StepSpring(nav_position,nav_velocity,target,dt);
        focus_lift=StepSpring(focus_lift,focus_velocity,1.f,dt);
    }
    void GlassShell::OpenAlert(int offset){
        const auto &history=g_MenuApplication->GetNotificationHistory();
        if(offset<0||offset>=static_cast<int>(history.size()))return;
        const auto message=history[history.size()-1-static_cast<size_t>(offset)];
        if(g_MenuApplication->DisplayDialog("GlassNX notification",message,{"Done","Dismiss"},true)==1){
            g_MenuApplication->DismissNotification(message);ScrollAlerts(0);
        }
    }
    void GlassShell::ScrollAlerts(int amount) {
        const int n=static_cast<int>(g_MenuApplication->GetNotificationHistory().size());
        alert_offset=std::clamp(alert_offset+amount,0,std::max(0,n-4));
    }
    void GlassShell::Back() {
        if(page==Page::Control||page==Page::Notifications){
            SetPage(previous);focus=previous_focus;offset=previous_offset;filter=previous_filter;setting_section=previous_section;search=previous_search;return;
        }
        if(page==Page::Settings&&setting_section!=0){Section(0);return;}
        if(page==Page::Library&&filter==4){SetPage(Page::Home);return;}
        if((page==Page::Library||page==Page::Home||page==Page::Apps)&&!entries->IsInRoot()){folder_back();Invalidate();return;}
        SetPage(Page::Home);
    }

    namespace {
        const char *PrefsPath() {
            return g_GlobalSettings.ams_is_emummc?"sdmc:/glassnx/glassnx-emu.prefs":"sdmc:/glassnx/glassnx-sys.prefs";
        }
        constexpr const char *DockShortcutNames[]={"Album","Search","Apps","Library","Lock","Files","Music","Store"};
        constexpr const char *DockShortcutIcons[]={"album","search","apps","games","lock","folder","volume","apps"};
        std::string Fold(std::string v) {
            for(auto &c:v)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return v;
        }
    }
    void GlassShell::LoadCategories() {
        const auto path=std::string(PrefsPath())+".categories";
        auto fp=fopen(path.c_str(),"rb");if(!fp)return;
        unsigned long long id=0;int category=0;
        for(unsigned n=0;n<1024 && fscanf(fp,"%llx %d",&id,&category)==2;n++)
            if(id && (category==1||category==2))title_categories[static_cast<u64>(id)]=category;
        fclose(fp);
    }
    bool GlassShell::SaveCategories() {
        MarkListDirty();
        const auto path=std::string(PrefsPath())+".categories",temp=path+".tmp";
        auto fp=fopen(temp.c_str(),"wb");if(!fp)return false;
        bool ok=true;
        for(const auto &p:title_categories)
            if(fprintf(fp,"%016llx %d\n",static_cast<unsigned long long>(p.first),p.second)<0)ok=false;
        if(fclose(fp)!=0)ok=false;
        if(ok && rename(temp.c_str(),path.c_str())==0)return true;
        remove(temp.c_str());return false;
    }
    bool GlassShell::SetArtworkKey() {
        SwkbdConfig cfg;if(R_FAILED(swkbdCreate(&cfg,0)))return false;
        swkbdConfigMakePresetDefault(&cfg);
        swkbdConfigSetType(&cfg,SwkbdType_All);
        swkbdConfigSetGuideText(&cfg,"Enter your SteamGridDB API key");
        char result[129]={};const auto rc=ShowSwkbd(&cfg,result,sizeof(result));swkbdClose(&cfg);
        if(R_FAILED(rc))return false;
        const std::string key=result;
        if(key.size()<16||key.size()>128||!std::all_of(key.begin(),key.end(),[](unsigned char c){return std::isalnum(c)||c=='-'||c=='_';})){
            g_MenuApplication->ShowNotification("Invalid API key format");return false;
        }
        const char *path="sdmc:/glassnx/steamgriddb.key",*tmp="sdmc:/glassnx/steamgriddb.key.tmp";
        auto fp=fopen(tmp,"wb");if(!fp)return false;
        const bool wrote=fwrite(key.data(),1,key.size(),fp)==key.size(),closed=fclose(fp)==0;
        if(!wrote||!closed||rename(tmp,path)!=0){remove(tmp);return false;}
        return true;
    }
    void GlassShell::EditArtwork(u64 id,const std::string &name){
        if(Conservative()){
            g_MenuApplication->DisplayDialog("Artwork","Close any running game and disable Safe Mode before downloading artwork.",{"OK"},true);return;
        }
        char hex[24]={};snprintf(hex,sizeof(hex),"%016llx",static_cast<unsigned long long>(id));
        const std::string root=std::string("sdmc:/glassnx/art/")+hex;
        const int action=g_MenuApplication->DisplayDialog("Change artwork",name,{"Game cover","Hero banner","Restore defaults","API key","Cancel"},true);
        if(action==3){if(SetArtworkKey())g_MenuApplication->ShowNotification("SteamGridDB key saved");return;}
        if(action==2){
            if(g_MenuApplication->DisplayDialog("Restore default artwork?","Remove custom cover and banner for this title.",{"Restore","Cancel"},true)==0){
                remove((root+".cover1024").c_str());remove((root+".cover").c_str());remove((root+".hero").c_str());remove((root+".jpg").c_str());
                custom_icons.erase(id);banner.reset();hero_frost.reset();banner_checked=false;
            }
            return;
        }
        if(action!=0&&action!=1)return;
        const bool hero=action==1;
        auto key=fopen("sdmc:/glassnx/steamgriddb.key","rb");
        if(key)fclose(key);
        else if(!SetArtworkKey())return;
        PrepareTransition();
        gallery.active=true;gallery.hero=hero;gallery.id=id;gallery.title=name;
        if(!art::FindArtworkGames(name,gallery.games,gallery.error))gallery.games.clear();
        hits.clear();touched=true;
    }
    void GlassShell::CloseGallery(){
        if(!gallery.active)return;
        gallery=ArtworkGallery{};
        hits.clear();touched=true;
    }
    void GlassShell::GalleryMove(int delta){
        const size_t n=gallery.matching?gallery.games.size():gallery.pictures.size();
        if(n==0)return;
        if(n==1)return;
        gallery.index=(gallery.index+n+(delta<0?n-1:1))%n;
        if(!gallery.matching)GalleryPreview();
    }
    void GlassShell::GalleryPreview(){
        gallery.image.reset();gallery.preview.reset();gallery.error.clear();
        if(Conservative()||gallery.index>=gallery.pictures.size())return;
        std::string data;
        if(!art::DownloadPicture(gallery.pictures[gallery.index],gallery.hero,data,gallery.error))return;
        auto rw=SDL_RWFromConstMem(data.data(),int(data.size()));
        auto source=rw?IMG_Load_RW(rw,1):nullptr;
        const bool valid=source&&(gallery.hero?ul::glassnx::IsHeroSource(source->w,source->h):ul::glassnx::IsSquareCover(source->w,source->h));
        SDL_Surface *normalized=nullptr;
        if(valid)normalized=ul::glassnx::NormalizeArtwork(source,gallery.hero,source->w==1024?1024:512,gallery.error);
        else gallery.error="Artwork does not meet the required dimensions.";
        if(source)SDL_FreeSurface(source);
        if(!normalized)return;
        gallery.image=std::shared_ptr<SDL_Surface>(normalized,SDL_FreeSurface);
        // Only one full source and one bounded preview reside in memory.
        const float scale=std::min(960.f/normalized->w,600.f/normalized->h);
        auto small=SDL_CreateRGBSurfaceWithFormat(0,std::max(1,int(normalized->w*scale)),std::max(1,int(normalized->h*scale)),32,SDL_PIXELFORMAT_RGBA32);
        SDL_Texture *tex=nullptr;
        if(small&&SDL_BlitScaled(normalized,nullptr,small,nullptr)==0)tex=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),small);
        if(small)SDL_FreeSurface(small);
        if(tex)gallery.preview=pu::sdl2::TextureHandle::New(tex);
        else {gallery.image.reset();gallery.error="Unable to create preview.";}
    }
    void GlassShell::GallerySelect(){
        if(Conservative()){CloseGallery();return;}
        if(gallery.matching){
            if(gallery.games.empty()){
                gallery.error.clear();art::FindArtworkGames(gallery.title,gallery.games,gallery.error);return;
            }
            if(gallery.index>=gallery.games.size())return;
            gallery.pictures.clear();
            gallery.error.clear();
            if(!art::FindPictures(gallery.games[gallery.index].id,gallery.hero,gallery.pictures,gallery.error))return;
            gallery.matching=false;gallery.index=0;GalleryPreview();return;
        }
        if(!gallery.image){GalleryPreview();return;}
        char hex[24]={};snprintf(hex,sizeof(hex),"%016llx",static_cast<unsigned long long>(gallery.id));
        const std::string root=std::string("sdmc:/glassnx/art/")+hex;
        bool saved=false;
        if(gallery.hero)saved=ul::glassnx::ExportArtwork(gallery.image.get(),root+".hero",gallery.error);
        else{
            auto tile=ul::glassnx::NormalizeArtwork(gallery.image.get(),false,512,gallery.error);
            if(tile){
                saved=ul::glassnx::ExportArtwork(tile,root+".cover",gallery.error);
                SDL_FreeSurface(tile);
                if(saved){
                    std::string optional_error;
                    if(gallery.image->w!=1024||!ul::glassnx::ExportArtwork(gallery.image.get(),root+".cover1024",optional_error))
                        remove((root+".cover1024").c_str());
                }
            }
        }
        if(saved){
            const auto id=gallery.id;const bool hero=gallery.hero;
            CloseGallery();custom_icons.erase(id);banner.reset();hero_frost.reset();banner_checked=false;
            g_MenuApplication->ShowNotification(hero?"Hero applied • 1130 x 405":"Square cover applied");
        }
    }
    void GlassShell::GalleryInput(u64 down,pu::ui::TouchPoint touch){
        if(Conservative()||(down&HidNpadButton_B)){CloseGallery();return;}
        if(touch.IsEmpty())touched=false;
        else if(!touched){
            touched=true;
            for(const auto &hit:hits)if(touch.HitsRegion(hit.x,hit.y,hit.w,hit.h)){
                auto action=hit.action;action();return;
            }
        }
        if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft|HidNpadButton_L))GalleryMove(-1);
        else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight|HidNpadButton_R))GalleryMove(1);
        else if(down&HidNpadButton_A)GallerySelect();
    }
    void GlassShell::RenderGallery(Renderer &r){
        r->RenderRectangleFill({13,20,40,125},0,0,1920,1080);
        Card(r,64,38,1792,104);
        Glyph(r,"album",100,65,48);Label(r,"Artwork Studio",170,61,45);
        Label(r,"SteamGridDB",1470,71,30,320);
        Label(r,gallery.title,78,173,45,1720);
        Label(r,gallery.matching?"Choose the matching game":gallery.hero?"Hero banners":"Square game covers",80,235,30);
        if(gallery.matching){
            Card(r,240,325,1440,440);
            if(!gallery.games.empty()){
                Label(r,"MATCH "+std::to_string(gallery.index+1)+" / "+std::to_string(gallery.games.size()),960,383,30,0,true);
                Label(r,gallery.games[gallery.index].name,960,475,64,1280,true);
                Label(r,"Confirm the title before browsing artwork.",960,590,30,1200,true);
            }
        }else{
            Card(r,72,300,1120,620);
            if(gallery.preview){
                int w=0,h=0;SDL_QueryTexture(gallery.preview->Get(),nullptr,nullptr,&w,&h);
                if(w>0&&h>0){
                    const float scale=std::min(1050.f/w,580.f/h);
                    const int dw=int(w*scale),dh=int(h*scale);
                    RoundedArt(r,gallery.preview,632-dw/2,610-dh/2,dw,dh,36);
                }
            }else Label(r,"Preview unavailable",632,560,45,1000,true);
            Card(r,1220,300,630,620);
            Label(r,"ARTWORK "+std::to_string(gallery.index+1)+" / "+std::to_string(gallery.pictures.size()),1260,345,30,550);
            Label(r,gallery.hero?"Cinematic hero":"Original square",1260,405,45,550);
            if(gallery.index<gallery.pictures.size()){
                const auto &p=gallery.pictures[gallery.index];
                Label(r,"Source",1260,490,30);
                Label(r,std::to_string(p.width)+" × "+std::to_string(p.height),1260,535,37,540);
            }
            Label(r,"GlassNX output",1260,610,30);
            Label(r,gallery.hero?"1130 × 405":gallery.image&&gallery.image->w==1024?"512 + 1024 square":"512 × 512",1260,655,37,550);
            Label(r,"Original game data is unchanged.",1260,775,27,550);
        }
        if(!gallery.error.empty()){
            FillShape(r,{105,47,69,235},110,795,1700,92,30);
            Label(r,gallery.error,140,825,30,1640);
        }
        Button(r,78,960,250,82,"B  Back",false,[this](){CloseGallery();});
        Button(r,375,960,295,82,"L  Previous",false,[this](){GalleryMove(-1);});
        Button(r,700,960,520,82,gallery.matching?(gallery.games.empty()?"A  Retry search":"A  Choose game"):gallery.image?"A  Apply artwork":"A  Retry preview",true,[this](){GallerySelect();});
        Button(r,1250,960,295,82,"R  Next",false,[this](){GalleryMove(1);});
    }
    pu::sdl2::TextureHandle::Ref GlassShell::CustomIcon(u64 id){
        if(Conservative())return {};
        const auto it=custom_icons.find(id);if(it!=custom_icons.end())return it->second;
        if(!icon_budget)return {};
        if(custom_icons.size()>=32)custom_icons.erase(custom_icons.begin());
        char name[120]={};snprintf(name,sizeof(name),"sdmc:/glassnx/art/%016llx.cover",static_cast<unsigned long long>(id));
        auto fp=fopen(name,"rb");if(!fp){custom_icons.emplace(id,pu::sdl2::TextureHandle::Ref{});return {};}
        const auto size=fseek(fp,0,SEEK_END)==0?ftell(fp):-1;fclose(fp);
        if(size<=0||size>3*1024*1024){custom_icons.emplace(id,pu::sdl2::TextureHandle::Ref{});return {};}
        icon_budget=false;
        auto image=IMG_Load(name);if(!image){custom_icons.emplace(id,pu::sdl2::TextureHandle::Ref{});return {};}
        SDL_Texture *tex=nullptr;
        if(image->w>0&&image->h>0&&image->w<=1024&&image->h<=1024){
            auto small=SDL_CreateRGBSurfaceWithFormat(0,256,256,32,SDL_PIXELFORMAT_RGBA32);
            if(small){
                const int side=std::min(image->w,image->h);
                SDL_Rect crop{(image->w-side)/2,(image->h-side)/2,side,side};
                if(SDL_BlitScaled(image,&crop,small,nullptr)==0)tex=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),small);
                SDL_FreeSurface(small);
            }
        }
        SDL_FreeSurface(image);
        auto value=tex?pu::sdl2::TextureHandle::New(tex):pu::sdl2::TextureHandle::Ref{};
        custom_icons.emplace(id,value);return value;
    }
    int GlassShell::HubEntry(){
        auto &all=entries->GetEntries();
        for(size_t i=0;i<all.size();++i)
            if(all[i].Is<EntryType::Application>()&&all[i].app_info.app_id==hub_id)return static_cast<int>(i);
        return -1;
    }
    void GlassShell::CloseHub(){
        StopTrailer();
        if(!hub_mode)return;
        if(hub_mode==15){storage_titles.clear();storage_all_titles.clear();storage_focus=0;storage_from_store=false;}
        if(hub_mode==16){StopStoreWork();store_download_art.clear();store_art_checked.clear();store_detail=false;store_cover.reset();store_product={};store_catalog={};store_visible.clear();store_updates.clear();store_updates_ready=store_updates_only=false;}
        // Keep the local player alive when navigating within the HOME shell.
        // StopAudioForTransition still owns native applet/game/sleep teardown.
        hub_mode=0;hub_focus=0;hub_id=0;power_pending=0;hits.clear();touched=true;
        hub_stats_pending=false;hub_first_played=hub_last_played=0;
        smo_ready=false;smo_journal={};smo_status.clear();achievement_tab=0;
        full_capture.reset();media_focus=0;
        hub_album_checked=false;hub_gradient_attempted=hub_play_attempted=false;hub_gradient.reset();hub_play_icon.reset();
        hub_stats_valid=false;hub_play_ns=hub_launches=0;hub_screens.clear();hub_thumbnails={};hub_album_partial=hub_album_available=false;hub_screen_page=0;
    }
    bool GlassShell::IsGameEntry(u32 index){
        auto &all=entries->GetEntries();
        if(index>=all.size()||!all[index].Is<EntryType::Application>())return false;
        auto &e=all[index];
        const auto name=Fold(DisplayName(index));
            // Installed forwarders can be reported as applications by Horizon.
            // Keep known utilities out of the game shelf; never hide unknown titles.
            auto utility_name=name;
            // Some forwarders include a stylized accent or surrounding whitespace.
            const auto first=utility_name.find_first_not_of(" \t\r\n");
            if(first!=std::string::npos)utility_name=utility_name.substr(first,utility_name.find_last_not_of(" \t\r\n")-first+1);
            bool utility=e.Is<EntryType::Application>() &&
                (utility_name=="sphaira" || utility_name=="sphaíra" || utility_name=="sphaïra" || utility_name=="sphaîra" || utility_name=="sphaira menu" || name=="switchdrop" || name=="opennow" || name=="horizon" ||
                 name=="youtube tv" || name=="youtube" || name=="streamfin" || name=="glassnx manager" || name=="umanager" || name=="hbmenu" || name=="homebrew menu" || Fold(e.control.author)=="sphaira" || Fold(e.control.author)=="sphaíra");
            if(e.Is<EntryType::Application>()) {
                const auto it=title_categories.find(e.app_info.app_id);
                if(it!=title_categories.end())utility=it->second==2;
            }
            const bool game=e.Is<EntryType::Application>()&&!utility;

        return game;
    }
    void GlassShell::OpenEntry(u32 index){
        if(index>=entries->GetEntries().size())return;
        if(entries->GetEntries()[index].Is<EntryType::SpecialEntryWebBrowser>()&&!Conservative()){OpenStoreBrowser();return;}
        if(IsGameEntry(index)&&!safe_mode){
            if(LaunchFlags(entries->GetEntries()[index].app_info.app_id)&1)LaunchTitle(index);else OpenGamePage(index);
        }else launch(index);
    }
    void GlassShell::OpenGamePage(u32 index){
        auto &all=entries->GetEntries();
        if(index>=all.size()||!all[index].Is<EntryType::Application>())return;
        CloseHub();hub_id=all[index].app_info.app_id;hub_mode=1;hub_focus=0;dock_focus=-1;
        hub_stats_pending=!safe_mode;ResetTrailer(true);hits.clear();touched=true;
    }
    void GlassShell::TitleOptions(){
        const auto list=List();
        if(focus<0||focus>=static_cast<int>(list.size()))return;
        const auto &e=entries->GetEntries()[list[focus]];
        if(!e.Is<EntryType::Application>()){
            g_MenuApplication->ShowNotification("Game Hub is available for installed titles.");return;
        }
        OpenGamePage(list[focus]);
    }
    bool GlassShell::EnsureAchievementJournal(){
        const auto uid=g_GlobalSettings.system_status.selected_user;
        if(!accountUidIsValid(&uid)||safe_mode){achievement_ready=false;achievement_path.clear();achievement_journal={};achievement_dirty=false;return false;}
        char path[180]{};
        snprintf(path,sizeof(path),"%s.achievements.%016llx%016llx",PrefsPath(),static_cast<unsigned long long>(uid.uid[0]),static_cast<unsigned long long>(uid.uid[1]));
        if(achievement_path==path)return achievement_ready;
        achievement_path=path;achievement_dirty=false;
        achievement_ready=achievement_journal.Load(achievement_path);
        if(!achievement_ready)g_MenuApplication->ShowNotification("Achievement journal unavailable; existing file preserved");
        return achievement_ready;
    }
    bool GlassShell::SaveAchievementJournal(){
        if(!achievement_ready)return false;
        if(!achievement_dirty)return true;
        if(!achievement_journal.Save(achievement_path)){
            g_MenuApplication->ShowNotification("Could not save achievement history");return false;
        }
        achievement_dirty=false;return true;
    }
    const ul::glassnx::TitleProgress *GlassShell::HubProgress() const{
        if(!achievement_ready)return nullptr;
        const auto it=achievement_journal.titles.find(hub_id);
        return it==achievement_journal.titles.end()?nullptr:&it->second;
    }
    void GlassShell::ObserveAchievements(){
        if(!hub_stats_valid||!EnsureAchievementJournal())return;
        const auto now=std::time(nullptr);if(now<=0)return;
        const auto prev=achievement_journal.titles.find(hub_id);
        const auto minutes=hub_play_ns/60000000000ULL;
        if(prev!=achievement_journal.titles.end()&&prev->second.observed&&prev->second.minutes>=minutes&&prev->second.launches>=hub_launches&&!achievement_dirty)return;
        const auto newly=achievement_journal.Observe(hub_id,minutes,hub_launches,static_cast<u64>(now));
        achievement_dirty=true;
        if(!SaveAchievementJournal())return;
        if(newly)PlayPrismSound(2);
        for(unsigned i=0;i<6;++i)if(newly&(1u<<i))
            g_MenuApplication->ShowNotification(std::string("Achievement unlocked: ")+ul::glassnx::AchievementDefs[i].name);
    }
    void GlassShell::ReadSmoProgress(){
        smo_ready=false;smo_journal={};smo_status.clear();
        if(hub_id!=ul::glassnx::SmoTitleId)return;
        if(!EnsureAchievementJournal()){smo_status="Profile journal unavailable";return;}
        const auto path=achievement_path+".smo";
        if(!smo_journal.Load(path)){smo_status="Goal journal invalid; existing file preserved";return;}
        smo_ready=true;
        if(Conservative()){smo_status="Close the game to scan its save";return;}
        const auto uid=g_GlobalSettings.system_status.selected_user;
        if(!accountUidIsValid(&uid)){smo_status="Select a Nintendo profile";return;}
        FsSaveDataAttribute attr{};attr.application_id=hub_id;attr.uid=uid;
        attr.save_data_type=FsSaveDataType_Account;
        FsFileSystem save{};
        const auto rc=fsOpenReadOnlySaveDataFileSystem(&save,FsSaveDataSpaceId_User,&attr);
        if(R_FAILED(rc)){smo_status="Read-only save unavailable for this profile";return;}
        FsFile file{};
        const auto open=fsFsOpenFile(&save,"/File1.bin",FsOpenMode_Read,&file);
        if(R_FAILED(open)){fsFsClose(&save);smo_status="Save slot 1 unavailable";return;}
        s64 size=0;u64 actual=0;std::vector<std::uint8_t> bytes;
        bool read=R_SUCCEEDED(fsFileGetSize(&file,&size))&&size>=32&&static_cast<u64>(size)<=ul::glassnx::SmoMaxSave;
        if(read){
            bytes.resize(static_cast<size_t>(size));
            read=R_SUCCEEDED(fsFileRead(&file,0,bytes.data(),bytes.size(),0,&actual))&&actual==bytes.size();
        }
        fsFileClose(&file);fsFsClose(&save);
        ul::glassnx::SmoProgress progress{};
        if(!read||!ul::glassnx::SmoReader(bytes).Read(progress)){smo_status="Unsupported or invalid slot 1 save";return;}
        const auto now=std::time(nullptr);
        if(now<=0){smo_status="System time unavailable";return;}
        auto next=smo_journal;
        const unsigned newly=next.Observe(progress,static_cast<u64>(now));
        if(!smo_journal.observed||next.best.moons!=smo_journal.best.moons||next.best.worlds!=smo_journal.best.worlds){
            if(!next.Save(path)){smo_status="Could not persist goals; retry refresh";return;}
            smo_journal=next;
        }
        smo_status="Slot 1 read successfully";
        if(newly)PlayPrismSound(2);
        for(size_t i=0;i<ul::glassnx::SmoGoals.size();++i)if(newly&(1u<<i))
            g_MenuApplication->ShowNotification(std::string("Achievement unlocked: ")+ul::glassnx::SmoGoals[i].name);
    }
    void GlassShell::ReadHubStats(){
        hub_stats_pending=false;hub_first_played=hub_last_played=0;
        hub_stats_valid=false;hub_play_ns=hub_launches=0;
        EnsureAchievementJournal();
        if(!hub_id||safe_mode)return;
        const auto uid=g_GlobalSettings.system_status.selected_user;
        if(!accountUidIsValid(&uid))return;
        if(R_SUCCEEDED(pdmqryInitialize())){
            PdmPlayStatistics stats{};
            const auto rc=pdmqryQueryPlayStatisticsByApplicationIdAndUserAccountId(hub_id,uid,false,&stats);
            pdmqryExit();
            if(R_SUCCEEDED(rc)&&stats.program_id==hub_id){
                hub_play_ns=stats.playtime;hub_launches=stats.total_launches;hub_stats_valid=true;
                hub_first_played=stats.first_timestamp_user;hub_last_played=stats.last_timestamp_user;
            }
        }
        // Some HOME configurations deny pdm:qry; try the per-user applet API.
        if(!hub_stats_valid&&appletGetAppletType()==AppletType_Application){
            PdmApplicationPlayStatistics stats{};s32 count=0;const u64 id=hub_id;
            if(R_SUCCEEDED(appletQueryApplicationPlayStatisticsByUid(uid,&stats,&id,1,&count))&&count==1&&stats.application_id==id){
                hub_play_ns=stats.playtime;hub_launches=stats.total_launches;hub_stats_valid=true;
            }
        }
        ObserveAchievements();
        ReadSmoProgress();
    }
    std::string GlassShell::HubDate(u64 timestamp) const{
        if(!timestamp||timestamp>253402300799ULL)return "Unavailable";
        const time_t t=static_cast<time_t>(timestamp);struct tm value{};
        if(!gmtime_r(&t,&value))return "Unavailable";
        char out[32]={};if(!strftime(out,sizeof(out),"%b %d, %Y",&value))return "Unavailable";
        return out;
    }
    std::string GlassShell::HubPlaytime() const{
        if(hub_stats_pending)return "Loading...";
        if(!hub_stats_valid)return "Unavailable";
        const auto minutes=hub_play_ns/60000000000ULL;
        if(minutes==0&&hub_play_ns>0)return "Under 1 min";
        if(minutes<60)return std::to_string(minutes)+" min";
        return std::to_string(minutes/60)+"h "+std::to_string(minutes%60)+"m";
    }
    void GlassShell::ReturnGamePage(int focus_index){
        // Keep this title snapshot for the overview. No re-scan on Back.
        if(hub_screen_page){hub_screen_page=0;LoadHubThumbnails();}
        hub_mode=1;hub_focus=focus_index;ResetTrailer(false);hits.clear();touched=true;
    }
    void GlassShell::OpenHubScreens(){
        if(Conservative()){g_MenuApplication->ShowNotification("Close the suspended game and disable Safe Mode to load screenshots");return;}
        hub_mode=8;hub_focus=0;media_focus=0;hub_screen_page=0;hub_screens.clear();hub_thumbnails={};hub_album_checked=true;
        hub_album_available=hub_album_partial=false;hits.clear();touched=true;
        if(R_FAILED(capsaInitialize()))return;
        for(auto storage:{CapsAlbumStorage_Nand,CapsAlbumStorage_Sd}){
            bool mounted=false;
            if(R_FAILED(capsaIsAlbumMounted(storage,&mounted))){hub_album_partial=true;continue;}
            if(!mounted)continue;
            u64 count=0;
            if(R_FAILED(capsaGetAlbumFileCount(storage,&count))){hub_album_partial=true;continue;}
            if(!count){hub_album_available=true;continue;}
            const u64 limit=std::min<u64>(count,16384);
            if(limit<count)hub_album_partial=true;
            std::vector<CapsAlbumEntry> list(static_cast<size_t>(limit));u64 actual=0;
            if(R_FAILED(capsaGetAlbumFileList(storage,&actual,list.data(),limit))){hub_album_partial=true;continue;}
            hub_album_available=true;
            if(actual>limit)hub_album_partial=true;
            for(size_t i=0;i<std::min(actual,limit);++i){
                const auto &id=list[i].file_id;
                if(id.application_id==hub_id&&(id.content==CapsAlbumFileContents_ScreenShot||id.content==CapsAlbumFileContents_Movie))hub_screens.push_back(id);
            }
        }
        capsaExit();
        const auto date=[](const CapsAlbumFileId &id){const auto &d=id.datetime;return std::make_tuple(d.year,d.month,d.day,d.hour,d.minute,d.second,d.id);};
        std::stable_sort(hub_screens.begin(),hub_screens.end(),[&](const auto &a,const auto &b){return date(a)>date(b);});
        LoadHubThumbnails();
    }
    void GlassShell::LoadHubThumbnails(){
        hub_thumbnails={};
        if(Conservative()||hub_screens.empty()||R_FAILED(capsaInitialize()))return;
        // Four 320x180 thumbnail textures, no full-size image decoding in HOME.
        std::vector<u8> jpeg(512*1024);
        for(size_t i=0;i<4&&hub_screen_page*4+i<hub_screens.size();++i){
            u64 bytes=0;
            if(R_FAILED(capsaLoadAlbumFileThumbnail(&hub_screens[hub_screen_page*4+i],&bytes,jpeg.data(),jpeg.size()))||!bytes||bytes>jpeg.size())continue;
            auto rw=SDL_RWFromConstMem(jpeg.data(),static_cast<int>(bytes));if(!rw)continue;
            auto img=IMG_Load_RW(rw,1);if(!img)continue;
            if(img->w==320&&img->h==180){
                auto tex=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),img);
                if(tex)hub_thumbnails[i]=pu::sdl2::TextureHandle::New(tex);
            }
            SDL_FreeSurface(img);
        }
        capsaExit();hits.clear();
    }
    void GlassShell::GameHeroFade(Renderer &r,int y,int height){
        // 1x256 straight-alpha ramp: reusable, no per-frame rasterization or GPU target.
        if(!hub_gradient&&!hub_gradient_attempted&&!Conservative()){
            hub_gradient_attempted=true;
            std::array<u8,256*4> pixels{};
            for(int i=0;i<256;++i){
                const float t=float(i)/255.f;
                pixels[i*4]=15;pixels[i*4+1]=23;pixels[i*4+2]=38;
                pixels[i*4+3]=static_cast<u8>(255.f*t*t*(3.f-2.f*t)+.5f);
            }
            auto tex=SDL_CreateTexture(pu::ui::render::GetMainRenderer(),SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,1,256);
            if(tex){
                if(SDL_UpdateTexture(tex,nullptr,pixels.data(),4)==0&&SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND)==0){
                    SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear);hub_gradient=pu::sdl2::TextureHandle::New(tex);
                }else SDL_DestroyTexture(tex);
            }
        }
        if(hub_gradient)Picture(r,hub_gradient,0,y,1920,height);
        else for(int i=0;i<16;++i){
            const float t=float(i+1)/16.f;
            const int top=y+i*height/16,bottom=y+(i+1)*height/16;
            r->RenderRectangleFill({15,23,38,static_cast<u8>(255.f*t*t*(3.f-2.f*t)+.5f)},0,top,1920,bottom-top);
        }
    }
    void GlassShell::GamePlayIcon(Renderer &r,int x,int y,int size){
        // Dedicated filled triangle, independent of optional theme glyph assets.
        if(!hub_play_icon&&!hub_play_attempted&&!Conservative()){
            hub_play_attempted=true;
            std::array<u8,48*48*4> pixels{};
            for(int py=0;py<48;++py)for(int px=0;px<48;++px){
                const float edge=std::min(float(px)-8.f,36.f-float(px)-1.4f*std::abs(float(py)-23.5f));
                const auto p=(py*48+px)*4;
                pixels[p]=pixels[p+1]=pixels[p+2]=255;pixels[p+3]=static_cast<u8>(255.f*std::clamp(edge+.5f,0.f,1.f));
            }
            auto tex=SDL_CreateTexture(pu::ui::render::GetMainRenderer(),SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,48,48);
            if(tex){
                if(SDL_UpdateTexture(tex,nullptr,pixels.data(),48*4)==0&&SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND)==0){
                    SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear);hub_play_icon=pu::sdl2::TextureHandle::New(tex);
                }else SDL_DestroyTexture(tex);
            }
        }
        if(hub_play_icon)Picture(r,hub_play_icon,x,y,size,size);
        else {
            auto rr=pu::ui::render::GetMainRenderer();
            SDL_SetRenderDrawColor(rr,255,255,255,255);
            for(int i=0;i<size/2;++i){
                const int half=(size/2-i)*2/3;
                SDL_RenderDrawLine(rr,x+size/5+i,y+size/2-half,x+size/5+i,y+size/2+half);
            }
        }
    }
    std::string GlassShell::TrailerPath() const{
        char path[96]{};
        snprintf(path,sizeof(path),"sdmc:/glassnx/trailers/%016llx.gnxt",static_cast<unsigned long long>(hub_id));
        return path;
    }
    void GlassShell::StopTrailer(){
        if(trailer_file){fclose(trailer_file);trailer_file=nullptr;}
        trailer_texture.reset();std::vector<unsigned char>().swap(trailer_bytes);
        trailer_remaining=0;
    }
    void GlassShell::ResetTrailer(bool new_visit){
        StopTrailer();
        trailer_idle=std::chrono::steady_clock::now();trailer_attempted=false;
        if(new_visit){
            trailer_enabled=ul::glassnx::TrailerAutoplay(trailer_opt_outs,hub_id);trailer_available=false;
            struct stat st{};
            const auto path=TrailerPath();
            if(!Conservative()&&stat(path.c_str(),&st)==0&&S_ISREG(st.st_mode)&&st.st_size>=12&&
                static_cast<u64>(st.st_size)<=12ULL+ul::glassnx::TrailerMaxFrames*(4ULL+ul::glassnx::TrailerMaxFrameBytes))
                trailer_available=true;
        }
    }
    void GlassShell::ToggleTrailer(){
        if(!trailer_available||Conservative()||!motion)return;
        trailer_enabled=!trailer_enabled;ResetTrailer(false);
        g_MenuApplication->ShowNotification(trailer_enabled?"Trailer autoplay enabled for this visit":"Trailer autoplay paused for this visit");
    }
    void GlassShell::ToggleTrailerPreference(){
        using namespace ul::glassnx;
        if(!hub_id)return;
        auto next=trailer_opt_outs;
        const bool enabled=!TrailerAutoplay(next,hub_id);
        if(enabled)next.erase(hub_id);
        else if(next.size()<TrailerOptOutLimit)next.insert(hub_id);
        else{g_MenuApplication->ShowNotification("Trailer preference limit reached");return;}
        auto fp=fopen(TrailerPrefsTemp,"wb");
        if(!fp){g_MenuApplication->ShowNotification("Could not save trailer preference");return;}
        bool ok=WriteTrailerOptOuts(fp,next);
        if(fclose(fp)!=0)ok=false;
        if(!ok||rename(TrailerPrefsTemp,TrailerPrefsPath)!=0){
            remove(TrailerPrefsTemp);
            g_MenuApplication->ShowNotification("Could not save trailer preference");return;
        }
        trailer_opt_outs.swap(next);
        trailer_enabled=enabled;ResetTrailer(false);
        g_MenuApplication->ShowNotification(enabled?"Trailer autoplay saved: On":"Trailer autoplay saved: Off");
    }
    void GlassShell::UpdateTrailer(){
        using namespace ul::glassnx;
        if(hub_mode!=1||Conservative()||!trailer_enabled||!motion){StopTrailer();trailer_attempted=true;return;}
        const auto now=std::chrono::steady_clock::now();
        if(!trailer_file){
            const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-trailer_idle).count();
            if(elapsed<0||!TrailerReady(static_cast<u64>(elapsed),true,trailer_available,trailer_attempted))return;
            trailer_attempted=true;
            trailer_file=fopen(TrailerPath().c_str(),"rb");if(!trailer_file)return;
            unsigned char header[12]{};
            if(fread(header,1,sizeof(header),trailer_file)!=sizeof(header)||!(trailer_remaining=TrailerHeader(header,sizeof(header)))){StopTrailer();return;}
            auto tex=SDL_CreateTexture(pu::ui::render::GetMainRenderer(),SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,TrailerWidth,TrailerHeight);
            if(!tex){StopTrailer();return;}
            SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear);trailer_texture=pu::sdl2::TextureHandle::New(tex);
            trailer_next=now;
        }
        if(now<trailer_next)return;
        if(!trailer_remaining){StopTrailer();return;}
        // No catch-up burst after a slow frame. Keep one decode per tick.
        trailer_next=now+std::chrono::milliseconds(TrailerFrameMs);
        unsigned char bytes[4]{};
        if(fread(bytes,1,4,trailer_file)!=4){StopTrailer();return;}
        const auto length=TrailerLE(bytes);
        if(!length||length>TrailerMaxFrameBytes){StopTrailer();return;}
        trailer_bytes.resize(length);
        if(fread(trailer_bytes.data(),1,length,trailer_file)!=length||!TrailerJpeg(trailer_bytes.data(),length)){StopTrailer();return;}
        auto rw=SDL_RWFromConstMem(trailer_bytes.data(),static_cast<int>(length));
        if(!rw){StopTrailer();return;}
        auto decoded=IMG_LoadTyped_RW(rw,1,"JPG");
        if(!decoded){StopTrailer();return;}
        SDL_Surface *rgba=nullptr;
        if(decoded->w==static_cast<int>(TrailerWidth)&&decoded->h==static_cast<int>(TrailerHeight))
            rgba=SDL_ConvertSurfaceFormat(decoded,SDL_PIXELFORMAT_RGBA32,0);
        SDL_FreeSurface(decoded);
        if(!rgba){StopTrailer();return;}
        const bool ok=SDL_UpdateTexture(trailer_texture->Get(),nullptr,rgba->pixels,rgba->pitch)==0;
        SDL_FreeSurface(rgba);
        if(!ok){StopTrailer();return;}
        --trailer_remaining;
    }
    void GlassShell::RenderGamePage(Renderer &r){
        using namespace ul::glassnx;
        const int idx=HubEntry();if(idx<0){CloseHub();return;}
        auto &e=entries->GetEntries()[idx];
        const bool suspended=g_GlobalSettings.IsEntrySuspended(e);
        UpdateTrailer();
        const bool preview=bool(trailer_texture),conservative=Conservative();
        const auto name=DisplayName(static_cast<u32>(idx));
        const auto wide=conservative?pu::sdl2::TextureHandle::Ref{}:Banner(hub_id);
        auto icon=CustomIcon(hub_id);if(!icon)icon=entries->GlassIcon(static_cast<u32>(idx),icon_budget);
        if(!icon)icon=GetDefaultApplicationIconTexture();
        const pu::ui::Color base{15,23,38,255},panel{28,40,62,242};
        r->RenderRectangleFill(base,0,0,1920,1080);

        // A restrained backdrop keeps the title legible even on white box art.
        if(wide)Cover(r,wide,0,0,1920,642);
        else r->RenderRectangleFill(AccentColor({29,47,75,255}),0,0,1920,642);
        r->RenderRectangleFill({10,17,34,184},0,0,1920,642);
        GameHeroFade(r,185,457);

        const auto back=GameCenterBack;
        FillShape(r,{18,30,49,235},back.x,back.y,back.w,back.h,29);
        OutlineShape(r,{185,207,237,112},back.x,back.y,back.w,back.h,29);
        Hint(r,back.x+13,back.y+10,back.w-25,"B","Library");
        hits.push_back({back.x,back.y,back.w,back.h,[this](){CloseHub();}});

        if(icon){
            FillShape(r,{14,25,45,238},76,135,130,130,26);
            RoundedArt(r,icon,81,140,120,120,23);
            OutlineShape(r,{227,240,255,140},76,135,130,130,26);
        }
        Label(r,"GAME CENTER  /  OVERVIEW",228,148,27,720);
        Label(r,suspended?"Game suspended":"Nintendo Switch",228,191,37,720);
        Label(r,e.control.author.empty()?"Installed title":e.control.author,228,233,27,720);
        Label(r,name,76,272,112,914);

        const auto hero=GameCenterHero;
        FillShape(r,{7,13,28,230},hero.x,hero.y+9,hero.w,hero.h,40);
        FillShape(r,AccentColor({34,53,82,255}),hero.x,hero.y,hero.w,hero.h,40);
        if(preview||wide)RoundedArt(r,preview?trailer_texture:wide,hero.x+10,hero.y+10,hero.w-20,hero.h-30,32);
        else {
            // Render the square icon as a floating cartridge rather than stretch it.
            FillShape(r,{128,173,229,83},hero.x+209,hero.y+59,406,354,80);
            FillShape(r,{14,23,41,225},hero.x+256,hero.y+86,312,312,53);
            if(icon)RoundedArt(r,icon,hero.x+267,hero.y+97,290,290,47);
            OutlineShape(r,{230,243,255,135},hero.x+256,hero.y+86,312,312,53);
        }
        OutlineShape(r,{216,237,255,167},hero.x,hero.y,hero.w,hero.h,40);
        FillShape(r,{12,21,36,234},hero.x+24,hero.y+24,preview?260:221,52,24);
        Label(r,preview?"TRAILER  /  MUTED":"GAME ARTWORK",hero.x+44,hero.y+35,27,preview?220:183);
        if(!preview&&trailer_available&&!conservative){
            FillShape(r,{12,21,36,231},hero.x+24,hero.Bottom()-81,491,56,27);
            Label(r,!motion?"Reduced motion: trailer off":!trailer_enabled?
                      (ul::glassnx::TrailerAutoplay(trailer_opt_outs,hub_id)?"Paused for this visit":"Trailer autoplay off"):trailer_attempted?"Artwork restored":"Trailer after 10 sec idle",
                  hero.x+44,hero.Bottom()-70,27,451);
        }

        const auto card=[&](int i,int radius,pu::ui::Color tint){
            const auto a=GameCenterActions[i];
            const bool selected=hub_focus==i;
            FillShape(r,selected?AccentColor(tint):tint,a.x,a.y,a.w,a.h,radius);
            OutlineShape(r,selected?pu::ui::Color{235,248,255,255}:pu::ui::Color{159,187,224,118},a.x,a.y,a.w,a.h,radius);
            if(selected&&!conservative)OutlineShape(r,{188,221,255,149},a.x-3,a.y-3,a.w+6,a.h+6,radius+3);
            hits.push_back({a.x,a.y,a.w,a.h,[this,i](){hub_focus=i;HubAction(i);}});
            return a;
        };
        const auto play=card(0,38,hub_focus==0?pu::ui::Color{45,131,109,255}:pu::ui::Color{34,92,82,255});
        FillShape(r,{14,55,54,210},play.x+15,play.y+15,68,68,34);
        GamePlayIcon(r,play.x+25,play.y+25,48);
        Label(r,suspended?"Resume":"Play",play.x+101,play.y+18,45,play.w-123);
        const auto favorite=card(1,38,hub_focus==1?pu::ui::Color{66,84,127,255}:panel);
        Glyph(r,"star",favorite.x+21,favorite.y+28,40);
        Label(r,Favorite(hub_id)?"Favorited":"Favorite",favorite.x+77,favorite.y+24,37,favorite.w-98);

        const auto stats=GameCenterStats;
        FillShape(r,{23,36,57,246},stats.x,stats.y,stats.w,stats.h,27);
        OutlineShape(r,{142,177,222,106},stats.x,stats.y,stats.w,stats.h,27);
        const auto metric=[&](int i,const char *key,const std::string &value){
            const int cell=stats.w/4,x=stats.x+i*cell;
            if(i)r->RenderRectangleFill({134,164,203,91},x,stats.y+20,2,65);
            Label(r,key,x+25,stats.y+10,27,cell-49);
            Label(r,value,x+25,stats.y+44,37,cell-49);
        };
        metric(0,"PLAY TIME",HubPlaytime());
        metric(1,"LAUNCHES",hub_stats_valid?std::to_string(hub_launches):"Unavailable");
        metric(2,"LAST PLAYED",HubDate(hub_last_played));
        metric(3,"FIRST PLAYED",HubDate(hub_first_played));

        const auto heading=[&](GameCenterRect a,const char *glyph,const char *title,pu::ui::Color color){
            FillShape(r,color,a.x+20,a.y+16,58,58,29);
            Glyph(r,glyph,a.x+32,a.y+28,34);
            Label(r,title,a.x+94,a.y+20,37,a.w-300);
        };
        const auto media=card(4,28,hub_focus==4?pu::ui::Color{44,65,97,255}:panel);
        heading(media,"album","Screenshots & media",{48,90,132,255});
        Label(r,hub_album_checked?(hub_album_available?std::to_string(hub_screens.size())+(hub_album_partial?" (partial)":" captures"):"Unavailable"):"Open gallery",
              media.Right()-210,media.y+29,27,190);
        if(hub_screens.empty()){
            Label(r,!hub_album_checked?"Your captured moments":hub_album_available?"No captures found":"Album unavailable",
                  media.x+24,media.y+97,37,media.w-48);
            Label(r,hub_album_checked?"Open the gallery to check again.":"Open to load this game's Album screenshots.",
                  media.x+24,media.y+150,27,media.w-48);
        }else{
            for(size_t i=0;i<3&&i<hub_screens.size();++i){
                const int x=media.x+22+int(i)*278,y=media.y+79;
                if(hub_thumbnails[i])RoundedArt(r,hub_thumbnails[i],x,y,232,130,15);
                else {FillShape(r,{42,56,78,255},x,y,232,130,15);Glyph(r,"album",x+94,y+43,44);}
            }
        }

        const auto hours=hub_play_ns/3600000000000ULL;
        const bool earned[]={hub_launches>=1,hub_launches>=5,hub_launches>=20,hours>=1,hours>=10,hours>=50};
        const auto progress=HubProgress();
        const bool smo=hub_id==SmoTitleId;
        const int total=smo?12:6;
        int count=0;for(unsigned i=0;i<6;++i)if((progress&&progress->unlocked[i])||(hub_stats_valid&&earned[i]))++count;
        if(smo)count=smo_ready?static_cast<int>(smo_journal.Count()):0;
        const bool known=smo?smo_ready&&smo_journal.observed:hub_stats_valid||progress;
        const auto goals=card(5,28,hub_focus==5?pu::ui::Color{44,65,97,255}:panel);
        heading(goals,"star","Achievements",{108,76,128,255});
        Label(r,known?std::to_string(count)+" / "+std::to_string(total):"Unknown",goals.Right()-190,goals.y+27,30,169);
        FillShape(r,{63,80,105,255},goals.x+24,goals.y+82,goals.w-48,10,4);
        if(known&&count)FillShape(r,{120,220,183,255},goals.x+24,goals.y+82,(goals.w-48)*std::clamp(count,0,total)/total,10,4);
        for(int i=0;i<6;++i){
            const int x=goals.x+25+i*137,y=goals.y+102;
            const bool done=smo?(smo_ready&&smo_journal.unlocked[i]):(progress&&progress->unlocked[i])||(hub_stats_valid&&earned[i]);
            FillShape(r,done?pu::ui::Color{54,103,91,255}:pu::ui::Color{40,55,77,255},x,y,113,62,20);
            Glyph(r,done?"star":"lock",x+39,y+13,35);
        }
        std::string next=known?"All local milestones earned":"Open achievements for details";
        if(known)for(unsigned i=0;i<6;++i)if(!((progress&&progress->unlocked[i])||(hub_stats_valid&&earned[i]))){next=std::string("Next: ")+AchievementDefs[i].name;break;}
        if(smo){
            next="Odyssey goals  /  Slot 1";
            if(known){next="All Odyssey goals earned";for(size_t i=0;i<SmoGoals.size();++i)if(!smo_journal.unlocked[i]){next=std::string("Next: ")+SmoGoals[i].name;break;}}
            else if(!smo_status.empty())next=smo_status;
        }
        Label(r,next,goals.x+24,goals.y+176,27,goals.w-48);

        const auto short_action=[&](int i,const char *glyph,const char *title){
            const auto a=card(i,24,hub_focus==i?pu::ui::Color{63,81,122,255}:panel);
            Glyph(r,glyph,a.x+22,a.y+17,36);
            Label(r,title,a.x+74,a.y+16,30,a.w-100);
        };
        short_action(2,"palette","Artwork Studio");
        short_action(3,"settings","Game customization");
        const auto footer=GameCenterFooter;
        Hint(r,footer.x,footer.y,220,"A",hub_focus==0?(suspended?"Resume":"Play"):"Select");
        Hint(r,footer.x+239,footer.y,190,"B","Back");Hint(r,footer.x+444,footer.y,250,"D","Navigate");
        Hint(r,footer.x+714,footer.y,310,"Y","Refresh stats");
        if(trailer_available&&!conservative&&motion)Hint(r,footer.x+1034,footer.y,290,"X","Trailer this visit");
        if(diagnostics){char timing[96]={};snprintf(timing,sizeof(timing),"%.1f FPS | %.0f%% late",display_fps,display_late);Label(r,timing,1430,1022,27,414);}
    }
    void GlassShell::OpenCapture(size_t index){
        if(index>=hub_screens.size()||Conservative())return;
        const auto &id=hub_screens[index];
        if(id.content==CapsAlbumFileContents_Movie){
            g_MenuApplication->ShowNotification("Video playback is available in system Album (X)");return;
        }
        if(R_FAILED(capsaInitialize()))return;
        pu::sdl2::TextureHandle::Ref next_capture;
        u64 bytes=0;
        if(R_SUCCEEDED(capsaGetAlbumFileSize(&id,&bytes))&&bytes&&bytes<=8*1024*1024){
            std::vector<u8> rgba(1280*720*4),work(static_cast<size_t>(bytes));
            u64 w=0,h=0;
            const auto rc=capsaLoadAlbumScreenShotImage(&w,&h,&id,rgba.data(),rgba.size(),work.data(),work.size());
            if(R_SUCCEEDED(rc)&&w==1280&&h==720){
                auto tex=SDL_CreateTexture(pu::ui::render::GetMainRenderer(),SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,1280,720);
                if(tex){
                    if(SDL_UpdateTexture(tex,nullptr,rgba.data(),1280*4)==0){
                        SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear);next_capture=pu::sdl2::TextureHandle::New(tex);
                    }else SDL_DestroyTexture(tex);
                }
            }
        }
        capsaExit();
        if(next_capture){full_capture=next_capture;media_focus=index;capture_controls=true;hub_mode=11;hits.clear();touched=true;}
        else g_MenuApplication->ShowNotification("Could not load full-resolution screenshot");
    }
    void GlassShell::CloseCapture(){
        full_capture.reset();
        if(media_focus/4!=hub_screen_page){hub_screen_page=media_focus/4;LoadHubThumbnails();}
        hub_mode=8;hits.clear();touched=true;
    }
    void GlassShell::NavigateCapture(int direction){
        if(direction!=1&&direction!=-1)return;
        for(int i=static_cast<int>(media_focus)+direction;i>=0&&i<static_cast<int>(hub_screens.size());i+=direction){
            if(hub_screens[i].content==CapsAlbumFileContents_ScreenShot){OpenCapture(static_cast<size_t>(i));return;}
        }
    }
    void GlassShell::RenderFullCapture(Renderer &r){
        r->RenderRectangleFill({0,0,0,255},0,0,1920,1080);
        Picture(r,full_capture,0,0,1920,1080);
        if(!capture_controls){hits.push_back({0,0,1920,1080,[this](){capture_controls=true;}});return;}
        FillShape(r,{15,23,38,215},40,40,270,65,28);
        Hint(r,58,53,230,"B","Gallery");
        hits.push_back({40,40,270,65,[this](){CloseCapture();}});
        FillShape(r,{15,23,38,215},680,40,560,65,28);
        Label(r,std::to_string(media_focus+1)+" / "+std::to_string(hub_screens.size())+" captures",710,56,30,500);
        Button(r,40,930,300,85,"L  Previous",false,[this](){NavigateCapture(-1);});
        Button(r,1580,930,300,85,"R  Next",false,[this](){NavigateCapture(1);});
        Button(r,750,930,420,85,"A  Hide controls",false,[this](){capture_controls=false;});
    }
    void GlassShell::RenderHubScreens(Renderer &r){
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,"Media gallery",155,123,64,1100);
        const int idx=HubEntry();if(idx<0){CloseHub();return;}
        Label(r,DisplayName(static_cast<u32>(idx)),155,210,37,1150);
        Button(r,1490,112,275,82,"B  Back",false,[this](){ReturnGamePage(4);});
        const auto count=hub_screens.size();
        Label(r,!hub_album_available?"Album access unavailable":std::to_string(count)+(hub_album_partial?" captures found (partial scan)":" captures found"),155,268,30,1500);
        if(!count)Label(r,hub_album_available?"No matching screenshots in accessible Album storage.":"Open the system Album to view your captures.",155,425,37,1500);
        for(size_t i=0;i<4&&hub_screen_page*4+i<count;++i){
            const int x=155+static_cast<int>(i%2)*805,y=325+static_cast<int>(i/2)*280;
            const size_t index=hub_screen_page*4+i;
            FillShape(r,{29,42,61,255},x,y,775,260,26);
            if(index==media_focus)OutlineShape(r,{225,239,255,235},x,y,775,260,26);
            if(hub_thumbnails[i])RoundedArt(r,hub_thumbnails[i],x+12,y+10,435,244,20);
            else Label(r,"Preview unavailable",x+30,y+105,30,400);
            const auto &d=hub_screens[hub_screen_page*4+i].datetime;
            char date[40]={};snprintf(date,sizeof(date),"%04u-%02u-%02u",unsigned(d.year),unsigned(d.month),unsigned(d.day));
            Label(r,date,x+470,y+60,30,280);
            Label(r,hub_screens[index].storage==CapsAlbumStorage_Sd?"SD card":"System memory",x+470,y+110,27,280);
            Label(r,hub_screens[index].content==CapsAlbumFileContents_Movie?"Video clip":"Screenshot",x+470,y+163,27,280);
            hits.push_back({x,y,775,260,[this,index](){media_focus=index;OpenCapture(index);}});
        }
        if(count){
            Button(r,1120,899,290,70,"L  Previous",false,[this](){if(hub_screen_page){--hub_screen_page;media_focus=hub_screen_page*4;LoadHubThumbnails();}});
            Button(r,1420,899,345,70,"R  Next",false,[this](){if((hub_screen_page+1)*4<hub_screens.size()){++hub_screen_page;media_focus=hub_screen_page*4;LoadHubThumbnails();}});
            Label(r,std::to_string(hub_screen_page+1)+"/"+std::to_string((count+3)/4),975,923,27,120);
        }
        Button(r,155,899,490,70,"X  Open system Album",false,[this](){CloseHub();ShowAlbum();});
        Hint(r,665,915,240,"A","View");
    }
    void GlassShell::RenderSmoGoals(Renderer &r){
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,"Odyssey achievements",155,100,64,1250);
        Label(r,"Save-based goals  /  Slot 1  /  Local profile",155,192,30,1450);
        Button(r,1490,112,275,82,"B  Back",false,[this](){ReturnGamePage(5);});
        const char *tabs[]={"Moons","Kingdoms","Activity"};
        for(int i=0;i<3;++i)Button(r,155+i*400,255,375,68,tabs[i],achievement_tab==i,[this,i](){achievement_tab=i;});
        const bool known=smo_ready&&smo_journal.observed;
        Label(r,known?std::to_string(smo_journal.Count())+" / 12 earned  |  "+std::to_string(smo_journal.best.moons)+" distinct moons observed":"Progress not yet observed",155,350,37,1520);
        for(int i=0;i<6;++i){
            const size_t n=static_cast<size_t>(achievement_tab*6+i);
            const auto &goal=ul::glassnx::SmoGoals[n];
            const bool done=known&&smo_journal.unlocked[n]!=0;
            const int x=155+(i%3)*540,y=420+(i/3)*202;
            FillShape(r,done?pu::ui::Color{44,77,66,255}:pu::ui::Color{29,42,61,255},x,y,510,178,24);
            Glyph(r,done?"star":"lock",x+25,y+23,58);
            Label(r,goal.name,x+100,y+14,37,385);
            Label(r,goal.description,x+100,y+65,27,385);
            std::string value=known?(goal.world?"Locked":std::to_string(std::min(smo_journal.best.moons,goal.target))+" / "+std::to_string(goal.target)):"Unknown";
            if(done)value="Seen "+HubDate(smo_journal.unlocked[n]);
            Label(r,value,x+100,y+119,27,385);
        }
        Label(r,smo_status.empty()?"No save scan yet":smo_status,155,850,30,1500);
        Label(r,"Read-only save scan; progress updates after closing the game.",155,900,27,1500);
        Hint(r,155,970,240,"B","Back");Hint(r,420,970,350,"Y","Refresh");Hint(r,800,970,340,"LR","Tabs");
    }
    void GlassShell::RenderHubMilestones(Renderer &r){
        if(hub_id==ul::glassnx::SmoTitleId&&achievement_tab<2){RenderSmoGoals(r);return;}
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,"Achievements",155,123,64,1100);
        const int idx=HubEntry();if(idx<0){CloseHub();return;}
        Label(r,DisplayName(static_cast<u32>(idx)),155,210,37,1150);
        Button(r,1490,112,275,82,"B  Back",false,[this](){ReturnGamePage(5);});
        Label(r,"GlassNX activity milestones  /  Not in-game achievements",155,275,30,1520);
        if(hub_id==ul::glassnx::SmoTitleId)Button(r,1185,250,580,70,"L  Odyssey goals",false,[this](){achievement_tab=1;});
        const char *names[]={"First launch","Regular player","Dedicated player","First hour","Ten hours","Fifty hours"};
        const char *descs[]={"Launch once","Launch 5 times","Launch 20 times","Play for 1 hour","Play for 10 hours","Play for 50 hours"};
        const auto hours=hub_play_ns/3600000000000ULL;
        const bool earned[]={hub_launches>=1,hub_launches>=5,hub_launches>=20,hours>=1,hours>=10,hours>=50};
        const auto progress=HubProgress();
        int unlocked=0;for(unsigned i=0;i<6;++i)if((progress&&progress->unlocked[i])||(hub_stats_valid&&earned[i]))++unlocked;
        Label(r,(hub_stats_valid||progress)?std::to_string(unlocked)+" / 6 earned":"Progress unavailable",155,330,37,1450);
        for(int i=0;i<6;++i){
            const int x=155+(i%3)*540,y=405+(i/3)*220;
            const bool done=(progress&&progress->unlocked[i])||(hub_stats_valid&&earned[i]);
            FillShape(r,done?pu::ui::Color{44,77,66,255}:pu::ui::Color{29,42,61,255},x,y,510,190,28);
            Glyph(r,done?"star":"lock",x+25,y+25,58);
            Label(r,names[i],x+100,y+20,37,385);
            Label(r,descs[i],x+100,y+70,27,385);
            const auto &def=ul::glassnx::AchievementDefs[i];
            const auto value=def.time?(progress?progress->minutes:hub_play_ns/60000000000ULL):(progress?progress->launches:hub_launches);
            Label(r,done?(progress&&progress->unlocked[i]?"Seen "+HubDate(progress->unlocked[i]):"Earned"):(hub_stats_valid||progress)?std::to_string(std::min<u64>(value,def.target))+" / "+std::to_string(def.target)+(def.time?" min":" launches"):"Unknown",x+100,y+124,27,385);
        }
        Label(r,"Dates indicate first observation, not necessarily original unlock time.",155,865,27,1500);
        Hint(r,155,930,240,"B","Back");Hint(r,420,930,310,"Y","Refresh stats");
    }
    void GlassShell::OpenGamingActivity(){
        EnsureAchievementJournal();trophy_view=false;activity_page=0;hub_mode=10;hits.clear();touched=true;
    }
    void GlassShell::ToggleTrophies(){
        trophy_view=!trophy_view;
        activity_page=0;
        hits.clear();
        if(!trophy_view)return;
        trophy_goals.clear();
        smo_ready=EnsureAchievementJournal()&&smo_journal.Load(achievement_path+".smo");
        if(smo_ready)trophy_goals=smo_journal.EarnedByObservation();
    }
    void GlassShell::RenderTrophies(Renderer &r){
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,"Trophy cabinet",100,85,64,925);
        Button(r,1090,90,380,80,"Y  Activity",false,[this](){ToggleTrophies();});
        Button(r,1500,90,300,80,"B  Profile",false,[this](){OpenProfileOverview();});
        if(!smo_ready||!smo_journal.observed){
            Label(r,smo_ready?"Close Super Mario Odyssey and open its game page to import slot 1.":"The selected profile’s goal journal is unavailable.",100,300,36,1660);
            return;
        }
        const auto earned=trophy_goals.size();
        const auto available=ul::glassnx::SmoGoals.size();
        Label(r,"Super Mario Odyssey  /  "+std::to_string(earned)+" of "+std::to_string(available)+" goals  /  "+std::to_string(100*earned/available)+"%",100,191,36,1700);
        Label(r,"Player level "+std::to_string(1+earned/3)+"  ·  One level per three goals  ·  Best observed: "+std::to_string(smo_journal.best.moons)+" distinct moons",100,263,31,1710);
        if(!earned)Label(r,"Newly observed goals will appear here.",100,432,38,1550);
        for(size_t row=0;row<4&&activity_page*4+row<earned;++row){
            const auto index=trophy_goals[activity_page*4+row];
            const auto &goal=ul::glassnx::SmoGoals[index];
            const int y=350+static_cast<int>(row)*138;
            FillShape(r,{31,48,67,255},100,y,1720,118,22);
            Glyph(r,"star",132,y+30,55);
            Label(r,goal.name,220,y+10,38,1100);
            Label(r,goal.description,220,y+65,28,1100);
            Label(r,HubDate(smo_journal.unlocked[index]),1430,y+36,30,360);
        }
        if(activity_page)Button(r,750,945,300,74,"L  Previous",false,[this](){--activity_page;});
        if((activity_page+1)*4<earned)Button(r,1070,945,300,74,"R  Next",false,[this](){++activity_page;});
    }
    void GlassShell::RenderGamingActivity(Renderer &r){
        if(trophy_view){RenderTrophies(r);return;}
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,"Gaming activity",100,85,64,1200);
        Label(r,"Recorded launches and activity milestones",100,177,30,1250);
        Button(r,1090,90,380,80,"Y  Trophies",false,[this](){ToggleTrophies();});
        Button(r,1500,90,300,80,"B  Profile",false,[this](){OpenProfileOverview();});
        const auto &events=achievement_journal.events;
        const size_t total=achievement_ready?events.size():0;
        if(!total)Label(r,achievement_ready?"No new activity recorded yet.":"Activity journal unavailable.",100,340,45,1600);
        for(size_t i=0;i<6&&activity_page*6+i<total;++i){
            const auto &e=events[total-1-activity_page*6-i];
            std::string name;
            auto &all=entries->GetEntries();
            for(size_t n=0;n<all.size();++n)if(all[n].Is<EntryType::Application>()&&all[n].app_info.app_id==e.title){name=DisplayName(static_cast<u32>(n));break;}
            if(name.empty()){char id[24]{};snprintf(id,sizeof(id),"%016llx",static_cast<unsigned long long>(e.title));name=id;}
            const int y=250+static_cast<int>(i)*112;
            FillShape(r,{29,42,61,255},100,y,1720,99,20);
            Glyph(r,e.kind?"star":"games",125,y+22,55);
            Label(r,name,205,y+8,37,1080);
            Label(r,e.kind?ul::glassnx::AchievementDefs[e.kind-1].name:"Game launched",205,y+55,27,1080);
            Label(r,HubDate(e.when),1450,y+30,30,345);
        }
        Hint(r,100,965,260,"LR","Pages");
        if(total){
            Button(r,750,945,300,74,"L  Previous",false,[this](){if(activity_page)--activity_page;});
            Button(r,1070,945,300,74,"R  Next",false,[this](){if((activity_page+1)*6<achievement_journal.events.size())++activity_page;});
            Label(r,std::to_string(activity_page+1)+"/"+std::to_string((total+5)/6),1550,965,30,250);
        }
    }
    void GlassShell::OpenProfileOverview(){
        CloseHub();EnsureAchievementJournal();
            profile_unlocks=0;profile_minutes=profile_launches=0;profile_tracked=0;
            profile_showcase.clear();
            if(achievement_ready)for(const auto &p:achievement_journal.titles){
                if(!p.second.observed)continue;
                ++profile_tracked;
                profile_minutes+=std::min<u64>(p.second.minutes,52560000ULL);
                profile_launches+=std::min<u64>(p.second.launches,100000000ULL);
                unsigned earned=0;for(auto date:p.second.unlocked)if(date)++earned;
                profile_unlocks+=earned;if(earned)profile_showcase.push_back({p.first,earned});
            }
            std::sort(profile_showcase.begin(),profile_showcase.end(),[](const auto &a,const auto &b){return a.second==b.second?a.first<b.first:a.second>b.second;});
        hub_mode=2;hub_focus=0;hub_id=0;hits.clear();touched=true;
    }
    void GlassShell::SetHubCategory(int category){
        const u64 id=hub_id;
        if(!id||HubEntry()<0||category<0||category>2)return;
        const auto old=title_categories;
        if(category==0)title_categories.erase(id);
        else{
            if(title_categories.size()>=1024&&!title_categories.count(id)){
                g_MenuApplication->ShowNotification("Library category limit reached");return;
            }
            title_categories[id]=category;
        }
        if(!SaveCategories()){
            title_categories=old;g_MenuApplication->ShowNotification("Could not save title category");return;
        }
        CloseHub();focus=offset=0;
        g_MenuApplication->ShowNotification("Library category saved");
    }
    void GlassShell::CloseFiles(){
        if(!files_open)return;
        files_open=false;files_detail=false;files_focus=0;files_snapshot={};
        files_error.clear();files_info.clear();hits.clear();touched=true;
    }
    void GlassShell::OpenFiles(){
        if(Conservative()){g_MenuApplication->ShowNotification("Close your game and disable Safe Mode to browse files");return;}
        files_open=true;dock_focus=-1;LoadFiles(ul::glassnx::SdRoot);
    }
    void GlassShell::LoadFiles(const std::string &path){
        if(!ul::glassnx::ValidSdPath(path)){files_error="Invalid SD card path";return;}
        files_path=path;files_focus=0;files_detail=false;files_info.clear();files_error.clear();
        // Only explicit navigation/refresh reads the SD card. Rendering is snapshot-only.
        files_snapshot=ul::glassnx::ScanDirectory(files_path);
        if(files_snapshot.error)files_error="Unable to read this folder ("+std::to_string(files_snapshot.error)+")";
        hits.clear();touched=true;
    }
    void GlassShell::FilesBack(){
        if(files_detail){files_detail=false;files_info.clear();return;}
        if(files_path==ul::glassnx::SdRoot){CloseFiles();return;}
        LoadFiles(ul::glassnx::ParentSdPath(files_path));
    }
    void GlassShell::FilesActivate(){
        if(files_focus<0||files_focus>=static_cast<int>(files_snapshot.entries.size()))return;
        const auto item=files_snapshot.entries[files_focus];
        const auto child=ul::glassnx::JoinSdPath(files_path,item.name);
        if(child.empty()){files_error="Path is too long or invalid";return;}
        if(item.directory){LoadFiles(child);return;}
        files_detail=true;
        struct stat st{};
        if(!item.regular||ul::glassnx::FileStatus(child,st)!=0||!S_ISREG(st.st_mode)){
            files_info="File information unavailable";return;
        }
        const auto bytes=static_cast<unsigned long long>(st.st_size);
        char size[96]={};
        if(bytes>=1073741824ULL)snprintf(size,sizeof(size),"%.2f GiB",double(bytes)/1073741824.0);
        else if(bytes>=1048576ULL)snprintf(size,sizeof(size),"%.2f MiB",double(bytes)/1048576.0);
        else if(bytes>=1024ULL)snprintf(size,sizeof(size),"%.2f KiB",double(bytes)/1024.0);
        else snprintf(size,sizeof(size),"%llu bytes",bytes);
        files_info=size;
    }
    void GlassShell::FilesInput(u64 down,pu::ui::TouchPoint touch){
        if(down&HidNpadButton_B){FilesBack();return;}
        if(down&HidNpadButton_Y){LoadFiles(files_path);return;}
        if(down&HidNpadButton_X){CloseFiles();return;}
        if(touch.IsEmpty())touched=false;
        else if(!touched){
            touched=true;
            for(const auto &hit:hits)if(touch.HitsRegion(hit.x,hit.y,hit.w,hit.h)){auto cb=hit.action;cb();return;}
        }
        int delta=0;
        if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))delta=-1;
        else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))delta=1;
        else if(down&HidNpadButton_L)delta=-6;
        else if(down&HidNpadButton_R)delta=6;
        else if(down&HidNpadButton_A){FilesActivate();return;}
        if(delta){files_focus=std::clamp(files_focus+delta,0,std::max(0,static_cast<int>(files_snapshot.entries.size())-1));files_detail=false;files_info.clear();}
    }
    void GlassShell::RenderFiles(Renderer &r){
        hits.clear();
        r->RenderRectangleFill({11,19,42,145},0,0,1920,1080);
        Surface(r,65,65,1790,950,48,{23,34,61,232});
        Glyph(r,"folder",115,115,65);
        Label(r,"Files",200,105,64,850);
        Label(r,"SD card  /  Read only",205,184,30,950);
        Button(r,1285,100,250,80,"X  Close",false,[this](){CloseFiles();});
        Button(r,1550,100,255,80,"B  Back",false,[this](){FilesBack();});
        Surface(r,115,242,1690,80,25,{43,58,91,210});
        Label(r,files_path,145,263,37,1630);
        const auto &items=files_snapshot.entries;
        const int start=(files_focus/6)*6;
        for(int i=0;i<6&&start+i<static_cast<int>(items.size());++i){
            const int idx=start+i,y=342+i*92;
            const auto &item=items[idx];
            const bool selected=idx==files_focus;
            Surface(r,115,y,1120,80,23,selected?AccentColor({79,117,175,235}):pu::ui::Color{43,58,91,190},selected);
            Glyph(r,item.directory?"folder":"storage",140,y+18,44);
            Label(r,item.name,205,y+20,37,780);
            Label(r,item.directory?"Folder":item.regular?"File":"Other",1030,y+25,27,180);
            hits.push_back({115,y,1120,80,[this,idx](){if(files_focus==idx)FilesActivate();else{files_focus=idx;files_detail=false;files_info.clear();}}});
        }
        Surface(r,1260,342,545,540,30,{43,58,91,195});
        Label(r,"Details",1290,367,45,480);
        Label(r,std::to_string(items.size())+" listed entries",1290,435,30,480);
        if(files_snapshot.truncated)Label(r,"Listing limited to 512 entries",1290,482,27,480);
        if(!items.empty()&&files_focus>=0&&files_focus<static_cast<int>(items.size())){
            const auto &item=items[files_focus];
            Label(r,item.name,1290,545,37,480);
            Label(r,item.directory?"Folder":item.regular?"File":"Unsupported type",1290,610,30,480);
            Label(r,files_detail?files_info:item.directory?"A opens this folder":"A reads file size",1290,665,30,480);
        }else Label(r,files_error.empty()?"This folder is empty":files_error,1290,545,30,480);
        if(!files_error.empty()&&!items.empty())Label(r,files_error,1290,720,27,480);
        Button(r,1290,778,485,76,"Y  Refresh",false,[this](){LoadFiles(files_path);});
        Hint(r,115,932,230,"A","Open / info");
        Hint(r,365,932,200,"B","Back");
        Hint(r,585,932,245,"UD","Navigate");
        Hint(r,850,932,245,"LR","Pages");
        Hint(r,1115,932,245,"Y","Refresh");
        if(!items.empty())Label(r,std::to_string(start/6+1)+"/"+std::to_string((items.size()+5)/6),1640,935,30,150,true);
    }
    pu::ui::Color GlassShell::AccentColor(pu::ui::Color base) const {
        if(accent_index==0)return base;
        const auto value=AccentValues[std::clamp(accent_index,0,6)];
        const auto shade=std::max({int(base.r),int(base.g),int(base.b)});
        const auto mix=[&](int old,int next){
            return static_cast<u8>(std::clamp((old*45+(next*shade/255)*55+50)/100,0,255));
        };
        return {mix(base.r,value.r),mix(base.g,value.g),mix(base.b,value.b),base.a};
    }
    void GlassShell::OpenThemeStudio(){
        hub_mode=7;hub_focus=accent_index;hub_id=0;hits.clear();touched=true;
    }
    void GlassShell::ApplyAccent(int index){
        if(index<0||index>6||index==accent_index)return;
        accent_index=index;
        ClearMaterials();shape_cache.clear();shape_bytes=0;
        SavePreferences();
    }
    void GlassShell::ToggleClockFormat(){
        clock_12h=!clock_12h;next_status={};SavePreferences();
    }
    void GlassShell::RenderThemeStudio(Renderer &r){
        hits.clear();
        r->RenderRectangleFill({11,19,42,145},0,0,1920,1080);
        Surface(r,95,80,1730,920,48,{23,34,61,232});
        Glyph(r,"palette",155,135,64);
        Label(r,"Theme Studio",240,123,64,1150);
        Label(r,"Make Prism your own",155,208,30,1100);
        Button(r,1490,112,275,82,"B  Back",false,[this](){CloseHub();});
        for(int i=0;i<8;++i){
            const int x=155+(i%4)*410,y=280+(i/4)*270;
            const bool selected=hub_focus==i;
            Surface(r,x,y,385,240,32,selected?AccentColor({79,117,175,235}):pu::ui::Color{43,58,91,210},selected);
            if(i<7){
                FillShape(r,AccentValues[i],x+25,y+22,335,106,26);
                Label(r,AccentNames[i],x+25,y+145,37,335);
                Label(r,accent_index==i?"Active accent":"A to apply",x+25,y+194,27,335);
            }else{
                Glyph(r,"clock",x+25,y+25,82);
                Label(r,clock_12h?"12-hour":"24-hour",x+120,y+42,37,240);
                Label(r,"Clock format",x+25,y+145,37,335);
                Label(r,"A to switch",x+25,y+194,27,335);
            }
            hits.push_back({x,y,385,240,[this,i](){hub_focus=i;HubAction(i);}});
        }
        Label(r,"Accent changes apply immediately to the GlassNX shell.",155,838,30,1500);
        Hint(r,155,925,200,"A","Apply");Hint(r,375,925,220,"B","Back");
        Hint(r,615,925,250,"D","Navigate");Hint(r,890,925,350,"Y","Reset accent");
    }
    void GlassShell::OpenPowerSheet(){
        hub_mode=5;hub_focus=0;hub_id=0;power_pending=0;hits.clear();touched=true;
    }
    void GlassShell::HubAction(int action){
        if(hub_mode==12){
            if(action==1)ToggleLaunchFlag(1);else if(action==2)ToggleLaunchFlag(2);
            else if(action==3){hub_mode=3;hub_focus=0;hits.clear();touched=true;}
            else if(action==4)ToggleTrailerPreference();
            else if(action==0){const auto idx=HubEntry();if(idx>=0){const auto id=hub_id;const auto name=DisplayName(static_cast<u32>(idx));CloseHub();EditArtwork(id,name);}}
            return;
        }
        if(hub_mode==7){if(action<7)ApplyAccent(action);else ToggleClockFormat();return;}
        if(hub_mode==1&&action==4){OpenHubScreens();return;}
        if(hub_mode==1&&action==5){hub_mode=9;hub_focus=0;achievement_tab=0;hits.clear();touched=true;return;}
        if(hub_mode==5){
            if(action==0){CloseHub();return;}
            if(action==1){CloseHub();SleepSystem();return;}
            if(action==2||action==3){power_pending=action;hub_mode=6;hub_focus=0;hits.clear();touched=true;}
            return;
        }
        if(hub_mode==6){
            const int pending=power_pending;
            if(action==0){OpenPowerSheet();return;}
            CloseHub();
            if(action==1){if(pending==2)RebootSystem();else if(pending==3)ShutdownSystem();}
            return;
        }
        if(hub_mode==4){
            CloseHub();
            if(action==1){g_MenuApplication->ClearNotificationHistory();alert_offset=0;}
            return;
        }
        if(hub_mode==2){
            if(action==3){OpenGamingActivity();return;}
            if(action==0){CloseHub();ShowUserPage();}
            else if(action==1){CloseHub();SetPage(Page::Library);filter=1;search.clear();focus=offset=0;}
            else if(action==2){CloseHub();SetPage(Page::Library);filter=3;search.clear();focus=offset=0;}
            else CloseHub();
            return;
        }
        if(hub_mode==3){
            if(action>=0&&action<=2)SetHubCategory(action);
            else {hub_mode=12;hub_focus=3;hits.clear();touched=true;}
            return;
        }
        const int idx=HubEntry();
        if(idx<0){CloseHub();return;}
        auto &e=entries->GetEntries()[idx];
        const u64 id=hub_id;
        if(action==0){LaunchTitle(static_cast<u32>(idx));}
        else if(action==1){
            const auto it=std::find(favorites.begin(),favorites.end(),id);
            if(it!=favorites.end()){favorites.erase(it);g_MenuApplication->ShowNotification("Removed from favorites");}
            else if(favorites.size()<512){favorites.push_back(id);g_MenuApplication->ShowNotification("Added to favorites");}
            else{g_MenuApplication->ShowNotification("Favorite limit reached");return;}
            SavePreferences();
        }else if(action==2){
            if(Conservative()){g_MenuApplication->ShowNotification("Close the game and disable Safe Mode to edit artwork");return;}
            const auto name=EntryName(e);CloseHub();EditArtwork(id,name);
        }else if(action==3){hub_mode=12;hub_focus=0;hits.clear();touched=true;}
        else CloseHub();
    }
    void GlassShell::HubInput(u64 down,pu::ui::TouchPoint touch){
        if(down&HidNpadButton_B){
            if(hub_mode==3){hub_mode=12;hub_focus=3;hits.clear();touched=true;}
            else if(hub_mode==12)ReturnGamePage(3);
            else if(hub_mode==6)OpenPowerSheet();
            else if(hub_mode==8||hub_mode==9)ReturnGamePage(hub_mode==8?4:5);
            else if(hub_mode==11)CloseCapture();
            else if(hub_mode==10)OpenProfileOverview();
            else if(hub_mode==16&&store_detail)CloseStoreProduct();
            else if(hub_mode==15)LeaveStorageSoftware();
            else CloseHub();
            return;
        }
        if(touch.IsEmpty())touched=false;
        else if(!touched){
            touched=true;
            for(const auto &hit:hits)if(touch.HitsRegion(hit.x,hit.y,hit.w,hit.h)){
                auto cb=hit.action;cb();return;
            }
        }
        if(hub_mode==14){
            if(down&HidNpadButton_Y)RefreshClocks();
            else if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))hub_focus=std::max(0,hub_focus-1);
            else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))hub_focus=std::min(2,hub_focus+1);
            else if(down&HidNpadButton_A)ApplyClockPreset(hub_focus);
            return;
        }
        if(hub_mode==13){MusicInput(down);return;}
        if(hub_mode==16){StoreInput(down);return;}
        if(hub_mode==15){StorageInput(down);return;}
        if(hub_mode==11){
            if(down&HidNpadButton_A)capture_controls=!capture_controls;
            else if(down&(HidNpadButton_L|HidNpadButton_Left|HidNpadButton_StickLLeft))NavigateCapture(-1);
            else if(down&(HidNpadButton_R|HidNpadButton_Right|HidNpadButton_StickLRight))NavigateCapture(1);
            return;
        }
        if(hub_mode==10){
            const size_t rows=trophy_view?4:6;
            const size_t total=trophy_view?trophy_goals.size():achievement_journal.events.size();
            if(down&HidNpadButton_Y){ToggleTrophies();return;}
            if(down&HidNpadButton_L&&activity_page)--activity_page;
            else if(down&HidNpadButton_R&&(activity_page+1)*rows<total)++activity_page;
            return;
        }
        if(hub_mode==8){
            if(down&HidNpadButton_A){OpenCapture(media_focus);return;}
            if(!hub_screens.empty()){
                int delta=0;
                if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))delta=-1;
                else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))delta=1;
                else if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))delta=-2;
                else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))delta=2;
                if(delta){media_focus=static_cast<size_t>(std::clamp(static_cast<int>(media_focus)+delta,0,static_cast<int>(hub_screens.size())-1));if(media_focus/4!=hub_screen_page){hub_screen_page=media_focus/4;LoadHubThumbnails();}return;}
            }
            if(down&HidNpadButton_X){CloseHub();ShowAlbum();return;}
            if(down&HidNpadButton_L&&hub_screen_page){--hub_screen_page;media_focus=hub_screen_page*4;LoadHubThumbnails();}
            else if(down&HidNpadButton_R&&(hub_screen_page+1)*4<hub_screens.size()){++hub_screen_page;media_focus=hub_screen_page*4;LoadHubThumbnails();}
            return;
        }
        if(hub_mode==9){
            if(down&HidNpadButton_Y)ReadHubStats();
            else if(hub_id==ul::glassnx::SmoTitleId){if(down&HidNpadButton_L)achievement_tab=(achievement_tab+2)%3;else if(down&HidNpadButton_R)achievement_tab=(achievement_tab+1)%3;}
            return;
        }
        if(hub_mode==1){
            if(down&HidNpadButton_X){ToggleTrailer();return;}
            if(down&HidNpadButton_Y){ReadHubStats();return;}
            using ul::glassnx::GameCenterDirection;
            using ul::glassnx::MoveGameCenterFocus;
            hub_focus=std::clamp(hub_focus,0,5);
            if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))hub_focus=MoveGameCenterFocus(hub_focus,GameCenterDirection::Left);
            else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))hub_focus=MoveGameCenterFocus(hub_focus,GameCenterDirection::Right);
            else if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))hub_focus=MoveGameCenterFocus(hub_focus,GameCenterDirection::Up);
            else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))hub_focus=MoveGameCenterFocus(hub_focus,GameCenterDirection::Down);
            else if(down&HidNpadButton_A)HubAction(hub_focus);
            return;
        }
        if(hub_mode==7){
            if(down&HidNpadButton_Y){hub_focus=0;ApplyAccent(0);return;}
            if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))hub_focus=std::max(0,hub_focus-4);
            else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))hub_focus=std::min(7,hub_focus+4);
            else if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))hub_focus=std::max(0,hub_focus-1);
            else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))hub_focus=std::min(7,hub_focus+1);
            else if(down&HidNpadButton_A)HubAction(hub_focus);
            return;
        }
        const int last=hub_mode==12?GameCustomizationRows-1:(hub_mode==4||hub_mode==6)?1:3;
        if(down&(HidNpadButton_Up|HidNpadButton_StickLUp|HidNpadButton_Left|HidNpadButton_StickLLeft))hub_focus=std::max(0,hub_focus-1);
        else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown|HidNpadButton_Right|HidNpadButton_StickLRight))hub_focus=std::min(last,hub_focus+1);
        else if(down&HidNpadButton_A)HubAction(hub_focus);
    }
    void GlassShell::RenderHub(Renderer &r){
        if(hub_mode==7){RenderThemeStudio(r);return;}
        hits.clear();
        if(hub_mode==1){RenderGamePage(r);return;}
        if(hub_mode==8){RenderHubScreens(r);return;}
        if(hub_mode==9){RenderHubMilestones(r);return;}
        if(hub_mode==10){RenderGamingActivity(r);return;}
        if(hub_mode==11){RenderFullCapture(r);return;}
        if(hub_mode==12){RenderGameSettings(r);return;}
        if(hub_mode==13){RenderMusic(r);return;}
        if(hub_mode==14){RenderClockPanel(r);return;}
        if(hub_mode==16){RenderStore(r);return;}
        if(hub_mode==15){RenderStorageSoftware(r);return;}
        if(hub_mode!=2){r->RenderRectangleFill({11,19,42,145},0,0,1920,1080);
        Surface(r,95,80,1730,920,48,{23,34,61,232});}
        const auto row=[&](int i,const std::string &label,const std::string &detail){
            const int x=1070,y=235+i*132,w=695,h=110;
            Surface(r,x,y,w,h,26,hub_focus==i?AccentColor({79,117,175,235}):pu::ui::Color{43,58,91,210},hub_focus==i);
            Label(r,label,x+28,y+12,37,w-60);
            Label(r,detail,x+28,y+61,27,w-60);
            hits.push_back({x,y,w,h,[this,i](){hub_focus=i;HubAction(i);}});
        };
        Button(r,1490,112,275,82,"B  Back",false,[this](){if(hub_mode==3){hub_mode=12;hub_focus=3;hits.clear();touched=true;}else if(hub_mode==6)OpenPowerSheet();else CloseHub();});
        if(hub_mode==5||hub_mode==6){
            const bool confirm=hub_mode==6,restart=power_pending==2;
            Label(r,confirm?(restart?"Restart console?":"Power off console?"):"Power center",155,123,64,1200);
            Glyph(r,"power",180,275,122);
            Label(r,confirm?"Save your game first":"Your console, your choice",155,445,45,855);
            Label(r,confirm?"Unsaved game progress may be lost.":"Sleep keeps your session available.",155,535,37,855);
            Label(r,g_GlobalSettings.IsSuspended()?"A game is currently suspended.":"No game is currently suspended.",155,605,30,855);
            Hint(r,155,925,180,"A","Select");Hint(r,350,925,180,"B","Back");Hint(r,545,925,240,"D","Navigate");
            if(confirm){row(0,"Cancel","Return to Power center");row(1,restart?"Restart now":"Power off now","Confirm system action");}
            else {row(0,"Back","Return without changing power state");row(1,"Sleep","Pause and resume your console");row(2,"Restart","Reboot the console");row(3,"Power off","Turn the console off");}
            return;
        }
        if(hub_mode==4){
            Label(r,"Clear Activity?",155,123,64,1200);
            Glyph(r,"bell",175,290,120);
            Label(r,"Remove saved alerts",155,445,45,855);
            Label(r,"This clears the notification history.",155,535,37,855);
            Label(r,"New system alerts will still appear.",155,605,30,855);
            Hint(r,155,925,180,"A","Select");Hint(r,350,925,220,"B","Cancel");
            row(0,"Keep alerts","Return without deleting anything");
            row(1,"Clear history","Remove all saved alerts");
            return;
        }
        if(hub_mode==2){
            // Personal data is scoped to the selected Nintendo account/NAND.
            r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
            Label(r,"Gaming profile",100,75,64,1300);
            Button(r,1510,90,300,78,"B  Back",false,[this](){CloseHub();});
            RoundedArt(r,GetSelectedUserIconTexture(),100,195,176,176,88);
            Label(r,"Your collection",310,212,52,1200);
            Label(r,"Selected Nintendo profile  /  Local activity",315,288,30,1300);
            const auto &showcase=profile_showcase;
            const auto unlocks=profile_unlocks,tracked=profile_tracked;
            const auto minutes=profile_minutes,launches=profile_launches;
            const std::string values[]={achievement_ready?std::to_string(tracked):"Unavailable",achievement_ready?std::to_string(minutes/60)+"h "+std::to_string(minutes%60)+"m":"Unavailable",achievement_ready?std::to_string(unlocks):"Unavailable",achievement_ready?std::to_string(launches):"Unavailable"};
            const char *labels[]={"TRACKED GAMES","OBSERVED PLAYTIME","ACHIEVEMENTS","OBSERVED LAUNCHES"};
            for(int k=0;k<4;++k){const int x=100+k*435;FillShape(r,{29,42,61,255},x,400,410,125,23);Label(r,labels[k],x+24,413,27,365);Label(r,values[k],x+24,455,45,365);}
            Label(r,"Achievement showcase",100,570,45,900);
            if(showcase.empty())Label(r,"Open a game page to import its local history.",100,650,30,900);
            for(size_t k=0;k<3&&k<showcase.size();++k){
                const int y=632+static_cast<int>(k)*95;
                const auto id=showcase[k].first;std::string name;int index=-1;
                auto &all=entries->GetEntries();for(size_t n=0;n<all.size();++n)if(all[n].Is<EntryType::Application>()&&all[n].app_info.app_id==id){index=static_cast<int>(n);name=DisplayName(static_cast<u32>(n));break;}
                if(name.empty()){char hex[24]{};snprintf(hex,sizeof(hex),"%016llx",static_cast<unsigned long long>(id));name=hex;}
                FillShape(r,{29,42,61,255},100,y,880,83,18);
                if(index>=0){auto art=entries->GlassIcon(static_cast<u32>(index),icon_budget);if(art)RoundedArt(r,art,115,y+10,63,63,12);}
                Label(r,name,195,y+9,30,620);
                Label(r,std::to_string(showcase[k].second)+" / 6 milestones",195,y+46,27,620);
                Glyph(r,"star",895,y+22,42);
            }
            const char *titles[]={"Nintendo profile","Favorites","Recently played","Gaming activity"};
            const char *details[]={"Account and profile settings","Your saved games","Browse recent titles","Personal history and unlocks"};
            for(int k=0;k<4;++k){
                const int y=568+k*94;
                FillShape(r,hub_focus==k?AccentColor({52,79,113,255}):pu::ui::Color{29,42,61,255},1010,y,810,83,20);
                if(hub_focus==k)OutlineShape(r,{225,239,255,235},1010,y,810,83,20);
                Label(r,titles[k],1035,y+6,37,755);Label(r,details[k],1035,y+47,27,755);
                hits.push_back({1010,y,810,83,[this,k](){hub_focus=k;HubAction(k);}});
            }
            Hint(r,100,990,200,"A","Select");Hint(r,320,990,200,"B","Back");Hint(r,540,990,250,"D","Navigate");
            Label(r,"Totals cover imported game pages only.",1020,990,27,800);
            return;
        }
        const int idx=HubEntry();
        if(idx<0){CloseHub();return;}
        auto &e=entries->GetEntries()[idx];
        Label(r,hub_mode==3?"Library category":"Game Hub",155,123,64,1200);
        const bool suspended=g_GlobalSettings.IsEntrySuspended(e);
        auto wide=Conservative()?pu::sdl2::TextureHandle::Ref{}:Banner(hub_id);
        auto icon=CustomIcon(hub_id);
        if(!icon)icon=entries->GlassIcon(static_cast<u32>(idx),icon_budget);
        if(!icon)icon=GetDefaultApplicationIconTexture();
        Surface(r,155,235,855,360,36,{39,52,86,180});
        if(wide)RoundedArt(r,wide,165,245,835,340,28);
        else if(icon)RoundedArt(r,icon,412,250,340,340,48);
        Label(r,DisplayName(static_cast<u32>(idx)),155,635,45,855);
        Label(r,suspended?"Suspended":std::find(recent.begin(),recent.end(),hub_id)!=recent.end()?"In recent launch history":"Installed title",155,704,37,855);
        char hex[24]={};snprintf(hex,sizeof(hex),"%016llx",static_cast<unsigned long long>(hub_id));
        Label(r,std::string("Title ID  ")+hex,155,770,27,855);
        const auto category=title_categories.find(hub_id);
        const int value=category==title_categories.end()?0:category->second;
        const std::string category_name=value==1?"Game":value==2?"App":"Automatic";
        Label(r,"Category  /  "+category_name,155,825,30,855);
        Hint(r,155,925,180,"A","Select");Hint(r,350,925,180,"B","Back");Hint(r,545,925,240,"D","Navigate");
        if(hub_mode==3){
            row(0,"Automatic",value==0?"Current category":"Use detected title type");
            row(1,"Game",value==1?"Current category":"Show in game library");
            row(2,"App",value==2?"Current category":"Show in app library");
            row(3,"Cancel","Keep current category");
        }else{
            row(0,suspended?"Resume":"Launch","Open this title");
            row(1,Favorite(hub_id)?"Remove favorite":"Add favorite","Personalize your collection");
            row(2,"Artwork Studio",Conservative()?"Unavailable in conservative mode":"Cover and hero customization");
            row(3,"Library category",category_name);
            row(4,"Back","Return to your previous screen");
        }
    }
    void GlassShell::ReadRecent() {
        const std::string path=std::string(PrefsPath())+".recent";
        auto fp=fopen(path.c_str(),"rb");if(!fp)return;
        unsigned long long id=0;while(recent.size()<64 && fscanf(fp,"%llx",&id)==1)if(id)recent.push_back(static_cast<u64>(id));
        fclose(fp);
    }
    void GlassShell::SaveRecent() {
        MarkListDirty();
        const std::string path=std::string(PrefsPath())+".recent",temp=path+".tmp";
        auto fp=fopen(temp.c_str(),"wb");if(!fp)return;
        bool ok=true;for(auto id:recent)if(fprintf(fp,"%016llx\n",static_cast<unsigned long long>(id))<0)ok=false;
        if(fclose(fp)!=0)ok=false;
        if(!ok || rename(temp.c_str(),path.c_str())!=0)remove(temp.c_str());
    }
    void GlassShell::RecordLaunch(u64 id) {
        if(!id)return;
        if(EnsureAchievementJournal()){
            const auto now=std::time(nullptr);
            if(now>0&&achievement_journal.Append(id,static_cast<u64>(now),0)){achievement_dirty=true;SaveAchievementJournal();}
        }
        recent.erase(std::remove(recent.begin(),recent.end(),id),recent.end());
        recent.insert(recent.begin(),id);if(recent.size()>64)recent.resize(64);SaveRecent();
    }
    void GlassShell::LoadPreferences() {
        auto fp=fopen(PrefsPath(),"rb");if(!fp)return;
        int version=0,t=0,g=65,b=65,m=1,sort=0;unsigned count=0;
        if(fscanf(fp,"GlassNX %d %d %d %d %d %d %u",&version,&t,&g,&b,&m,&sort,&count)==7 && version==1 && count<=512) {
            theme=std::clamp(t,0,3);glass=std::clamp(g,35,85);blur=std::clamp(b,0,100);motion=m!=0;sort_name=sort!=0;
            for(unsigned i=0;i<count;i++){unsigned long long id=0;if(fscanf(fp,"%llx",&id)!=1)break;if(id)favorites.push_back(static_cast<u64>(id));}
            // Optional trailing field keeps the v1 preference format backwards compatible.
            int shortcut=0;if(fscanf(fp," Dock %d",&shortcut)==1 && shortcut>=0&&shortcut<8)dock_shortcut=shortcut;
            int accent=0;if(fscanf(fp," Accent %d",&accent)==1&&accent>=0&&accent<=6)accent_index=accent;
            int clock=0;if(fscanf(fp," Clock %d",&clock)==1)clock_12h=clock==1;
            int sound=0;if(fscanf(fp," Sounds %d",&sound)==1)system_sounds=sound==1;
            unsigned n=0;if(fscanf(fp," LaunchPrefs %u",&n)==1&&n<=512)for(unsigned i=0;i<n;++i){unsigned long long id=0;unsigned flags=0;if(fscanf(fp,"%llx %u",&id,&flags)!=2)break;if(id&&flags>0&&flags<=3)launch_prefs[static_cast<u64>(id)]=flags;}
            int volume=65,repeat=0,shuffle=0;
            if(fscanf(fp," Music %d %d",&volume,&repeat)==2){
                music_volume=std::clamp(volume,0,100);music_repeat=repeat==1;music_repeat_one=repeat==2;
                if(fscanf(fp," Shuffle %d",&shuffle)==1)music_shuffle=shuffle==1;
            }
        }
        fclose(fp);
    }
    void GlassShell::SavePreferences() {
        MarkListDirty();
        const std::string temp=std::string(PrefsPath())+".tmp";
        auto fp=fopen(temp.c_str(),"wb");if(!fp){g_MenuApplication->ShowNotification("Could not save appearance settings");return;}
        bool ok=fprintf(fp,"GlassNX 1 %d %d %d %d %d %u\n",theme,glass,blur,int(motion),int(sort_name),static_cast<unsigned>(favorites.size()))>0;
        for(auto id:favorites)if(fprintf(fp,"%016llx\n",static_cast<unsigned long long>(id))<0)ok=false;
        if(fprintf(fp,"Dock %d\nAccent %d\nClock %d\nSounds %d\nLaunchPrefs %u\n",dock_shortcut,accent_index,int(clock_12h),int(system_sounds),static_cast<unsigned>(launch_prefs.size()))<0)ok=false;
        for(const auto &v:launch_prefs)if(fprintf(fp,"%016llx %u\n",static_cast<unsigned long long>(v.first),v.second)<0)ok=false;
        if(fprintf(fp,"Music %d %d\nShuffle %d\n",music_volume,music_repeat_one?2:music_repeat?1:0,int(music_shuffle))<0)ok=false;
        if(fclose(fp)!=0)ok=false;
        if(ok && rename(temp.c_str(),PrefsPath())==0)return;
        remove(temp.c_str());g_MenuApplication->ShowNotification("Could not save appearance settings");
    }
    pu::sdl2::TextureHandle::Ref GlassShell::LoadWallpaper(int index,bool preview) {
        static const char *names[]={"PastelDream","MidnightGlass","FrostedWhite","Aurora"};
        const auto path=std::string("sdmc:/glassnx/wallpapers/")+names[std::clamp(index,0,3)]+(preview?"-preview.jpg":".jpg");
        auto fp=fopen(path.c_str(),"rb");if(!fp)return {};
        const long bytes=fseek(fp,0,SEEK_END)==0?ftell(fp):-1;fclose(fp);
        if(bytes<=0||bytes>(preview?128*1024:2*1024*1024))return {};
        // The supplied pack has fixed dimensions. Reject unexpected decoded sizes.
        auto surface=IMG_Load(path.c_str());
        if(!surface)return {};
        const int w=preview?320:1280,h=preview?180:720;
        SDL_Texture *tex=nullptr;
        if(surface->w==w&&surface->h==h)tex=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),surface);
        SDL_FreeSurface(surface);
        return tex?pu::sdl2::TextureHandle::New(tex):pu::sdl2::TextureHandle::Ref{};
    }
    pu::sdl2::TextureHandle::Ref GlassShell::ActiveWallpaper() {
        return theme_wallpaper?theme_wallpaper:GetBackgroundTexture();
    }
    pu::ui::Color GlassShell::WallpaperTint() const {
        // Subtle scrim on bright wallpapers keeps white system labels legible.
        if(theme_wallpaper){
            constexpr pu::ui::Color scrims[]={{31,27,53,115},{0,0,0,0},{27,34,52,150},{10,24,38,80}};
            return scrims[theme];
        }
        return Tints[theme];
    }
    void GlassShell::FrameDiagnostics(){
        const auto now=std::chrono::steady_clock::now();
        if(!diagnostics){frame_tick={};last_diag_log={};return;}
        if(frame_tick.time_since_epoch().count()==0){frame_tick=frame_window=now;frame_count=frame_late=0;frame_bins.fill(0);frame_max=0;return;}
        const float ms=std::chrono::duration<float,std::milli>(now-frame_tick).count();
        frame_tick=now;
        ++frame_count;frame_max=std::max(frame_max,ms);
        if(ms>18.f)++frame_late;
        ++frame_bins[static_cast<unsigned>(std::clamp(ms,0.f,250.f))];
        const float seconds=std::chrono::duration<float>(now-frame_window).count();
        if(seconds>=2.f){display_fps=frame_count/seconds;display_max=frame_max;
            display_late=100.f*frame_late/frame_count;
            const unsigned rank=(frame_count*95+99)/100;unsigned cumulative=0;
            for(size_t i=0;i<frame_bins.size();++i){cumulative+=frame_bins[i];if(cumulative>=rank){display_p95=float(i+1);break;}}
            frame_count=frame_late=0;frame_bins.fill(0);frame_max=0;frame_window=now;
            if(last_diag_log.time_since_epoch().count()==0||now-last_diag_log>=std::chrono::seconds(10)){
                UL_LOG_INFO("GlassNX frame sample: page=%d fps=%.1f max_interval_ms=%.1f p95_ms_bin=%.1f late_pct=%.1f render_submit_ms=%.1f material_bytes=%lu conservative=%d quality=%d",int(page),double(display_fps),double(display_max),double(display_p95),double(display_late),double(render_cpu_ms),static_cast<unsigned long>(material_bytes+surface_bytes+shape_bytes),int(Conservative()),int(quality_render));
                last_diag_log=now;
            }
        }
    }
    void GlassShell::SetTheme(int index) {
        liquid_glass.Release();theme_wallpaper.reset();theme=std::clamp(index,0,3);LoadBackdrop();ClearMaterials();texts.clear();SavePreferences();
        transition=std::chrono::steady_clock::now();
        if(!theme_wallpaper)g_MenuApplication->ShowNotification("Theme wallpaper missing. Install the GlassNX wallpaper pack at /glassnx/wallpapers.");
    }
    bool GlassShell::Favorite(u64 id) const {return std::find(favorites.begin(),favorites.end(),id)!=favorites.end();}
    void GlassShell::ToggleFavorite() {
        auto list=List();if(focus<0||focus>=static_cast<int>(list.size()))return;
        const auto &e=entries->GetEntries()[list[focus]];if(!e.Is<EntryType::Application>())return;
        auto it=std::find(favorites.begin(),favorites.end(),e.app_info.app_id);
        if(it!=favorites.end()){favorites.erase(it);g_MenuApplication->ShowNotification("Removed from favorites");}
        else if(favorites.size()<512){favorites.push_back(e.app_info.app_id);g_MenuApplication->ShowNotification("Added to favorites");}
        SavePreferences();
    }
    void GlassShell::CycleDockShortcut(){
        dock_shortcut=(dock_shortcut+1)%8;SavePreferences();
    }
    void GlassShell::ApplySearch(const std::string &query){
        // HOME search spans all entries in the current folder; never recurse the SD card.
        if(page==Page::Home){
            if(query.empty())return;
            SetPage(Page::Library);filter=4;
        } else if(page==Page::Library&&filter==4&&query.empty())filter=0;
        search=query;focus=offset=0;
    }
    void GlassShell::Search() {
        if(safe_mode){NativeSearch(search);return;}
        keyboard_draft=search;keyboard_shift=false;keyboard_symbols=false;key_focus=10;
        keyboard_open=true;hits.clear();touched=true;
    }
    void GlassShell::NativeSearch(const std::string &initial) {
        SwkbdConfig cfg;if(R_FAILED(swkbdCreate(&cfg,0)))return;
        swkbdConfigMakePresetDefault(&cfg);
        swkbdConfigSetType(&cfg,SwkbdType_All);
        swkbdConfigSetGuideText(&cfg,"Search your library");
        swkbdConfigSetInitialText(&cfg,initial.c_str());
        char result[128]={};auto rc=ShowSwkbd(&cfg,result,sizeof(result));swkbdClose(&cfg);
        if(R_SUCCEEDED(rc))ApplySearch(result);
    }
    namespace {
        constexpr const char *KeyboardRows[]={"1234567890","qwertyuiop","asdfghjkl'","zxcvbnm,.-"};
        constexpr const char *KeyboardSymbolRows[]={"1234567890","!@#$%^&*()","[]{}<>+=_-",":;\"'/?\\|,."};
        constexpr const char *KeyboardActions[]={"Shift","Space","Delete","Clear","Search"};
        void EraseCharacter(std::string &value){
            if(value.empty())return;
            size_t pos=value.size()-1;
            while(pos>0&&(static_cast<unsigned char>(value[pos])&0xc0)==0x80)--pos;
            value.erase(pos);
        }
    }
    void GlassShell::FinishKeyboard(bool apply){
        if(apply){const auto query=keyboard_draft;ApplySearch(query);}
        keyboard_open=false;keyboard_draft.clear();hits.clear();touched=true;
    }
    void GlassShell::KeyboardKey(int key){
        if(key<0||key>=45)return;
        key_focus=key;
        if(key<40){
            char ch=(keyboard_symbols?KeyboardSymbolRows:KeyboardRows)[key/10][key%10];
            if(keyboard_shift)ch=static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            if(keyboard_draft.size()<127)keyboard_draft+=ch;
        }else switch(key){
            case 40:keyboard_shift=!keyboard_shift;break;
            case 41:if(keyboard_draft.size()<127)keyboard_draft+=' ';break;
            case 42:EraseCharacter(keyboard_draft);break;
            case 43:keyboard_draft.clear();break;
            case 44:FinishKeyboard(true);break;
        }
    }
    void GlassShell::KeyboardInput(u64 down,pu::ui::TouchPoint touch){
        if(down&HidNpadButton_B){FinishKeyboard(false);return;}
        if(down&HidNpadButton_Plus){FinishKeyboard(true);return;}
        if(down&HidNpadButton_X){const auto initial=keyboard_draft;FinishKeyboard(false);NativeSearch(initial);return;}
        if(down&HidNpadButton_Y){EraseCharacter(keyboard_draft);return;}
        if(down&HidNpadButton_L){keyboard_shift=!keyboard_shift;return;}
        if(down&HidNpadButton_R){keyboard_symbols=!keyboard_symbols;return;}
        if(touch.IsEmpty())touched=false;
        else if(!touched){
            touched=true;
            for(const auto &hit:hits)if(touch.HitsRegion(hit.x,hit.y,hit.w,hit.h)){
                auto cb=hit.action;cb();return;
            }
        }
        int row=key_focus/10,col=key_focus%10;
        if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))col=std::max(0,col-1);
        else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))col=std::min(row==4?4:9,col+1);
        else if(down&(HidNpadButton_Up|HidNpadButton_StickLUp)){
            if(row>0){if(row==4)col*=2;--row;}
        }else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown)){
            if(row<4){++row;if(row==4)col/=2;}
        }else if(down&HidNpadButton_A){KeyboardKey(key_focus);return;}
        key_focus=row*10+col;
    }
    void GlassShell::RenderKeyboard(Renderer &r){
        hits.clear();
        r->RenderRectangleFill({9,16,38,155},0,0,1920,1080);
        // Legible under all four wallpapers, independent of experimental GPU targets.
        Surface(r,135,175,1650,805,48,{19,30,56,235});
        Glyph(r,"search",178,209,42);Label(r,page==Page::Home||filter==4?"Search games & apps":"Search your library",238,201,45,950);
        Button(r,1180,192,235,74,keyboard_symbols?"ABC":"Symbols",false,[this](){keyboard_symbols=!keyboard_symbols;});
        Hint(r,1490,209,245,"B","Cancel");
        hits.push_back({1450,188,300,84,[this](){FinishKeyboard(false);}});
        Surface(r,175,278,1570,105,32,{13,23,48,200});
        Label(r,keyboard_draft.empty()?"Type a game or app name":keyboard_draft+" |",205,309,37,1370);
        Label(r,std::to_string(keyboard_draft.size())+"/127",1605,320,27,115,true);
        for(int i=0;i<45;i++){
            const bool action=i>=40;
            const int x=action?175+(i-40)*316:175+(i%10)*158;
            const int y=410+(i/10)*91,w=action?300:142;
            const bool selected=i==key_focus;
            const bool active=i==40&&keyboard_shift;
            const auto color=selected?pu::ui::Color{66,115,174,255}:active?pu::ui::Color{79,113,176,245}:i==44?pu::ui::Color{36,105,157,245}:pu::ui::Color{62,79,119,225};
            FillShape(r,color,x,y,w,78,20);
            OutlineShape(r,{230,239,255,static_cast<u8>(selected?230:90)},x,y,w,78,20);
            if(selected){
                OutlineShape(r,{246,250,255,170},x+3,y+3,w-6,72,17);
                FillShape(r,{226,241,255,245},x+w/2-16,y+68,32,4,1);
            }
            std::string key;
            if(action)key=KeyboardActions[i-40];
            else {char ch=(keyboard_symbols?KeyboardSymbolRows:KeyboardRows)[i/10][i%10];if(keyboard_shift)ch=static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));key=std::string(1,ch);}
            Label(r,key,x+w/2,y+19,37,w-14,true);
            hits.push_back({x,y,w,78,[this,i](){KeyboardKey(i);}});
        }
        Hint(r,230,900,150,"A","Type");Hint(r,390,900,180,"Y","Delete");
        Hint(r,580,900,150,"L","Shift");Hint(r,740,900,205,"R","Symbols");
        Hint(r,960,900,180,"+","Search");Hint(r,1150,900,430,"X","System keyboard");
    }
    void GlassShell::OpenCloseSheet(){
        if(!g_GlobalSettings.IsSuspended())return;
        close_sheet=true;close_focus=0;hits.clear();touched=true;
    }
    void GlassShell::FinishCloseSheet(bool confirm){
        close_sheet=false;hits.clear();touched=true;
        if(confirm&&g_GlobalSettings.IsSuspended())close_suspended();
    }
    void GlassShell::CloseSheetInput(u64 down,pu::ui::TouchPoint touch){
        if(!g_GlobalSettings.IsSuspended()||(down&HidNpadButton_B)){FinishCloseSheet(false);return;}
        if(down&(HidNpadButton_Left|HidNpadButton_Right|HidNpadButton_StickLLeft|HidNpadButton_StickLRight))close_focus=1-close_focus;
        else if(down&HidNpadButton_A){FinishCloseSheet(close_focus==1);return;}
        if(touch.IsEmpty())touched=false;
        else if(!touched){
            touched=true;
            for(const auto &hit:hits)if(touch.HitsRegion(hit.x,hit.y,hit.w,hit.h)){
                auto cb=hit.action;cb();return;
            }
        }
    }
    void GlassShell::RenderCloseSheet(Renderer &r){
        hits.clear();
        r->RenderRectangleFill({7,12,30,128},0,0,1920,1080);
        // A suspended game uses conservative rendering: no GPU targets or capture.
        Surface(r,460,250,1000,565,60,{35,47,81,207});
        FillCircle(r,{202,106,135,220},960,355,58);
        Glyph(r,"power",930,325,60);
        Label(r,"Close game?",960,440,64,850,true);
        Label(r,"Any unsaved progress will be lost.",960,535,37,900,true);
        Button(r,520,650,420,95,"Keep playing",close_focus==0,[this](){FinishCloseSheet(false);});
        Surface(r,980,650,420,95,40,{166,66,100,static_cast<u8>(close_focus==1?240:180)},close_focus==1);
        Label(r,"Close game",1190,677,37,390,true);
        hits.push_back({980,650,420,95,[this](){FinishCloseSheet(true);}});
        Hint(r,650,762,210,"B","Cancel");Hint(r,880,762,430,"A","Confirm selection");
    }
    void GlassShell::ActivateDock(int index){
        dock_focus=-1;
        switch(index){
            case 0:SetPage(Page::Notifications);break;
            case 1:SetPage(Page::Control);break;
            case 2:
                switch(dock_shortcut){
                    case 1:Search();break;
                    case 2:SetPage(Page::Apps);break;
                    case 3:SetPage(Page::Library);break;
                    case 4:g_MenuApplication->LoadMenu(MenuType::Lockscreen);break;
                    case 5:OpenFiles();break;
                    case 6:OpenMusic();break;
                    case 7:OpenStore();break;
                    default:ShowAlbum();break;
                }break;
            case 3:SetPage(Page::Settings);break;
            case 4:OpenPowerSheet();break;
        }
    }
    void GlassShell::RenderDock(Renderer &r){
        // Shared lens with icon-first shortcuts, a restrained raised selection,
        // and a detached silhouette. No additional full-screen render target.
        if(quality_render&&!Conservative())FillShape(r,{10,16,39,75},368,925,1184,134,58);
        Card(r,370,920,1180,132);
        // A second subtle edge, not another opaque card over the material.
        if(quality_render&&!Conservative())OutlineShape(r,{238,248,255,95},374,924,1172,124,50);
        FillShape(r,{241,246,255,60},420,925,1080,3,1);
        const char *icons[]={"bell","sun",DockShortcutIcons[dock_shortcut],"settings","power"};
        const char *names[]={"Alerts","Control",DockShortcutNames[dock_shortcut],"Settings","Power"};
        for(int i=0;i<5;i++){
            const int x=390+i*230;
            if(dock_focus==i)Surface(r,x+12,934,196,108,42,AccentColor({146,170,230,130}),true);
            const bool selected=dock_focus==i;
            const float lift=quality_render&&motion&&!Conservative()?dock_lift[i]:(selected?1.f:0.f);
            const int side=68+int(22*lift),ix=x+110-side/2,iy=932-int(15*lift);
            if(auto tile=SystemSymbol(icons[i],true))RoundedArt(r,tile,ix,iy,side,side,side/2-1);
            else {
                Surface(r,ix,iy,side,side,side/2-1,{100,135,198,172},selected);
                const int glyph=side/2;
                Glyph(r,icons[i],ix+(side-glyph)/2,iy+(side-glyph)/2,glyph);
            }
            OutlineCircle(r,{229,242,255,static_cast<u8>(selected?220:95)},ix+side/2,iy+side/2,side/2-1);
            Label(r,names[i],x+110,1009,27,208,true);
            if(selected)FillShape(r,{230,241,255,210},x+95,1041,30,4,1);
            hits.push_back({x,928,220,116,[this,i](){ActivateDock(i);}});
        }
        const auto alerts=g_MenuApplication->GetNotificationHistory().size();
        if(alerts){
            const float lift=quality_render&&motion&&!Conservative()?dock_lift[0]:(dock_focus==0?1.f:0.f);
            const int bx=500+(68+int(22*lift))/2-2,by=937-int(15*lift);
            FillCircle(r,{147,101,162,255},bx,by,18);
            Label(r,alerts>9?"9+":std::to_string(alerts),bx,by-15,27,0,true);
        }
    }
    void GlassShell::LoadBackdrop() {
        backdrop.clear();blurred_backdrop.clear();backdrop_blur=-1;
        theme_wallpaper=LoadWallpaper(theme,false);
        if(!theme_wallpaper)UL_LOG_WARN("GlassNX: theme %d wallpaper missing or invalid; using built-in fallback",theme);
        else UL_LOG_INFO("GlassNX: theme %d loaded from SD wallpaper pack",theme);
        static const char *names[]={"PastelDream","MidnightGlass","FrostedWhite","Aurora"};
        const auto path=theme_wallpaper?std::string("sdmc:/glassnx/wallpapers/")+names[theme]+".jpg":TryFindImage("ui/Background");
        if(path.empty())return;
        auto src=IMG_Load(path.c_str());if(!src)return;
        auto small=SDL_CreateRGBSurfaceWithFormat(0,240,135,32,SDL_PIXELFORMAT_RGBA32);
        if(small && SDL_BlitScaled(src,nullptr,small,nullptr)==0 && SDL_LockSurface(small)==0) {
            backdrop.resize(240*135*4);
            for(int y=0;y<135;y++)std::copy_n(static_cast<const u8*>(small->pixels)+y*small->pitch,240*4,backdrop.data()+y*240*4);
            SDL_UnlockSurface(small);
        }
        if(small)SDL_FreeSurface(small);
        SDL_FreeSurface(src);
    }
    pu::sdl2::TextureHandle::Ref GlassShell::Banner(u64 id) {
        if(banner_checked && banner_id==id)return banner;
        banner_checked=true;banner_id=id;banner.reset();hero_frost.reset();
        char name[120]={};
        snprintf(name,sizeof(name),"sdmc:/glassnx/art/%016llx.jpg",static_cast<unsigned long long>(id));
        char custom[120]={};snprintf(custom,sizeof(custom),"sdmc:/glassnx/art/%016llx.hero",static_cast<unsigned long long>(id));
        auto fp=fopen(custom,"rb");
        if(fp)snprintf(name,sizeof(name),"%s",custom);else fp=fopen(name,"rb");
        if(!fp)return {};
        const bool seek_ok=fseek(fp,0,SEEK_END)==0;
        const long length=seek_ok?ftell(fp):-1;fclose(fp);
        if(length<=0||length>3*1024*1024)return {};
        auto image=IMG_Load(name);if(!image)return {};
        if(image->w>0&&image->h>0&&image->w<=1920&&image->h<=1080){
            auto scaled=SDL_CreateRGBSurfaceWithFormat(0,1130,405,32,SDL_PIXELFORMAT_RGBA32);
            if(scaled){
                // Center-crop to the cached 226:81 texture, preserving aspect ratio.
                SDL_Rect crop{0,0,image->w,image->h};
                if(image->w*81>image->h*226){crop.w=image->h*226/81;crop.x=(image->w-crop.w)/2;}
                else {crop.h=image->w*81/226;crop.y=(image->h-crop.h)/2;}
                if(crop.w>0&&crop.h>0&&SDL_BlitScaled(image,&crop,scaled,nullptr)==0){
                    auto tex=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),scaled);
                    if(tex)banner=pu::sdl2::TextureHandle::New(tex);
                    // Precompute only the area under the information sheet from
                    // the actual hero, not the unrelated HOME wallpaper.
                    if(banner){
                        auto low=SDL_CreateRGBSurfaceWithFormat(0,66,25,32,SDL_PIXELFORMAT_RGBA32);
                        auto soft=SDL_CreateRGBSurfaceWithFormat(0,66,25,32,SDL_PIXELFORMAT_RGBA32);
                        SDL_Rect area{13,140,660,248};
                        if(low&&soft&&SDL_BlitScaled(scaled,&area,low,nullptr)==0){
                            const auto src=static_cast<const u8*>(low->pixels);
                            auto dst=static_cast<u8*>(soft->pixels);
                            for(int yy=0;yy<25;yy++)for(int xx=0;xx<66;xx++){
                                for(int k=0;k<3;k++){
                                    unsigned sum=0;
                                    for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++)
                                        sum+=src[std::clamp(yy+dy,0,24)*low->pitch+std::clamp(xx+dx,0,65)*4+k];
                                    dst[yy*soft->pitch+xx*4+k]=static_cast<u8>(sum/25);
                                }
                                dst[yy*soft->pitch+xx*4+3]=255;
                            }
                            auto frost=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),soft);
                            if(frost){SDL_SetTextureScaleMode(frost,SDL_ScaleModeLinear);hero_frost=pu::sdl2::TextureHandle::New(frost);}
                        }
                        if(low)SDL_FreeSurface(low);
                        if(soft)SDL_FreeSurface(soft);
                    }
                }
                SDL_FreeSurface(scaled);
            }
        }
        SDL_FreeSurface(image);
        return banner;
    }
    void GlassShell::Cover(Renderer &r,const pu::sdl2::TextureHandle::Ref &t,int x,int y,int w,int h) {
        if(!t||!t->Get())return;
        int tw=0,th=0;if(SDL_QueryTexture(t->Get(),nullptr,nullptr,&tw,&th)!=0||tw<=0||th<=0)return;
        SDL_Rect source{0,0,tw,th};
        if(static_cast<long long>(tw)*h>static_cast<long long>(th)*w){source.w=th*w/h;source.x=(tw-source.w)/2;}
        else {source.h=tw*h/w;source.y=(th-source.h)/2;}
        // Use SDL's crop directly to preserve artwork aspect ratio.
        SDL_Rect dest{x,y,w,h};
        SDL_RenderCopy(pu::ui::render::GetMainRenderer(),t->Get(),&source,&dest);
        (void)r;
    }

    void GlassShell::Section(int i) {setting_section=std::clamp(i,0,7);focus=0;hits.clear();transition=std::chrono::steady_clock::now();if(setting_section==5){next_metrics={};ReadMetrics();ReadInternalStorage();}}

    void GlassShell::ReadInternalStorage(){
        s64 total=0,free=0;
        if(R_SUCCEEDED(nsGetStorageSize(NcmStorageId_BuiltInUser,&total,&free))&&total>0&&free>=0&&free<=total){
            internal_total=total;internal_free=free;
        }else internal_total=internal_free=-1;
    }
    std::string GlassShell::StorageSummary(s64 total,s64 free) const{
        if(total<=0||free<0||free>total)return "Capacity unavailable";
        char text[96]={};
        snprintf(text,sizeof(text),"%.1f GiB free of %.1f GiB",double(free)/1073741824.0,double(total)/1073741824.0);
        return text;
    }
    namespace {
        // Read documented metadata, not the opaque occupied-size ABI.
        bool SoftwareLocation(u64 id,unsigned &location){
            location=0;s32 count=0;
            if(R_FAILED(nsCountApplicationContentMeta(id,&count))||count<0||count>4096)return false;
            for(s32 offset=0;offset<count;){
                NsApplicationContentMetaStatus metadata[32]{};
                s32 received=0;
                const s32 request=std::min<s32>(32,count-offset);
                if(R_FAILED(nsListApplicationContentMetaStatus(id,offset,metadata,request,&received))||received<=0||received>request)return false;
                for(s32 k=0;k<received;++k){
                    const auto storage=metadata[k].storageID;
                    if(storage==NcmStorageId_BuiltInUser)location|=1;
                    else if(storage==NcmStorageId_SdCard)location|=2;
                    else if(storage==NcmStorageId_GameCard)location|=4;
                    else location|=8;
                }
                offset+=received;
            }
            return true;
        }
        bool ReadSoftwareSizes(ul::glassnx::StorageSoftware &title){
            title.internal_bytes=title.sd_bytes=-1;
            title.internal_parts={};title.sd_parts={};
            NsApplicationOccupiedSize occupied{};
            if(R_FAILED(nsCalculateApplicationOccupiedSize(title.id,&occupied)))return false;
            const auto *raw=reinterpret_cast<const std::uint8_t*>(&occupied);
            if(title.location&1u){
                title.internal_parts=ul::glassnx::DecodeStorageBreakdown(raw,sizeof(occupied),NcmStorageId_BuiltInUser);
                title.internal_bytes=title.internal_parts.Total();
            }
            if(title.location&2u){
                title.sd_parts=ul::glassnx::DecodeStorageBreakdown(raw,sizeof(occupied),NcmStorageId_SdCard);
                title.sd_bytes=title.sd_parts.Total();
            }
            return (!(title.location&1u)||title.internal_bytes>=0)&&(!(title.location&2u)||title.sd_bytes>=0);
        }
        std::string SoftwareName(u64 id,bool &named){
            named=false;
            auto data=std::make_unique<NsApplicationControlData>();
            u64 actual=0;NacpLanguageEntry *lang=nullptr;
            if(R_SUCCEEDED(nsGetApplicationControlData(NsApplicationControlSource_Storage,id,data.get(),sizeof(*data),&actual))&&actual>=sizeof(NacpStruct)&&
                R_SUCCEEDED(nsGetApplicationDesiredLanguage(&data->nacp,&lang))&&lang&&lang->name[0]){
                named=true;
                return std::string(lang->name,strnlen(lang->name,sizeof(lang->name)));
            }
            char text[32]={};snprintf(text,sizeof(text),"%016llX",static_cast<unsigned long long>(id));
            return text;
        }
    }
    void GlassShell::OpenStore(){
        if(Conservative()){g_MenuApplication->ShowNotification("Close the game and disable Safe Mode to use Store");return;}
        CloseHub();hub_mode=16;store_tab=0;store_focus=0;store_query.clear();
        store_queue_filter=ul::glassnx::StoreQueueFilter::All;
        if(!store_queue_loaded){
            store_queue_ok=store::LoadQueue(store_queue);store_queue_loaded=true;
        }
        store_slot=store::ActiveSource();
        ReloadStoreSource();
        if(!store_queue_ok)store_status="Download history unreadable; existing queue file preserved";
        FilterStore();hits.clear();touched=true;
        next_metrics={};ReadMetrics();
    }
    bool GlassShell::PersistStoreQueue(){
        if(!store_queue_ok)return false;
        if(store::SaveQueue(store_queue))return true;
        store_status="Could not save download queue";store_auto=false;return false;
    }
    void GlassShell::RemoveStoreItem(){
        YieldStoreCache();
        if(store_job||!store_queue_ok||store_focus<0||store_focus>=static_cast<int>(store_queue.size()))return;
        if(g_MenuApplication->DisplayDialog("Remove from queue?",store_queue[store_focus].item.name+"\nDownloaded files will not be deleted.",{"Cancel","Remove"},true)!=1)return;
        auto old=store_queue;store_queue.erase(store_queue.begin()+store_focus);
        if(!PersistStoreQueue())store_queue=std::move(old);
        FilterStore();
    }
    void GlassShell::ChooseStoreQueueFilter(){
        const auto choice=g_MenuApplication->DisplayDialog("Download filter","Show tasks by their actual queue state.",
            {"All","Active","Queued / paused","Finished","Errors","Cancel"},true);
        if(choice<0||choice>=5)return;
        store_queue_filter=static_cast<ul::glassnx::StoreQueueFilter>(choice);
        store_focus=ul::glassnx::StoreQueueFocus(ul::glassnx::StoreQueueIndices(store_queue,store_queue_filter),store_focus);
        hits.clear();touched=true;
    }
    void GlassShell::OpenStoreInstalled(){
        YieldStoreCache();
        if(store_job||Conservative()){
            store_status="Pause active transfers before opening installed software";return;
        }
        OpenStorageSoftware(true);
        if(hub_mode==15)storage_from_store=true;
    }
    void GlassShell::LeaveStorageSoftware(){
        const bool from_store=storage_from_store;
        CloseHub();
        if(from_store)OpenStore();
    }
    void GlassShell::StoreQueueOptions(){
        YieldStoreCache();
        if(store_job||!store_queue_ok||Conservative()||store_focus<0||store_focus>=static_cast<int>(store_queue.size()))return;
        const auto index=static_cast<size_t>(store_focus);
        const auto choice=g_MenuApplication->DisplayDialog("Download options",store_queue[index].item.name+"\nChange queue order or retry saved transfers.",{"Move to front","Retry interrupted","Reverify selected","Cancel"},true);
        if(choice<0||choice>2)return;
        auto old=store_queue;
        if(choice==0){
            const int first=ul::glassnx::NextStoreItem(store_queue);
            if(!ul::glassnx::StorePrioritize(store_queue,index)){store_status="Select a queued item after the first pending download";return;}
            if(!PersistStoreQueue()){store_queue=std::move(old);return;}
            store_focus=first;store_status="Moved to front of pending queue";
        }else if(choice==1){
            if(!ul::glassnx::StoreRetryAll(store_queue)){store_status="No paused or interrupted transfers to retry";return;}
            if(!PersistStoreQueue()){store_queue=std::move(old);return;}
            store_status="Interrupted transfers queued; press Y to start";
        }else if(choice==2){
            const auto &status=store_queue[index].status;
            if(status!="Verified"&&status!="Saved (unchecked)"){store_status="Select a previously saved download";return;}
            store_queue[index].status="Saved (unchecked)";
            if(!PersistStoreQueue()){store_queue=std::move(old);return;}
            StartStoreDownload(static_cast<int>(index));
        }
    }
    void GlassShell::ToggleStoreQueue(){
        YieldStoreCache();
        if(store_auto){store_auto=false;store_status="Queue stopped after current item";return;}
        if(store_job||!store_queue_ok)return;
        const int next=ul::glassnx::NextStoreItem(store_queue);
        if(next<0){store_status="No queued downloads";return;}
        store_auto=true;StartStoreDownload(next);
    }
    void GlassShell::StopStoreWork(){
        store_auto=false;
        if(!store_job)return;
        store_job->Stop();PollStore();
    }
    void GlassShell::PollStore(){
        if(!store_job||!store_job->done.load(std::memory_order_acquire))return;
        store_job->Join();if(!store_job->IsCacheOnly())store_status=store_job->message;
        const bool advance=store_auto&&store_job->IsDownload()&&store_job->success;
        if(store_job->IsUpdateScan()){
            if(store_job->success&&!store_job->cancel.load()){
                store_updates=std::move(store_job->updates);store_updates_ready=true;
                store_updates_only=true;store_focus=0;FilterStore();
            }
        }else if(store_job->IsQueueArtwork()){
            if(store_job->success&&!store_job->cancel.load()){
                const auto &data=store_job->artwork_data;
                auto rw=SDL_RWFromConstMem(data.data(),static_cast<int>(data.size()));
                auto img=rw?IMG_Load_RW(rw,1):nullptr;
                if(img){
                    SDL_Texture *tex=nullptr;
                    if(img->w==img->h&&img->w>0&&img->w<=1024){
                        auto small=SDL_CreateRGBSurfaceWithFormat(0,256,256,32,SDL_PIXELFORMAT_RGBA32);
                        if(small){
                            if(SDL_BlitScaled(img,nullptr,small,nullptr)==0)
                                tex=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),small);
                            SDL_FreeSurface(small);
                        }
                    }
                    SDL_FreeSurface(img);
                    if(tex){
                        if(store_download_art.size()>=12)store_download_art.erase(store_download_art.begin());
                        store_download_art[store_job->ArtworkKey()]=pu::sdl2::TextureHandle::New(tex);
                    }else if(!store_job->IsCacheOnly())store_status="Cannot render download artwork";
                }else if(!store_job->IsCacheOnly())store_status="Cannot decode download artwork";
            }
        }else if(store_job->IsArtwork()){
            if(store_detail&&!store_job->cancel.load())store_cover_error=store_job->message;
            if(store_detail&&store_job->success&&!store_job->cancel.load()){
                const auto &data=store_job->artwork_data;
                auto rw=SDL_RWFromConstMem(data.data(),static_cast<int>(data.size()));
                auto img=rw?IMG_Load_RW(rw,1):nullptr;
                if(img){
                    SDL_Texture *tex=nullptr;
                    if(img->w>0&&img->h>0&&img->w<=1280&&img->h<=720)
                        tex=SDL_CreateTextureFromSurface(pu::ui::render::GetMainRenderer(),img);
                    SDL_FreeSurface(img);
                    if(tex){store_cover=pu::sdl2::TextureHandle::New(tex);store_cover_error.clear();}
                    else store_cover_error="Artwork texture unavailable";
                }else store_cover_error="Artwork decode failed";
            }
        }else if(store_job->IsCatalog()){
            if(store_job->success){
                const auto result=store_status;
                ReloadStoreSource();
                if(!store_catalog.name.empty())store_status=result;
                FilterStore();
            }
        }else if(store_active>=0&&store_active<static_cast<int>(store_queue.size())){
            store_queue[store_active].status=store_job->success?"Verified":store_job->resumable?(store_job->cancel.load()?"Paused":"Interrupted"):store_job->cancel.load()?"Canceled":"Failed";
            PersistStoreQueue();
        }
        if(store_job->IsCacheOnly()){store_job.reset();return;}
        store_active=-1;store_job.reset();next_metrics={};ReadMetrics();
        if(advance&&store_auto&&!Conservative()){
            const int next=ul::glassnx::NextStoreItem(store_queue);
            if(next>=0){StartStoreDownload(next);return;}
        }
        store_auto=false;
    }
    void GlassShell::FilterStore(){
        store_visible.clear();
        const auto query=Fold(store_query);
        for(size_t i=0;i<store_catalog.items.size();++i){
            const auto &item=store_catalog.items[i];
            if(store_tab==1&&item.type!="homebrew")continue;
            if(store_tab==1&&store_updates_only){
                const auto it=store_updates.find(item.id);
                if(it==store_updates.end()||it->second!=ul::glassnx::StoreUpdateState::Available)continue;
            }
            if(store_tab==2&&item.type!="backup")continue;
            if(!query.empty()&&Fold(item.name).find(query)==std::string::npos)continue;
            store_visible.push_back(i);
        }
        if(store_tab==4){store_focus=ul::glassnx::StoreQueueFocus(ul::glassnx::StoreQueueIndices(store_queue,store_queue_filter),store_focus);return;}
        const int count=store_tab==3?0:static_cast<int>(store_visible.size());
        store_focus=std::clamp(store_focus,0,std::max(0,count-1));
    }
    void GlassShell::SetStoreTab(int tab){
        if(tab!=store_tab)YieldStoreCache();
        if(store_detail)CloseStoreProduct();
        store_tab=std::clamp(tab,0,5);store_focus=0;FilterStore();hits.clear();touched=true;
    }
    void GlassShell::ReloadStoreSource(){
        store_updates.clear();store_updates_ready=store_updates_only=false;
        store_catalog={};store_source=store::SavedSource(store_slot);
        store::LoadCatalog(store_catalog,store_status,store_slot);
        for(int i=0;i<ul::glassnx::StoreSourceCount;i++)store_source_labels[i]=store::SourceLabel(i);
        if(!store_catalog.name.empty())store_source_labels[store_slot]=store_catalog.name;
        store_query.clear();store_focus=0;
    }
    void GlassShell::SelectStoreSource(int slot){
        if(store_job||Conservative()||!ul::glassnx::StoreValidSlot(slot))return;
        if(slot==store_slot)return;
        if(!store::SaveActiveSource(slot)){store_status="Cannot save source selection";return;}
        store_slot=slot;ReloadStoreSource();FilterStore();hits.clear();touched=true;
    }
    void GlassShell::StoreSource(bool edit){
        if(store_job||Conservative())return;
        std::string url=store_source;
        if(edit){
            SwkbdConfig cfg;if(R_FAILED(swkbdCreate(&cfg,0)))return;
            swkbdConfigMakePresetDefault(&cfg);swkbdConfigSetType(&cfg,SwkbdType_All);
            swkbdConfigSetGuideText(&cfg,"Enter HTTPS catalog JSON URL");swkbdConfigSetInitialText(&cfg,url.c_str());
            char result[2049]={};const auto rc=ShowSwkbd(&cfg,result,sizeof(result));swkbdClose(&cfg);
            if(R_FAILED(rc))return;
            url=result;
        }
        if(!ul::glassnx::StoreHttpsUrl(url)){store_status="Enter a valid HTTPS catalog URL";return;}
        if(g_MenuApplication->DisplayDialog("Load catalog?","Connect to the selected source. Use only files you are authorized to download. The URL is saved locally.",{"Cancel","Connect"},true)!=1)return;
        store_job=std::make_unique<store::Job>();
        if(!store_job->StartCatalog(url,store_slot)){store_job.reset();store_status="Could not start catalog request";return;}
        store_status="Refreshing catalog";store_started=std::chrono::steady_clock::now();
    }
    void GlassShell::StoreCheckUpdates(){
        YieldStoreCache();
        if(store_job||Conservative()||store_tab!=1)return;
        if(store_updates_ready){
            const int choice=g_MenuApplication->DisplayDialog("Homebrew updates","Check local versions again or change the current catalog filter.",{"Scan again",store_updates_only?"Show all homebrew":"Show updates only","Cancel"},true);
            if(choice==1){store_updates_only=!store_updates_only;store_focus=0;FilterStore();return;}
            if(choice!=0)return;
        }
        store_job=std::make_unique<store::Job>();
        if(!store_job->StartUpdateScan(store_catalog)){store_job.reset();store_status="No homebrew entries to check";return;}
        store_status="Checking installed versions";
    }
    void GlassShell::StoreSearch(){
        SwkbdConfig cfg;if(R_FAILED(swkbdCreate(&cfg,0)))return;
        swkbdConfigMakePresetDefault(&cfg);swkbdConfigSetType(&cfg,SwkbdType_All);
        swkbdConfigSetGuideText(&cfg,"Search Store");swkbdConfigSetInitialText(&cfg,store_query.c_str());
        char result[128]={};const auto rc=ShowSwkbd(&cfg,result,sizeof(result));swkbdClose(&cfg);
        if(R_SUCCEEDED(rc)){store_query=result;store_focus=0;FilterStore();}
    }
    void GlassShell::OpenStoreProduct(){
        if(Conservative()||store_focus<0||store_focus>=static_cast<int>(store_visible.size()))return;
        store_product=store_catalog.items[store_visible[store_focus]];
        store_local_version.clear();
        if(store_product.type=="homebrew" && ul::glassnx::StoreSafeId(store_product.id)){
            const auto base="sdmc:/switch/"+store_product.id;
            std::string local;
            const bool flat=ul::menu::ReadHomebrewVersion(base+".nro",local);
            std::string nested;
            const bool folder=ul::menu::ReadHomebrewVersion(base+"/"+store_product.id+".nro",nested);
            if(flat && folder && local!=nested)store_local_version="Two local versions found";
            else if(flat || folder){
                if(!flat)local=nested;
                store_local_version=local.empty()?"Local NRO found":"Local version "+local;
                ul::glassnx::ReleaseVersion installed{},catalog{};
                if(ul::glassnx::ParseReleaseVersion(local,installed) &&
                   ul::glassnx::ParseReleaseVersion(store_product.version,catalog))
                    store_local_version+=catalog>installed?"  /  Update available":catalog==installed?"  /  Up to date":"  /  Local version is newer";
            }
        }
        store_detail=true;store_cover.reset();store_cover_error.clear();hits.clear();touched=true;
    }
    void GlassShell::CloseStoreProduct(){
        store_detail=false;store_cover.reset();store_product={};store_cover_error.clear();
        if(store_job&&store_job->IsArtwork())store_job->cancel=true;
        hits.clear();touched=true;
    }
    void GlassShell::LoadStoreCover(){
        if(!store_detail||store_job||Conservative()||store_product.artwork.empty())return;
        store_job=std::make_unique<store::Job>();
        if(!store_job->StartArtwork(store_product.artwork)){
            store_job.reset();store_cover_error="Cannot start artwork request";return;
        }
        store_cover_error="Loading artwork";
    }
    void GlassShell::RenderStoreProduct(Renderer &r){
        const auto &item=store_product;
        r->RenderRectangleFill({27,28,43,255},0,0,1920,1080);
        FillShape(r,{195,103,63,255},0,0,1920,150,0);
        Label(r,"GlassNX Store  /  Details",80,45,54,1350);
        Button(r,1510,35,310,80,"B  Back",false,[this](){CloseStoreProduct();});
        Surface(r,80,200,790,610,32,{67,72,105,225});
        if(store_cover)RoundedArt(r,store_cover,100,220,750,440,26);
        else{
            FillShape(r,{100,119,169,170},100,220,750,440,26);
            Glyph(r,item.type=="homebrew"?"apps":item.type=="backup"?"games":"folder",395,345,160);
            Label(r,store_cover_error.empty()?"Catalog artwork":store_cover_error,475,560,30,690,true);
        }
        if(!item.artwork.empty())Button(r,100,690,750,80,"X  Load cover artwork",false,[this](){LoadStoreCover();});
        else Label(r,"No cover supplied by this catalog",475,720,32,730,true);
        Label(r,item.name,930,215,62,900);
        Label(r,item.type=="homebrew"?"Homebrew":item.type=="backup"?"Personal collection":"Media",935,305,35,900);
        Label(r,"Version "+item.version+"  /  "+std::to_string((item.bytes+1048575)/1048576)+" MiB",935,365,32,900);
        Label(r,!store_local_version.empty()?store_local_version:ul::glassnx::StoreSplit(item.bytes)?"FAT32-safe multipart download":"Single-file download",935,420,30,900);
        Label(r,"About",935,490,40,900);
        const auto lines=ul::glassnx::StoreDescriptionLines(item.description.empty()?"No description supplied.":item.description,47,5);
        for(size_t i=0;i<lines.size();++i)Label(r,lines[i],935,550+static_cast<int>(i)*45,30,900);
        Button(r,935,820,870,100,"A  Add to downloads",true,[this](){QueueStoreItem();});
        Label(r,"Verified download only  /  no automatic installation",935,952,27,900);
        Label(r,StorageText(),100,855,34,740);
    }
    void GlassShell::QueueStoreItem(){
        if(!store_queue_ok||Conservative())return;
        if(!store_detail&&(store_focus<0||store_focus>=static_cast<int>(store_visible.size())))return;
        const auto item=store_detail?store_product:store_catalog.items[store_visible[store_focus]];
        if(g_MenuApplication->DisplayDialog(item.name,item.description+"\nVersion "+item.version+"  /  "+std::to_string((item.bytes+1048575)/1048576)+" MiB\nDownloads only; no automatic installation.",{"Cancel","Add to downloads"},true)!=1)return;
        if(store_queue.size()>=ul::glassnx::StoreMaxQueue){store_status="Download queue is full";return;}
        for(const auto &q:store_queue)if(q.item.id==item.id&&q.item.sha256==item.sha256){store_status="Already in downloads";SetStoreTab(4);return;}
        store_queue.push_back({item,"Queued"});
        if(!PersistStoreQueue()){store_queue.pop_back();return;}
        SetStoreTab(4);store_focus=static_cast<int>(store_queue.size())-1;
    }
    void GlassShell::StartStoreDownload(int selected){
        const int index=selected>=0?selected:store_focus;
        YieldStoreCache();
        if(store_job||!store_queue_ok||Conservative()||index<0||index>=static_cast<int>(store_queue.size())){store_auto=false;return;}
        auto &q=store_queue[index];if(q.status=="Verified"){store_auto=false;return;}
        const auto old=q.status;q.status="Downloading";
        if(!PersistStoreQueue()){q.status=old;store_auto=false;return;}
        store_job=std::make_unique<store::Job>();
        if(!store_job->StartDownload(q.item)){store_job.reset();q.status="Failed";PersistStoreQueue();store_status="Could not start download";store_auto=false;return;}
        store_active=index;store_started=std::chrono::steady_clock::now();store_rates.Reset();store_status="Downloading / verifying";
    }
    void GlassShell::OpenStoreBrowser(){
        YieldStoreCache();
        if(Conservative()||store_job)return;
        if(hub_mode!=16)OpenStore();
        if(hub_mode!=16)return;
        for(int i=0;i<ul::glassnx::BrowserSlots;++i)browser_bookmarks[i]=store::BrowserBookmark(i);
        browser_strict=store::BrowserStrict();browser_history=store::BrowserHistory();browser_focus=0;SetStoreTab(5);
    }
    void GlassShell::BrowserLaunch(const std::string &url){
        if(store_job||Conservative()||!ul::glassnx::BrowserUrl(url)){store_status="Enter an HTTPS address (499 bytes max)";return;}
        constexpr const char *browser="sdmc:/switch/GlassNX-Browser/GlassNX-Browser.nro";
        struct stat info{};
        if(stat(browser,&info)!=0||!S_ISREG(info.st_mode)||info.st_size<=0){
            g_MenuApplication->DisplayDialog("Independent browser not installed","Install GlassNX-Browser.nro in /switch/GlassNX-Browser/. Nintendo's web applet is not used here.",{"OK"},true);
            return;
        }
        if(url.find_first_of("\\\"'")!=std::string::npos){store_status="Unsupported address characters";return;}
        const auto args=std::string(browser)+" "+url;
        StopAudioForTransition();
        g_MenuApplication->FadeOutToNonLibraryApplet();
        const auto rc=ul::menu::smi::LaunchHomebrewLibraryApplet(browser,args);
        if(R_FAILED(rc)){g_MenuApplication->FadeIn();store_status="Independent browser could not open";return;}
        ul::glassnx::BrowserRemember(browser_history,url);
        if(!store::SaveBrowserHistory(browser_history))UL_LOG_WARN("Browser recent sites could not be saved");
        g_MenuApplication->Finalize();
    }
    void GlassShell::BrowserEdit(bool open){
        if(store_job||Conservative())return;
        SwkbdConfig cfg;
        if(R_FAILED(swkbdCreate(&cfg,0)))return;
        swkbdConfigMakePresetDefault(&cfg);swkbdConfigSetType(&cfg,SwkbdType_All);
        swkbdConfigSetGuideText(&cfg,open?"Enter HTTPS website":"Enter HTTPS bookmark (empty to clear)");
        swkbdConfigSetInitialText(&cfg,browser_bookmarks[browser_focus].c_str());
        char result[500]{};
        const auto rc=ShowSwkbd(&cfg,result,sizeof(result));swkbdClose(&cfg);
        if(R_FAILED(rc))return;
        const auto url=ul::glassnx::BrowserNormalize(result);
        if(result[0]&&url.empty()){store_status="Enter a valid HTTPS address";return;}
        if(open){BrowserLaunch(url);return;}
        if(!store::SaveBrowserBookmark(browser_focus,url)){store_status="Invalid address or bookmark could not be saved";return;}
        browser_bookmarks[browser_focus]=url;store_status=url.empty()?"Bookmark removed":"Bookmark saved";
    }
    void GlassShell::BrowserDownload(){
        if(store_job||Conservative()||!store_queue_ok)return;
        std::string url;
        if(!store::BrowserRequest(url)){
            store_status="Open a file link in Browser and press Minus to send it to HOME";
            return;
        }
        const auto host=ul::glassnx::BrowserHost(url);
        const std::vector<std::string> options=host.empty()?std::vector<std::string>{"Discard","Cancel"}:
            std::vector<std::string>{"Verify file details","Discard","Cancel"};
        const int choice=g_MenuApplication->DisplayDialog("Browser download",host.empty()?"Invalid saved link":url,options,true);
        if(choice==(host.empty()?0:1)){
            if(g_MenuApplication->DisplayDialog("Discard saved link?","This clears the pending request.",{"Discard","Cancel"},true)==0)
                store_status=store::ClearBrowserRequest()?"Link discarded":"Could not discard link";
            return;
        }
        if(choice!=0||host.empty())return;
        auto prompt=[](const char *guide,SwkbdType type,std::string &out){
            SwkbdConfig cfg;
            if(R_FAILED(swkbdCreate(&cfg,0)))return false;
            swkbdConfigMakePresetDefault(&cfg);
            swkbdConfigSetType(&cfg,type);
            swkbdConfigSetGuideText(&cfg,guide);
            char value[80]{};
            const auto rc=ShowSwkbd(&cfg,value,sizeof(value));
            swkbdClose(&cfg);
            out=value;
            return R_SUCCEEDED(rc);
        };
        std::string size,digest;
        if(!prompt("Publisher file size in bytes",SwkbdType_NumPad,size)||
           !prompt("Publisher SHA-256 (64 hexadecimal digits)",SwkbdType_All,digest))return;
        ul::glassnx::StoreItem item;
        if(!ul::glassnx::BrowserTransfer(url,size,digest,item)){
            store_status="Invalid size or SHA-256. Link retained.";return;
        }
        if(g_MenuApplication->DisplayDialog("Queue verified download?",host+"  /  "+size+" bytes\nSHA-256 "+item.sha256+"\nSave to Downloads only.",{"Queue download","Cancel"},true)!=0)return;
        auto match=std::find_if(store_queue.begin(),store_queue.end(),[&](const auto &row){return ul::glassnx::SameStoreItem(row.item,item);});
        if(match==store_queue.end()){
            if(store_queue.size()>=ul::glassnx::StoreMaxQueue){store_status="Download queue is full";return;}
            store_queue.push_back({item,"Queued"});
            if(!PersistStoreQueue()){store_queue.pop_back();return;}
        }
        const bool cleared=store::ClearBrowserRequest();
        SetStoreTab(4);
        store_status=cleared?"File is in Downloads":"File is in Downloads. Pending link could not be cleared.";
    }
    void GlassShell::BrowserPrivacy(){
        if(store_job||Conservative())return;
        const auto &bookmark=browser_bookmarks[browser_focus];
        const auto host=ul::glassnx::BrowserHost(bookmark);
        const std::vector<std::string> scopes=host.empty()
            ?std::vector<std::string>{"Default redirects","Content filters","Cancel"}
            :std::vector<std::string>{"Default redirects","Content filters",host,"Cancel"};
        const int scope=g_MenuApplication->DisplayDialog("Browser protection","Choose the default or a redirect rule for the selected bookmark host.",scopes,true);
        if(scope==1){
            const unsigned flags=store::BrowserFilters();
            const int filter=g_MenuApplication->DisplayDialog("Content filters",
                "Changes apply on the next browser launch. Allowed scripted popups navigate the current tab.",
                {flags&1?"Ad domains: blocked":"Ad domains: allowed",
                 flags&2?"Scripted popups: blocked":"Scripted popups: allowed","Cancel"},true);
            if(filter==0||filter==1)store_status=store::SaveBrowserFilters(flags^(1u<<filter))?
                "Content filter saved for next launch":"Could not save content filter";
            return;
        }
        if(scope==2&&!host.empty()){
            const int mode=g_MenuApplication->DisplayDialog(host,"Strict keeps redirects on this host. Balanced allows redirects to other HTTPS hosts.",{"Strict","Balanced","Use default","Cancel"},true);
            if(mode>=0&&mode<3)store_status=store::SaveBrowserSite(browser_focus,bookmark,mode)?"Site rule saved for next launch":"Could not save site rule";
            return;
        }
        if(scope!=0)return;
        const int choice=g_MenuApplication->DisplayDialog("Default protection","Strict keeps redirects on the same host. Balanced also permits redirects to other HTTPS hosts.",{"Strict","Balanced","Cancel"},true);
        if(choice!=0&&choice!=1)return;
        if(!store::SaveBrowserStrict(choice==0)){store_status="Could not save browser protection";return;}
        browser_strict=choice==0;store_status="Browser protection saved for next launch";
    }
    void GlassShell::BrowserRecent(){
        if(store_job||Conservative())return;
        auto options=browser_history;
        options.push_back("Clear recent sites");options.push_back("Cancel");
        const int choice=g_MenuApplication->DisplayDialog("Recent sites","Only hostnames are saved by GlassNX, not full URLs or search queries.",options,true);
        if(choice<0)return;
        if(static_cast<size_t>(choice)<browser_history.size()){
            BrowserLaunch("https://"+browser_history[choice]);return;
        }
        if(static_cast<size_t>(choice)==browser_history.size()){
            if(g_MenuApplication->DisplayDialog("Clear recent sites?","This clears the GlassNX launcher list, not NetSurf's own history or cookies.",{"Cancel","Clear"},true)!=1)return;
            if(store::SaveBrowserHistory({})){browser_history.clear();store_status="Recent sites cleared";}
            else store_status="Unable to clear recent sites";
        }
    }
    void GlassShell::RenderStoreBrowser(Renderer &r){
        Label(r,"Web Browser",470,195,55,750);
        Button(r,1350,195,470,65,browser_strict?"ZR  Strict protection":"ZR  Balanced protection",false,[this](){BrowserPrivacy();});
        Label(r,"Independent HTTPS browser",470,263,32,850);
        Button(r,1350,269,470,50,"ZL  Recent sites",false,[this](){BrowserRecent();});
        for(int i=0;i<ul::glassnx::BrowserSlots;i++){
            const int y=325+i*117;
            const auto host=ul::glassnx::BrowserHost(browser_bookmarks[i]);
            Surface(r,470,y,1350,100,24,i==browser_focus?AccentColor({94,111,156,255}):pu::ui::Color{52,64,91,220});
            if(i==browser_focus)OutlineShape(r,{230,241,255,235},470,y,1350,100,24);
            Glyph(r,"browser",496,y+18,60);
            Label(r,host.empty()?"Empty bookmark "+std::to_string(i+1):host,585,y+25,38,1160);
            hits.push_back({470,y,1350,100,[this,i](){browser_focus=i;}});
        }
        Button(r,470,810,425,82,"A  Open bookmark",false,[this](){if(browser_bookmarks[browser_focus].empty())BrowserEdit(true);else BrowserLaunch(browser_bookmarks[browser_focus]);});
        Button(r,915,810,430,82,"Y  Edit bookmark",false,[this](){BrowserEdit(false);});
        Button(r,1365,810,455,82,"X  Enter address",false,[this](){BrowserEdit(true);});
        Button(r,470,915,620,66,"Minus  Download link",false,[this](){BrowserDownload();});
    }
    void GlassShell::YieldStoreCache(){
        if(store_job&&store_job->IsCacheOnly()){store_job->Stop();PollStore();}
    }
    void GlassShell::RestoreDownloadArtwork(){
        if(store_job||store_auto||Conservative()||store_tab!=4)return;
        const auto visible=ul::glassnx::StoreQueueIndices(store_queue,store_queue_filter);
        const auto selected=std::find(visible.begin(),visible.end(),store_focus);
        const int start=selected==visible.end()?0:static_cast<int>(selected-visible.begin())/3*3;
        for(int i=start;i<start+3&&i<static_cast<int>(visible.size());++i){
            const auto &item=store_queue[visible[i]].item;
            if(store_download_art.count(item.sha256)||std::find(store_art_checked.begin(),store_art_checked.end(),item.sha256)!=store_art_checked.end())continue;
            if(store_art_checked.size()>=ul::glassnx::StoreMaxQueue)store_art_checked.erase(store_art_checked.begin());
            store_art_checked.push_back(item.sha256);
            store_job=std::make_unique<store::Job>();
            if(!store_job->StartQueueArtwork(item,true))store_job.reset();
            return;
        }
    }
    void GlassShell::LoadDownloadArtwork(){
        YieldStoreCache();
        if(store_job||Conservative()||store_focus<0||store_focus>=static_cast<int>(store_queue.size()))return;
        const auto &item=store_queue[store_focus].item;
        if(store_download_art.count(item.sha256)){store_status="Artwork already loaded";return;}
        store_job=std::make_unique<store::Job>();
        if(!store_job->StartQueueArtwork(item)){store_job.reset();store_status="Cannot start artwork request";return;}
        store_status="Finding matching SteamGridDB artwork";
    }
    void GlassShell::StoreInput(u64 down){
        if(store_detail){
            if(down&HidNpadButton_A)QueueStoreItem();
            else if(down&HidNpadButton_X)LoadStoreCover();
            return;
        }
        if(down&HidNpadButton_L){if(store_tab==0)OpenStoreInstalled();else SetStoreTab(store_tab-1);return;}
        if(down&HidNpadButton_R){if(store_tab==4)OpenStoreBrowser();else if(store_tab==5)OpenStoreInstalled();else SetStoreTab(store_tab+1);return;}
        if(store_tab==4){
            store_focus=ul::glassnx::StoreQueueFocus(ul::glassnx::StoreQueueIndices(store_queue,store_queue_filter),store_focus);
            if(down&HidNpadButton_Minus){ChooseStoreQueueFilter();return;}
        }
        if(store_tab==5){
            if(down&HidNpadButton_Minus)BrowserDownload();
            else if(down&HidNpadButton_ZL)BrowserRecent();
            else if(down&HidNpadButton_ZR)BrowserPrivacy();
            else if(down&HidNpadButton_A){if(browser_bookmarks[browser_focus].empty())BrowserEdit(true);else BrowserLaunch(browser_bookmarks[browser_focus]);}
            else if(down&HidNpadButton_Y)BrowserEdit(false);
            else if(down&HidNpadButton_X)BrowserEdit(true);
            else if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))browser_focus=std::max(0,browser_focus-1);
            else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))browser_focus=std::min(ul::glassnx::BrowserSlots-1,browser_focus+1);
            return;
        }
        if(store_tab==1&&(down&HidNpadButton_ZR)){StoreCheckUpdates();return;}
        if(store_tab==4&&(down&HidNpadButton_ZL)){StoreQueueOptions();return;}
        if(store_tab==4&&(down&HidNpadButton_ZR)){LoadDownloadArtwork();return;}
        if(down&HidNpadButton_X){YieldStoreCache();if(store_job){store_auto=false;store_job->cancel=true;}else if(store_tab==3)StoreSource(false);else if(store_tab==4)RemoveStoreItem();return;}
        if(down&HidNpadButton_Y){if(store_tab<3&&!store_job)StoreSearch();else if(store_tab==3&&!store_job)StoreSource(true);else if(store_tab==4)ToggleStoreQueue();return;}
        if(store_tab==3&&(down&(HidNpadButton_Up|HidNpadButton_StickLUp|HidNpadButton_Down|HidNpadButton_StickLDown))){
            const int delta=(down&(HidNpadButton_Up|HidNpadButton_StickLUp))?-1:1;
            SelectStoreSource((store_slot+delta+ul::glassnx::StoreSourceCount)%ul::glassnx::StoreSourceCount);
            return;
        }
        if(down&HidNpadButton_A){
            if(store_tab==3)StoreSource(true);
            else if(store_tab==4)StartStoreDownload();
            else OpenStoreProduct();
            return;
        }
        const int count=store_tab==4?static_cast<int>(store_queue.size()):store_tab==3?0:static_cast<int>(store_visible.size());
        int delta=0;
        if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))delta=store_tab<3?-2:-1;
        else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))delta=store_tab<3?2:1;
        else if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))delta=store_tab<3?-1:-3;
        else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))delta=store_tab<3?1:3;
        if(store_tab==4){store_focus=ul::glassnx::StoreQueueFocus(ul::glassnx::StoreQueueIndices(store_queue,store_queue_filter),store_focus,delta);return;}
        store_focus=std::clamp(store_focus+delta,0,std::max(0,count-1));
    }
    void GlassShell::RenderStore(Renderer &r){
        PollStore();
        if(store_tab==4)store_focus=ul::glassnx::StoreQueueFocus(ul::glassnx::StoreQueueIndices(store_queue,store_queue_filter),store_focus);
        RestoreDownloadArtwork();
        if(store_job&&store_job->IsDownload()){
            const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-store_started).count();
            store_rates.Update(store_job->network_received.load(),static_cast<u64>(std::max<decltype(ms)>(0,ms)));
        }
        if(store_detail){RenderStoreProduct(r);return;}
        const bool downloads=store_tab==4;
        r->RenderRectangleFill({18,28,43,255},0,0,1920,1080);
        FillShape(r,AccentColor({37,54,77,255}),0,0,1920,150,0);
        Glyph(r,"apps",75,45,62);
        Label(r,"GlassNX Shop",155,31,64,1100);
        Label(r,"Discover  /  Manage  /  Download",158,102,27,1100);
        Button(r,1510,35,310,80,"B  Back",false,[this](){CloseHub();});
        Surface(r,55,180,360,820,28,{47,54,75,210});
        const char *tabs[]={"Discover","Homebrew","My Collection","Sources","Downloads","Browser","Installed software"};
        for(int i=0;i<7;++i)Button(r,75,205+i*86,320,76,tabs[i],store_tab==i,[this,i](){if(i==6)OpenStoreInstalled();else if(i==5)OpenStoreBrowser();else SetStoreTab(i);});
        Label(r,StorageText(),90,830,30,300);Label(r,"L / R   Sections",90,910,28,300);
        if(store_tab==5)RenderStoreBrowser(r);
        else if(store_tab==3){
            Label(r,"Your sources",470,195,55,1300);
            for(int i=0;i<ul::glassnx::StoreSourceCount;i++){
                const int y=282+i*120;
                Surface(r,470,y,1350,105,24,i==store_slot?AccentColor({102,113,163,255}):pu::ui::Color{59,64,89,210});
                if(i==store_slot)OutlineShape(r,{240,242,255,235},470,y,1350,105,24);
                Label(r,"Source "+std::to_string(i+1),510,y+15,38,300);
                Label(r,store_source_labels[i],850,y+18,32,880);
                if(i==store_slot)Label(r,"Active",510,y+61,27,300);
                hits.push_back({470,y,1350,105,[this,i](){SelectStoreSource(i);}});
            }
            Label(r,"Private URLs remain on this SD card. Up / down to select.",490,782,29,1300);
            Button(r,470,845,660,85,"A  Add / change URL",false,[this](){StoreSource(true);});
            Button(r,1150,845,670,85,"X  Refresh source",false,[this](){StoreSource(false);});
            Label(r,"Local file: /glassnx/store/"+ul::glassnx::StoreSlotFile(store_slot,"catalog.json"),490,953,27,1300);
        }else if(downloads){
            Label(r,"Downloads",470,190,54,365);
            const char *filters[]={"All","Active","Queued","Finished","Errors"};
            Button(r,850,190,185,72,filters[static_cast<int>(store_queue_filter)],false,[this](){ChooseStoreQueueFilter();});
            Button(r,1050,190,360,72,"ZL  Queue options",false,[this](){StoreQueueOptions();});
            Button(r,1430,190,390,72,"ZR  Find artwork",false,[this](){LoadDownloadArtwork();});
            Surface(r,470,275,1350,340,30,{40,65,91,240});
            const u64 received=store_job&&store_job->IsDownload()?store_job->received.load():0;
            const u64 total=store_job&&store_job->IsDownload()?store_job->total.load():0;
            const auto rate=store_rates.RecentRate();
            const auto eta=store_rates.Eta(received,total);
            const int fill=total?static_cast<int>(1250.0*double(std::min(received,total))/double(total)):0;
            const bool active=store_active>=0&&store_active<static_cast<int>(store_queue.size());
            const int preview=active?store_active:store_focus;
            const bool has_preview=preview>=0&&preview<static_cast<int>(store_queue.size());
            if(has_preview){
                const auto &item=store_queue[preview].item;
                const auto art=store_download_art.find(item.sha256);
                FillShape(r,{29,43,65,255},510,294,120,120,14);
                if(art!=store_download_art.end())RoundedArt(r,art->second,510,294,120,120,14);
                else Glyph(r,item.type=="homebrew"?"apps":"folder",540,324,60);
            }
            const int label_x=has_preview?655:510;
            Label(r,active?store_queue[store_active].item.name:has_preview?store_queue[preview].item.name:"No active download",label_x,305,42,1780-label_x);
            Label(r,store_job&&store_job->rehashing.load()?"Checking saved data...":total?std::to_string(received/1048576)+" / "+std::to_string((total+1048575)/1048576)+" MiB  |  "+std::to_string(static_cast<u64>(rate/1024))+" KiB/s  |  "+(eta?std::to_string((eta+59)/60)+" min remaining":"Estimating"):has_preview?store_queue[preview].status+"  /  "+std::to_string((store_queue[preview].item.bytes+1048575)/1048576)+" MiB":"Start a queued item to download",label_x,374,30,1780-label_x);
            FillShape(r,{70,86,110,255},520,435,1250,15,7);if(fill)FillShape(r,{92,184,232,255},520,435,fill,15,7);
            FillShape(r,{25,42,63,255},520,475,1250,105,8);
            const double peak=std::max(1.0,store_rates.Peak());
            if(total)for(size_t i=0;i<store_rates.Count();++i){
                const int h=static_cast<int>(95.0*store_rates.Sample(i)/peak);
                if(h)FillShape(r,{86,174,225,255},530+static_cast<int>(i)*41,575-h,34,h,2);
            }
            const auto visible=ul::glassnx::StoreQueueIndices(store_queue,store_queue_filter);
            const auto selected=std::find(visible.begin(),visible.end(),store_focus);
            const int start=selected==visible.end()?0:static_cast<int>(selected-visible.begin())/3*3;
            for(int i=0;i<3&&start+i<static_cast<int>(visible.size());++i){
                const int n=visible[start+i],y=630+i*90;const auto &q=store_queue[n];
                FillShape(r,n==store_focus?AccentColor({62,96,132,255}):pu::ui::Color{36,48,66,255},470,y,1350,80,16);
                const auto art=store_download_art.find(q.item.sha256);
                if(art!=store_download_art.end())RoundedArt(r,art->second,485,y+7,66,66,10);
                else Glyph(r,q.item.type=="homebrew"?"apps":"folder",495,y+17,46);
                Label(r,q.item.name,575,y+6,32,815);
                Label(r,std::to_string((q.item.bytes+1048575)/1048576)+" MiB  /  "+q.item.version,575,y+47,24,815);
                Label(r,q.status,1440,y+22,30,340);
                hits.push_back({470,y,1350,80,[this,n](){store_focus=n;}});
            }
            if(visible.empty())Label(r,store_queue.empty()?"Your download queue is empty":"No tasks match this filter",510,685,38,1250);
            Button(r,470,915,435,78,"A  Start / resume",false,[this](){StartStoreDownload();});
            Button(r,925,915,435,78,store_auto?"Y  Stop queue":"Y  Start queue",store_auto,[this](){ToggleStoreQueue();});
            Button(r,1380,915,440,78,store_job&&!store_job->IsCacheOnly()?(store_job->IsDownload()?"X  Pause":"X  Cancel"):"X  Remove",false,[this](){YieldStoreCache();if(store_job){store_auto=false;store_job->cancel=true;}else RemoveStoreItem();});
        }else{
            Label(r,store_tab==0?"Discover":store_tab==1?(store_updates_only?"Homebrew updates":"Homebrew"):"My Collection",470,190,55,900);
            if(store_tab==1)Button(r,1000,195,410,72,store_updates_ready?"ZR  Update options":"ZR  Check updates",false,[this](){StoreCheckUpdates();});
            Button(r,1430,195,390,72,store_query.empty()?"Y  Search":store_query,false,[this](){if(!store_job)StoreSearch();});
            Surface(r,470,290,1350,180,32,{168,111,76,200});
            Label(r,store_catalog.name.empty()?"Make it your own":store_catalog.name,510,320,45,1250);
            Label(r,store_job&&store_job->IsUpdateScan()?"Checking "+std::to_string(store_job->received.load())+" / "+std::to_string(store_job->total.load())+" local versions":std::to_string(store_visible.size())+" available items  /  Authorized catalog",510,390,31,1250);
            const int start=(store_focus/4)*4;
            for(int i=0;i<4&&start+i<static_cast<int>(store_visible.size());++i){
                const int n=start+i,x=470+(i%2)*685,y=500+(i/2)*205;
                const auto &item=store_catalog.items[store_visible[n]];
                FillShape(r,n==store_focus?AccentColor({106,116,166,255}):pu::ui::Color{59,60,83,255},x,y,665,190,26);
                if(n==store_focus)OutlineShape(r,{240,242,255,235},x,y,665,190,26);
                Glyph(r,item.type=="homebrew"?"apps":item.type=="backup"?"games":"folder",x+30,y+45,75);
                Label(r,item.name,x+135,y+36,36,500);
                Label(r,item.version+"  /  "+std::to_string((item.bytes+1048575)/1048576)+" MiB",x+135,y+100,28,500);
                const auto update=store_updates.find(item.id);
                if(update!=store_updates.end()&&update->second==ul::glassnx::StoreUpdateState::Available)
                    Label(r,"Update available",x+135,y+145,25,500);
                hits.push_back({x,y,665,190,[this,n](){store_focus=n;OpenStoreProduct();}});
            }
            if(store_visible.empty()&&store_tab==1&&store_updates_only){
                Label(r,"No matching known updates",510,550,45,1250);
                Button(r,510,650,650,84,"Show all homebrew",true,[this](){store_updates_only=false;FilterStore();});
            }else if(store_visible.empty()){
                Label(r,"Nothing to browse yet",510,550,45,1250);
                Button(r,510,650,650,84,"Configure a source",true,[this](){SetStoreTab(3);});
            }else Button(r,470,915,700,78,"A  View details",false,[this](){OpenStoreProduct();});
        }
        if(!store_status.empty())Label(r,store_status,470,1020,27,1350);
    }
    void GlassShell::OpenStorageSoftware(bool sd){
        if(Conservative()){
            g_MenuApplication->ShowNotification("Close the game and disable Safe Mode before managing storage");return;
        }
        CloseHub();hub_mode=15;storage_sd=sd;storage_focus=0;hits.clear();touched=true;
        RefreshStorageSoftware();
    }
    void GlassShell::FilterStorageSoftware(u64 previous){
        storage_titles=ul::glassnx::FilterStorage(storage_all_titles,storage_sd);
        storage_usage=ul::glassnx::SummarizeStorage(storage_titles,storage_sd);
        storage_focus=ul::glassnx::StorageSelection(storage_titles,previous,storage_focus);
    }
    void GlassShell::SwitchStorageDrive(bool sd){
        if(storage_sd==sd)return;
        const u64 selected=storage_focus>=0&&storage_focus<static_cast<int>(storage_titles.size())?storage_titles[storage_focus].id:0;
        storage_sd=sd;storage_focus=0;FilterStorageSoftware(selected);
        hits.clear();touched=true;
    }
    void GlassShell::RefreshStorageSoftware(){
        const u64 selected=storage_focus>=0&&storage_focus<static_cast<int>(storage_titles.size())?storage_titles[storage_focus].id:0;
        storage_titles.clear();storage_all_titles.clear();storage_partial=false;storage_usage={};
        if(Conservative()){storage_partial=true;storage_focus=0;return;}
        for(s32 offset=0;offset<4096;){
            NsApplicationRecord records[32]{};s32 count=0;
            if(R_FAILED(nsListApplicationRecord(records,32,offset,&count))||count<0||count>32){storage_partial=true;break;}
            if(!count)break;
            for(s32 i=0;i<count;++i){
                const u64 id=records[i].application_id;
                if(id<0x0100000000010000ULL||(id&0xFFFULL)!=0)continue;
                unsigned location=0;
                if(!SoftwareLocation(id,location)){storage_partial=true;continue;}
                if(location&3u){
                    if(std::any_of(storage_all_titles.begin(),storage_all_titles.end(),[id](const auto &item){return item.id==id;})){storage_partial=true;continue;}
                    ul::glassnx::StorageSoftware title{id,"",location};
                    title.name=SoftwareName(id,title.named);
                    ReadSoftwareSizes(title);
                    storage_all_titles.push_back(std::move(title));
                }
            }
            offset+=count;if(offset>=4096)storage_partial=true;
        }
        ul::glassnx::SortStorage(storage_all_titles);
        FilterStorageSoftware(selected);
        next_metrics={};ReadMetrics();ReadInternalStorage();
    }
    void GlassShell::ArchiveStorageSoftware(){
        using namespace ul::glassnx;
        if(Conservative()||storage_focus<0||storage_focus>=static_cast<int>(storage_titles.size()))return;
        const auto title=storage_titles[storage_focus];
        if(!CanRemoveSoftware(title,storage_sd)){
            g_MenuApplication->ShowNotification("Name or size unavailable, or content restricted. Press Y to refresh.");return;
        }
        auto verified=title;
        bool running=true;
        if(R_FAILED(nsIsAnyApplicationRunning(&running))||running||
            !SoftwareLocation(title.id,verified.location)||verified.location!=title.location||
            !ReadSoftwareSizes(verified)||verified.internal_bytes!=title.internal_bytes||verified.sd_bytes!=title.sd_bytes){
            g_MenuApplication->DisplayDialog("Software changed","Close running games and refresh the storage list before removing software. No changes made.",{"OK"},true);
            RefreshStorageSoftware();return;
        }
        const auto summary=title.name+"\nSystem memory: "+((title.location&1u)?FormatStorageBytes(title.internal_bytes):std::string("Not installed"))+
            "\nmicroSD: "+((title.location&2u)?FormatStorageBytes(title.sd_bytes):std::string("Not installed"))+
            "\nRemove installed software, updates and DLC from all drives. Keep save data and HOME icon. Redownload may be required.";
        const auto confirm=g_MenuApplication->DisplayDialog("Delete installed software (archive)?",summary,{"Cancel","Remove software"},true);
        if(confirm!=1)return;
        running=true;
        if(Conservative()||R_FAILED(nsIsAnyApplicationRunning(&running))||running||
            !SoftwareLocation(title.id,verified.location)||verified.location!=title.location||
            !ReadSoftwareSizes(verified)||verified.internal_bytes!=title.internal_bytes||verified.sd_bytes!=title.sd_bytes){
            g_MenuApplication->ShowNotification("Software changed; removal canceled");RefreshStorageSoftware();return;
        }
        next_metrics={};ReadMetrics();ReadInternalStorage();
        const auto before_internal=internal_free,before_sd=free_bytes;
        const auto rc=nsDeleteApplicationEntity(title.id);
        if(R_FAILED(rc)){
            char error[64]={};snprintf(error,sizeof(error),"Software removal failed: 0x%08X",unsigned(rc));
            RefreshStorageSoftware();
            g_MenuApplication->DisplayDialog("Storage",error,{"OK"},true);return;
        }
        MarkListDirty();RefreshStorageSoftware();
        const auto internal_delta=FreedStorageBytes(before_internal,internal_free),sd_delta=FreedStorageBytes(before_sd,free_bytes);
        std::string result=title.name+"\nSoftware removal succeeded. Save data was not selected for deletion.";
        if(title.location&1u)result+="\nSystem free-space increase: "+FormatStorageBytes(internal_delta);
        if(title.location&2u)result+="\nmicroSD free-space increase: "+FormatStorageBytes(sd_delta);
        result+="\nMeasured immediately after removal. Press Y if capacity has not updated.";
        g_MenuApplication->DisplayDialog("Software archived",result,{"OK"},true);
    }
    void GlassShell::ShowStorageDetails(){
        using namespace ul::glassnx;
        if(storage_focus<0||storage_focus>=static_cast<int>(storage_titles.size()))return;
        const auto &title=storage_titles[storage_focus];
        std::string detail;
        auto append=[&](const char *drive,bool sd){
            if(!(title.location&(sd?2u:1u)))return;
            const auto &parts=DriveParts(title,sd);
            detail+=std::string(drive)+": "+FormatStorageBytes(parts.Total())+"\n";
            if(parts.Total()>=0)detail+="Base game: "+FormatStorageBytes(parts.application)+
                " | Updates: "+FormatStorageBytes(parts.patch)+" | DLC: "+FormatStorageBytes(parts.addon)+"\n";
        };
        append("System memory",false);append("microSD",true);
        detail+="Save data and screenshots are not included.";
        g_MenuApplication->DisplayDialog(title.name,detail,{"OK"},true);
    }
    void GlassShell::StorageInput(u64 down){
        if(down&HidNpadButton_Y){RefreshStorageSoftware();return;}
        if(down&HidNpadButton_ZL){SwitchStorageDrive(false);return;}
        if(down&HidNpadButton_ZR){SwitchStorageDrive(true);return;}
        if(storage_titles.empty())return;
        if(down&HidNpadButton_X){ShowStorageDetails();return;}
        if(down&HidNpadButton_A){ArchiveStorageSoftware();return;}
        int step=0;
        if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))step=-1;
        else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))step=1;
        else if(down&HidNpadButton_L)step=-5;
        else if(down&HidNpadButton_R)step=5;
        storage_focus=std::clamp(storage_focus+step,0,static_cast<int>(storage_titles.size())-1);
    }
    void GlassShell::RenderStorageSoftware(Renderer &r){
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,storage_from_store?"Installed software":"Storage Center",100,65,62,1300);
        Label(r,"ZL / ZR  Switch drive",835,100,27,620);
        Button(r,1510,80,300,80,storage_from_store?"B  Shop":"B  Back",false,[this](){LeaveStorageSoftware();});
        Button(r,100,165,550,76,"System memory",!storage_sd,[this](){SwitchStorageDrive(false);});
        Button(r,670,165,550,76,"microSD card",storage_sd,[this](){SwitchStorageDrive(true);});
        Button(r,1240,165,570,76,"Y  Refresh",false,[this](){RefreshStorageSoftware();});
        const s64 total=storage_sd?total_bytes:internal_total,free=storage_sd?free_bytes:internal_free;
        Surface(r,100,265,1720,150,28,{42,61,88,210});
        Label(r,StorageSummary(total,free),140,275,37,1580);
        using namespace ul::glassnx;
        const auto remainder=UnclassifiedBytes(storage_usage,total,free);
        const auto &known=storage_usage.known;
        const pu::ui::Color categories[]={{100,160,240,255},{171,130,235,255},{91,191,166,255},{144,154,175,255}};
        const char *labels[]={"Games","Updates","DLC","Other / unclassified"};
        const std::int64_t amounts[]={known.application,known.patch,known.addon,remainder};
        FillShape(r,{72,85,108,255},140,375,1640,16,8);
        if(remainder>=0){
            std::int64_t cumulative=0;int previous=0;
            for(int k=0;k<4;++k){
                cumulative+=amounts[k];
                const int edge=static_cast<int>(1640.0*double(cumulative)/double(total));
                if(edge>previous)r->RenderRectangleFill(categories[k],140+previous,375,edge-previous,16);
                previous=edge;
                const int x=140+k*405;
                r->RenderRectangleFill(categories[k],x,330,16,16);
                Label(r,std::string(labels[k])+": "+FormatStorageBytes(amounts[k]),x+25,321,27,375);
            }
        }else if(total>0&&free>=0&&free<=total){
            const int used=static_cast<int>(1640.0*double(total-free)/double(total));
            if(used>0)FillShape(r,AccentColor({115,163,235,255}),140,375,used,16,8);
            Label(r,"Category totals unavailable or inconsistent",140,322,27,1580);
        }else Label(r,"Drive capacity unavailable",140,322,27,1580);
        Label(r,std::to_string(storage_titles.size())+" titles  /  Largest first"+(storage_partial?"  /  Partial scan":"")+(storage_usage.unknown?"  /  "+std::to_string(storage_usage.unknown)+" unknown sizes":""),100,438,30,1240);
        if(!storage_titles.empty())Label(r,"Page "+std::to_string(storage_focus/5+1)+" / "+std::to_string((storage_titles.size()+4)/5),1570,438,30,450,true);
        if(storage_titles.empty())Label(r,storage_partial?"Storage list incomplete. Press Y to retry.":"No software installed on this drive.",100,570,40,1600);
        const int start=(storage_focus/5)*5;
        for(int i=0;i<5&&start+i<static_cast<int>(storage_titles.size());++i){
            const auto idx=start+i;const auto &title=storage_titles[idx];const int y=495+i*90;
            FillShape(r,idx==storage_focus?AccentColor({54,84,124,255}):pu::ui::Color{29,42,61,255},100,y,1720,80,20);
            if(idx==storage_focus)OutlineShape(r,{225,239,255,235},100,y,1720,80,20);
            Label(r,title.named?title.name:"Unknown title: "+title.name,130,y+5,37,1050);
            Label(r,(title.location&~3u)?"Restricted":(title.location&3)==3?"Both drives":storage_sd?"microSD":"System memory",130,y+44,27,1050);
            Label(r,ul::glassnx::FormatStorageBytes(ul::glassnx::DriveBytes(title,storage_sd)),1230,y+22,37,560);
            hits.push_back({100,y,1720,80,[this,idx](){storage_focus=idx;}});
        }
        const bool allowed=!Conservative()&&storage_focus>=0&&storage_focus<static_cast<int>(storage_titles.size())&&ul::glassnx::CanRemoveSoftware(storage_titles[storage_focus],storage_sd);
        if(allowed)Button(r,1300,950,510,80,"A  Remove software",false,[this](){ArchiveStorageSoftware();});
        else Label(r,"Removal unavailable",1555,975,30,500,true);
        Button(r,100,950,275,80,"L  Previous",false,[this](){StorageInput(HidNpadButton_L);});
        Button(r,395,950,275,80,"R  Next",false,[this](){StorageInput(HidNpadButton_R);});
        if(!storage_titles.empty())Button(r,695,950,570,80,"X  Storage details",false,[this](){ShowStorageDetails();});
    }

    std::string GlassShell::StorageText() const {
        if(free_bytes<0)return "Unavailable";
        if(free_bytes==0)return "0 B free";
        const double gib=double(free_bytes)/1073741824.0;
        char out[48]={};
        if(gib<1)snprintf(out,sizeof(out),"%.0f MiB free",double(free_bytes)/1048576.0);
        else snprintf(out,sizeof(out),"%.1f GiB free",gib);
        return out;
    }
    void GlassShell::SetPage(Page p) {
        if(p==page) return;
        dock_focus=-1;
        if((p==Page::Control || p==Page::Notifications) && static_cast<int>(page)<4) {
            previous=page;previous_focus=focus;previous_offset=offset;previous_filter=filter;previous_section=setting_section;previous_search=search;
        }
        if(p==Page::Settings)setting_section=0;
        if(p==Page::Control){if(!Conservative())next_metrics={};RefreshClocks();}
        page=p; focus=0;offset=0;filter=0;alert_offset=0;animated_focus=-1;search.clear();hits.clear();transition=std::chrono::steady_clock::now();
    }
    std::string GlassShell::DisplayName(u32 index){
        auto &all=entries->GetEntries();
        if(index>=all.size())return {};
        if(!list_dirty&&list_revision==entries->GlassEntriesRevision()&&index<cached_names.size()&&!cached_names[index].empty()){
            auto &e=all[index];
            if((e.Is<EntryType::Application>()||e.Is<EntryType::Homebrew>())&&!e.control.name.empty())return e.control.name;
            return cached_names[index];
        }
        return EntryName(all[index]);
    }
    const std::vector<u32> &GlassShell::List() {
        auto &all=entries->GetEntries();
        const auto revision=entries->GlassEntriesRevision();
        const bool suspended=g_GlobalSettings.IsSuspended();
        if(!list_dirty&&list_page==page&&list_filter==filter&&list_sort==sort_name&&
           list_suspended==suspended&&list_revision==revision&&list_search==search&&cached_names.size()==all.size())
            return cached_list;
        if(list_dirty||list_revision!=revision||cached_names.size()!=all.size()){
            cached_names.assign(all.size(),{});
            for(size_t i=0;i<all.size();++i)if(!all[i].Is<EntryType::Invalid>())cached_names[i]=EntryName(all[i]);
        }
        list_dirty=false;list_page=page;list_filter=filter;list_sort=sort_name;list_suspended=suspended;
        list_revision=revision;list_search=search;
        auto &result=cached_list;result.clear();result.reserve(all.size());
        const auto needle=Fold(search);
        for(u32 i=0;i<all.size();++i) {
            auto &e=all[i];
            if(e.Is<EntryType::Invalid>())continue;
            const auto name=Fold(cached_names[i]);
            if(!needle.empty() && name.find(needle)==std::string::npos)continue;
            const bool game=IsGameEntry(i);
            const bool utility=e.Is<EntryType::Application>()&&!game;
            if(page==Page::Library&&filter==4){result.push_back(i);continue;}
            if(page==Page::Apps) {
                if((filter==0 && (e.Is<EntryType::Homebrew>()||e.IsSpecial()||utility)) ||
                    (filter==1 && e.Is<EntryType::Homebrew>()) ||
                    (filter==2 && (utility||(e.IsSpecial() && !e.Is<EntryType::SpecialEntryAlbum>() && !e.Is<EntryType::SpecialEntryWebBrowser>()))) ||
                    (filter==3 && (e.Is<EntryType::SpecialEntryAlbum>()||e.Is<EntryType::SpecialEntryWebBrowser>()||name=="youtube tv"||name=="youtube")))result.push_back(i);
            } else if(page==Page::Library) {
                if((filter==0 && (game||e.Is<EntryType::Folder>())) ||
                    (filter==1 && game && Favorite(e.app_info.app_id)) ||
                    (filter==2 && e.Is<EntryType::Folder>()) ||
                    (filter==3 && game && std::find(recent.begin(),recent.end(),e.app_info.app_id)!=recent.end()))result.push_back(i);
            } else if(game || g_GlobalSettings.IsEntrySuspended(e)) result.push_back(i);
        }
        if(page==Page::Library && filter==3)std::stable_sort(result.begin(),result.end(),[&](u32 a,u32 b){return std::find(recent.begin(),recent.end(),all[a].app_info.app_id)<std::find(recent.begin(),recent.end(),all[b].app_info.app_id);});
        else if(sort_name && page!=Page::Home)std::stable_sort(result.begin(),result.end(),[&](u32 a,u32 b){return Fold(cached_names[a])<Fold(cached_names[b]);});
        if(page==Page::Home) {
            std::stable_sort(result.begin(),result.end(),[&](u32 a,u32 b){
                auto rank=[&](u32 i){return all[i].Is<EntryType::Application>()?std::find(recent.begin(),recent.end(),all[i].app_info.app_id):recent.end();};
                return rank(a)<rank(b);
            });
            const auto it=std::find_if(result.begin(),result.end(),[&](u32 i){return g_GlobalSettings.IsEntrySuspended(all[i]);});
            if(it!=result.end()) std::rotate(result.begin(),it,it+1);
        }
        return result;
    }
    void GlassShell::Picture(Renderer &r,const pu::sdl2::TextureHandle::Ref &t,int x,int y,int w,int h) {
        if(t && t->Get()) r->RenderTexture(t->Get(),x,y,pu::ui::render::TextureRenderOptions({},w,h,{},{},{}));
    }
    void GlassShell::PrepareBackdropBlur(){
        const int sample=blur/15;
        if(backdrop_blur==sample&&blurred_backdrop.size()==backdrop.size())return;
        backdrop_blur=sample;blurred_backdrop.clear();
        if(backdrop.size()!=240*135*4)return;
        blurred_backdrop.resize(backdrop.size());
        // Separable 3x3 average: one shared low-resolution blur per theme/strength.
        std::vector<unsigned short> horizontal(240*135*3);
        for(int y=0;y<135;++y)for(int x=0;x<240;++x)for(int k=0;k<3;++k){
            unsigned sum=0;
            for(int dx=-1;dx<=1;++dx)sum+=backdrop[(y*240+std::clamp(x+dx*sample,0,239))*4+k];
            horizontal[(y*240+x)*3+k]=static_cast<unsigned short>(sum);
        }
        for(int y=0;y<135;++y)for(int x=0;x<240;++x){
            for(int k=0;k<3;++k){
                unsigned sum=0;
                for(int dy=-1;dy<=1;++dy)sum+=horizontal[(std::clamp(y+dy*sample,0,134)*240+x)*3+k];
                blurred_backdrop[(y*240+x)*4+k]=static_cast<u8>((sum+4)/9);
            }
            blurred_backdrop[(y*240+x)*4+3]=255;
        }
    }
    pu::sdl2::TextureHandle::Ref GlassShell::Material(int x,int y,int w,int h,bool selected) {
        if(Conservative())return {};
        const bool gpu=quality_render&&enhanced_glass&&liquid_glass.IsReady();
        const auto key=std::to_string(gpu?0:x)+"/"+std::to_string(gpu?0:y)+"/"+std::to_string(w)+"/"+std::to_string(h)+"/"+std::to_string(theme)+"/"+std::to_string(glass)+"/"+std::to_string(blur)+"/"+std::to_string(selected)+"/"+std::to_string(gpu);
        auto it=materials.find(key);if(it!=materials.end())return it->second;
        // Cache at half logical resolution; the GPU composites the translucent
        // textured bevel. No per-frame rasterization or framebuffer readback.
        const int tw=(w+3)/4,th=(h+3)/4;
        const size_t bytes=static_cast<size_t>(tw)*th*4;
        if(bytes>2*1024*1024||material_budget==0)return {};
        // Do not churn every cached panel when a large page fills the cache.
        while(!materials.empty()&&(material_bytes+bytes>6*1024*1024 || materials.size()>=48)){
            auto victim=materials.begin();int vw=0,vh=0;
            if(victim->second&&SDL_QueryTexture(victim->second->Get(),nullptr,nullptr,&vw,&vh)==0&&vw>0&&vh>0){
                const size_t used=size_t(vw)*vh*4;material_bytes-=std::min(material_bytes,used);
            }
            materials.erase(victim);
        }
        if(material_bytes+bytes>6*1024*1024)return {};
        --material_budget;
        if(!gpu)PrepareBackdropBlur();
        const auto shade=WallpaperTint();
        const float radius=std::max(2.f,std::min(13.f,std::min(tw,th)/2.f-1.f));
        const auto tint=AccentColor(GlassColors[theme]);
        std::vector<u8> rgba(static_cast<size_t>(tw)*th*4);
        auto byte=[](float v){return static_cast<u8>(std::clamp(v,0.f,255.f));};
        for(int py=0;py<th;py++) for(int px=0;px<tw;px++) {
            const float qx=std::abs(px+.5f-tw*.5f)-(tw*.5f-radius-1);
            const float qy=std::abs(py+.5f-th*.5f)-(th*.5f-radius-1);
            const float ox=std::max(qx,0.f),oy=std::max(qy,0.f);
            const float distance=std::sqrt(ox*ox+oy*oy);
            const float d=distance+std::min(std::max(qx,qy),0.f)-radius;
            const float cover=std::clamp(.8f-d,0.f,1.f);
            const float v=float(py)/th;
            const float rim=std::max(0.f,1.f-std::abs(d+.65f)/1.25f);
            const float light=std::max(0.f,1.f-std::abs(d+2.5f)/3.f);
            const float u=float(px)/tw;
            const float angle=.20f+.80f*(1-v)*(1-v);
            const float lower=std::max(0.f,(v-.70f)/.30f)*(0.30f+0.75f*u);
            const float edge_shadow=std::max(0.f,1.f-std::abs(d+2.f)/3.f)*lower;
            const float reflection=std::max(0.f,1.f-std::abs(float(px)/tw+v*.55f-.4f)/.23f);
            const float shine=(1.f-v)*.052f+reflection*.095f+rim*(selected?.78f:.61f)*angle+light*.065f+rim*lower*.20f;
            const auto p=(static_cast<size_t>(py)*tw+px)*4;
            // Sample the real wallpaper with a low-frequency blur and edge
            // displacement. Cached per panel position, never reads the GPU framebuffer.
            const float edge=std::clamp(1.f-std::abs(d+1.f)/7.f,0.f,1.f);
            const float lens=edge*edge;
            const float nx=px+.5f<tw*.5f?-1.f:1.f,ny=py+.5f<th*.5f?-1.f:1.f;
            const float gradx=ox>0.f?ox/std::max(1.f,distance):qx>qy?1.f:0.f;
            const float grady=oy>0.f?oy/std::max(1.f,distance):qy>=qx?1.f:0.f;
            const int sx=std::clamp(int((x+px*4-nx*gradx*lens*24.f)/8.f),0,239);
            const int sy=std::clamp(int((y+py*4-ny*grady*lens*24.f)/8.f),0,134);
            for(int k=0;k<3;k++) {
                const float tc=k==0?tint.r:k==1?tint.g:tint.b;
                float bg=tc;
                if(!gpu&&!blurred_backdrop.empty()) {
                    bg=blurred_backdrop[(sy*240+sx)*4+k];
                    const float sc=k==0?shade.r:k==1?shade.g:shade.b;
                    bg=bg*(1-shade.a/255.f)+sc*(shade.a/255.f);
                }
                const float colored=bg*.86f+tc*.14f;
                rgba[p+k]=byte(colored*(1.f-.12f*edge_shadow)+(255-colored)*shine);
            }
            rgba[p+3]=byte(cover*((100-glass)*1.15f+(gpu?30.f:82.f)+18*(1-v)+rim*(selected?125:90)+light*18));
        }
        auto tex=SDL_CreateTexture(pu::ui::render::GetMainRenderer(),SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,tw,th);
        if(!tex)return {};
        if(SDL_UpdateTexture(tex,nullptr,rgba.data(),tw*4)!=0 || SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND)!=0) {SDL_DestroyTexture(tex);return {};}
        SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear);
        material_bytes+=bytes;
        auto handle=pu::sdl2::TextureHandle::New(tex);materials.emplace(key,handle);return handle;
    }
    // Small pre-rasterized translucent panels; a cache hit is one texture copy.
    // Performance mode avoids repeated SDL_gfx rounded fill/outline passes.
    void GlassShell::Shape(Renderer &r,pu::ui::Color c,int x,int y,int w,int h,int radius,bool outline){
        if(w<=0||h<=0||c.a==0)return;
        radius=std::clamp(radius,0,std::min(w,h)/2);
        if(std::min(w,h)<=3||(!outline&&radius<=1)){r->RenderRectangleFill(c,x,y,w,h);return;}
        const std::array<int,8> key{w,h,radius,c.r,c.g,c.b,c.a,outline?1:0};
        if(!quality_render&&!Conservative()){
            const auto it=shape_cache.find(key);
            if(it!=shape_cache.end()){Picture(r,it->second,x,y,w,h);return;}
            // Small glyphs are rasterized at full logical resolution; large
            // panels use a bounded lower-resolution texture for one-copy drawing.
            const int scale=std::max(w,h)>320?4:std::max(w,h)>100?2:1;
            const int tw=(w+scale-1)/scale,th=(h+scale-1)/scale;
            const size_t bytes=size_t(tw)*th*4;
            if(shape_budget&&shape_cache.size()<128&&shape_bytes+bytes<=3*1024*1024){
                --shape_budget;
                const auto pixels=ul::glassnx::RasterShape(tw,th,float(w),float(h),float(radius),c.r,c.g,c.b,c.a,outline);
                auto tex=SDL_CreateTexture(pu::ui::render::GetMainRenderer(),SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,tw,th);
                if(tex){
                    if(SDL_UpdateTexture(tex,nullptr,pixels.data(),tw*4)==0&&SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND)==0){
                        SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear);
                        auto handle=pu::sdl2::TextureHandle::New(tex);
                        shape_cache.emplace(key,handle);shape_bytes+=bytes;
                        Picture(r,handle,x,y,w,h);return;
                    }
                    SDL_DestroyTexture(tex);
                }
            }
        }
        // Same geometry when cache is warming or allocation is disallowed.
        const int rad=std::max(1,std::min(radius,std::min(w,h)/2-1));
        if(outline)r->RenderRoundedRectangle(c,x,y,w,h,rad);
        else r->RenderRoundedRectangleFill(c,x,y,w,h,rad);
    }
    void GlassShell::Surface(Renderer &r,int x,int y,int w,int h,int radius,pu::ui::Color tint,bool selected){
        if(w<=0||h<=0)return;
        if(quality_render&&!Conservative()){ul::glassnx::DrawSurface(r,x,y,w,h,radius,tint,selected);return;}
        const auto key=std::to_string(w)+"/"+std::to_string(h)+"/"+std::to_string(radius)+"/"+std::to_string(tint.r)+"/"+std::to_string(tint.g)+"/"+std::to_string(tint.b)+"/"+std::to_string(tint.a)+"/"+std::to_string(selected);
        auto it=surface_cache.find(key);
        if(it!=surface_cache.end()){Picture(r,it->second,x,y,w,h);return;}
        const int tw=(w+3)/4,th=(h+3)/4;
        const size_t bytes=size_t(tw)*th*4;
        if(!Conservative()&&surface_budget&&surface_cache.size()<48&&surface_bytes+bytes<=2*1024*1024){
            --surface_budget;
            const float rad=std::max(1.f,std::min(radius/4.f,std::min(tw,th)*.5f-.5f));
            std::vector<u8> pixels(size_t(tw)*th*4);
            for(int yy=0;yy<th;++yy)for(int xx=0;xx<tw;++xx){
                const float qx=std::abs(xx+.5f-tw*.5f)-(tw*.5f-rad);
                const float qy=std::abs(yy+.5f-th*.5f)-(th*.5f-rad);
                const float ox=std::max(0.f,qx),oy=std::max(0.f,qy);
                const float d=std::sqrt(ox*ox+oy*oy)+std::min(0.f,std::max(qx,qy))-rad;
                const float coverage=std::clamp(.5f-d,0.f,1.f);
                const float edge=std::clamp(1.25f-std::abs(d+.4f),0.f,1.f)*(selected?.78f:.40f);
                const float shine=edge+.04f*(1.f-float(yy)/th);
                const auto p=(size_t(yy)*tw+xx)*4;
                pixels[p]=static_cast<u8>(tint.r+(255-tint.r)*shine);
                pixels[p+1]=static_cast<u8>(tint.g+(255-tint.g)*shine);
                pixels[p+2]=static_cast<u8>(tint.b+(255-tint.b)*shine);
                pixels[p+3]=static_cast<u8>(coverage*(tint.a+(255-tint.a)*edge));
            }
            auto tex=SDL_CreateTexture(pu::ui::render::GetMainRenderer(),SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,tw,th);
            if(tex){
                if(SDL_UpdateTexture(tex,nullptr,pixels.data(),tw*4)==0&&SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND)==0){
                    SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear);
                    auto handle=pu::sdl2::TextureHandle::New(tex);surface_cache.emplace(key,handle);surface_bytes+=bytes;
                    Picture(r,handle,x,y,w,h);return;
                }
                SDL_DestroyTexture(tex);
            }
        }
        // Bounded fallback, also safe while a game is suspended.
        FillShape(r,tint,x,y,w,h,std::max(1,std::min(radius,std::min(w,h)/2-1)));
        if(selected)OutlineShape(r,{237,243,255,210},x,y,w,h,std::max(1,std::min(radius,std::min(w,h)/2-1)));
    }
    void GlassShell::Card(Renderer &r,int x,int y,int w,int h,bool selected) {
        const int radius=std::min(50,std::min(w,h)/2-1);
        if(quality_render&&!Conservative()){
            FillShape(r,{29,25,66,18},x-4,y+12,w+8,h,radius+4);
            FillShape(r,{18,18,47,32},x,y+5,w,h,radius);
        }
        if(quality_render&&enhanced_glass&&!Conservative())liquid_glass.Draw(pu::ui::render::GetMainRenderer(),x,y,w,h);
        const auto tex=Material(x,y,w,h,selected);
        if(tex)Picture(r,tex,x,y,w,h);
        else {
            const auto c=AccentColor(GlassColors[theme]);
            Surface(r,x,y,w,h,radius,{c.r,c.g,c.b,125},selected);
        }
        if(selected&&quality_render&&!Conservative()) {
            OutlineShape(r,{178,203,255,130},x-3,y-3,w+6,h+6,radius+3);
            OutlineShape(r,{237,243,255,205},x,y,w,h,radius);
        }
    }
    void GlassShell::Label(Renderer &r,const std::string &s,int x,int y,int size,int maxw,bool center,bool dark) {
        if(s.empty())return;
        // Plutonium registers only these sizes (default + main.cpp extras).
        // Snap requests down rather than rendering a missing font texture.
        constexpr int registered[]={27,30,37,45,64,112,220};
        int actual=registered[0];
        for(int candidate:registered)if(candidate<=size)actual=candidate;
        size=actual;
        const auto key=std::to_string(size)+"/"+std::to_string(maxw)+(dark?"/dark/":"/light/")+s;
        auto it=texts.find(key);
        if(it==texts.end()) {
            if(texts.size()>=160) texts.erase(texts.begin());
            auto t=pu::ui::elm::TextBlock::New(0,0,s);
            t->SetFont(pu::ui::MakeDefaultFontName(size));
            t->SetColor(dark?pu::ui::Color{24,36,57,255}:size<30?pu::ui::Color{231,238,255,235}:pu::ui::Color{255,255,255,255});
            // Fit once when caching rather than letting long titles marquee
            // into an arbitrary cropped middle. Preserve UTF-8 boundaries.
            if(maxw>0 && t->GetWidth()>maxw) {
                if(size>=45) {
                    for(int candidate:{45,37,30}) {
                        if(candidate>=size)continue;
                        t->SetFont(pu::ui::MakeDefaultFontName(candidate));
                        if(t->GetWidth()<=maxw)break;
                    }
                }
                if(t->GetWidth()>maxw) {
                    std::vector<size_t> boundaries{0};
                    for(size_t i=1;i<s.size();i++)
                        if((static_cast<unsigned char>(s[i])&0xc0)!=0x80)boundaries.push_back(i);
                    boundaries.push_back(s.size());
                    size_t lo=0,hi=boundaries.size()-1;
                    while(lo<hi) {
                        const size_t mid=(lo+hi+1)/2;
                        t->SetText(s.substr(0,boundaries[mid])+"…");
                        if(t->GetWidth()<=maxw)lo=mid;else hi=mid-1;
                    }
                    t->SetText(s.substr(0,boundaries[lo])+"…");
                    if(t->GetWidth()>maxw)t->SetClampWidth(maxw);
                }
            }
            it=texts.emplace(key,t).first;
        }
        const auto &t=it->second;
        t->OnRender(r,center?x-t->GetWidth()/2:x,y);
    }
    // Physical input silhouettes: bright controller hardware, dark legends,
    // separate action text. No hit regions or textures are allocated here.
    void GlassShell::Hint(Renderer &r,int x,int y,int w,const std::string &key,const std::string &action){
        const pu::ui::Color white{247,249,255,255},ink{35,48,73,255},muted{142,155,177,255};
        int used=0;
        auto face=[&](const std::string &legend,bool stick){
            const int cx=x+used+19,cy=y+19;
            FillCircle(r,{10,18,36,100},cx,cy+2,18);
            FillCircle(r,white,cx,cy,18);
            if(stick)OutlineCircle(r,ink,cx,cy,15);
            Label(r,legend,cx,y+3,27,34,true,true);
            used+=40;
        };
        auto shoulder=[&](const std::string &legend){
            const int width=legend.size()==2?51:38;
            FillShape(r,{10,18,36,100},x+used,y+5,width,32,8);
            FillShape(r,white,x+used,y+2,width,32,8);
            Label(r,legend,x+used+width/2,y+2,27,width-4,true,true);
            used+=width+5;
        };
        if(key=="LR"){shoulder("L");shoulder("R");}
        else if(key=="ZLZR"){shoulder("ZL");shoulder("ZR");}
        else if(key=="L"||key=="R"||key=="ZL"||key=="ZR")shoulder(key);
        else if(key=="LS"||key=="RS")face(key=="LS"?"L":"R",true);
        else if(key=="+"||key=="-"){
            const int cx=x+19,cy=y+19;
            FillShape(r,{10,18,36,100},cx-16,cy-4,32,12,3);
            if(key=="+")FillShape(r,{10,18,36,100},cx-6,cy-14,12,32,3);
            FillShape(r,white,cx-16,cy-6,32,12,3);
            if(key=="+")FillShape(r,white,cx-6,cy-16,12,32,3);
            used=40;
        }
        else if(key=="D"||key=="UD"||key=="LRD"||key=="DOWN"||key=="UP"){
            const int cx=x+20,cy=y+19;
            // Cross-shaped directional pad; only relevant arms are bright.
            FillShape(r,muted,cx-7,cy-19,14,38,3);
            FillShape(r,muted,cx-19,cy-7,38,14,3);
            if(key=="D"||key=="UD"||key=="UP")FillShape(r,white,cx-7,cy-19,14,15,3);
            if(key=="D"||key=="UD"||key=="DOWN")FillShape(r,white,cx-7,cy+4,14,15,3);
            if(key=="D"||key=="LRD"){
                FillShape(r,white,cx-19,cy-7,15,14,3);
                FillShape(r,white,cx+4,cy-7,15,14,3);
            }
            FillShape(r,ink,cx-5,cy-5,10,10,3);
            used=42;
        }else face(key,false);
        if(!action.empty()&&w>used+8)Label(r,action,x+used+6,y+3,27,w-used-6);
    }
    void GlassShell::Button(Renderer &r,int x,int y,int w,int h,const std::string &s,bool selected,std::function<void()> cb) {
        Surface(r,x,y,w,h,h/2,selected?AccentColor({151,171,234,150}):pu::ui::Color{29,32,79,62},selected);
        if(s.size()>3 && s[1]==' ' && s[2]==' ' && std::string("ABXYLR+-").find(s[0])!=std::string::npos)
            Hint(r,x+20,y+(h-38)/2,w-40,s.substr(0,1),s.substr(3));
        else Label(r,s,x+w/2,y+(h-37)/2,30,w-24,true);
        hits.push_back({x,y,w,h,cb});
    }
    pu::sdl2::TextureHandle::Ref GlassShell::SystemSymbol(const std::string &kind,bool tile){
        const auto key=std::string(tile?"Icons/":"Glyphs/")+kind;
        const auto it=system_symbols.find(key);if(it!=system_symbols.end())return it->second;
        if(Conservative()||symbol_budget==0||system_symbols.size()>=64)return {};
        --symbol_budget;
        auto t=TryFindLoadImageHandle("ui/GlassNX/"+key);
        if(!t||!t->Get())t.reset();
        system_symbols.emplace(key,t);return t;
    }
    void GlassShell::Glyph(Renderer &r,const std::string &kind,int x,int y,int size) {
        if(auto t=SystemSymbol(kind,false)){Picture(r,t,x,y,size,size);return;}
        const pu::ui::Color white{246,249,255,255};
        auto arc=[&](float cx,float cy,float rad,float start,float end){
            auto rr=pu::ui::render::GetMainRenderer();
            SDL_SetRenderDrawColor(rr,246,249,255,255);
            for(int j=0;j<16;j++){
                const float a=(start+(end-start)*j/16.f)*3.14159265f/180.f;
                const float b=(start+(end-start)*(j+1)/16.f)*3.14159265f/180.f;
                for(int k=-1;k<=1;k++)SDL_RenderDrawLine(rr,x+int((cx+rad*cosf(a))*size/24)+k,y+int((cy+rad*sinf(a))*size/24),x+int((cx+rad*cosf(b))*size/24)+k,y+int((cy+rad*sinf(b))*size/24));
            }
        };
        auto line=[&](int a,int b,int c,int d) {
            auto rr=pu::ui::render::GetMainRenderer();
            SDL_SetRenderDrawColor(rr,246,249,255,255);
            for(int i=-1;i<=1;i++)SDL_RenderDrawLine(rr,x+a*size/24+i,y+b*size/24,x+c*size/24+i,y+d*size/24);
        };
        auto box=[&](int a,int b,int w,int h){OutlineShape(r,white,x+a*size/24,y+b*size/24,w*size/24,h*size/24,std::max(2,size/10));};
        auto dot=[&](int a,int b,int rad){FillCircle(r,white,x+a*size/24,y+b*size/24,std::max(2,rad*size/24));};
        if(kind=="home"){line(2,11,12,2);line(12,2,22,11);box(5,10,14,12);line(12,16,12,22);}
        else if(kind=="games"){box(2,5,20,14);line(7,9,7,15);line(4,12,10,12);dot(16,10,1);dot(19,13,1);dot(13,13,1);dot(16,16,1);}
        else if(kind=="apps"){for(int a:{3,13})for(int b:{3,13})FillShape(r,{246,249,255,235},x+a*size/24,y+b*size/24,8*size/24,8*size/24,std::max(2,size/10));}
        else if(kind=="settings"){OutlineCircle(r,white,x+size/2,y+size/2,size/4);for(int i=0;i<8;i++){float a=i*3.14159265f/4;line(12+int(7*cosf(a)),12+int(7*sinf(a)),12+int(11*cosf(a)),12+int(11*sinf(a)));}OutlineCircle(r,white,x+size/2,y+size/2,std::max(2,size/9));}
        else if(kind=="wifi"){arc(12,19,15,225,315);arc(12,19,10,225,315);arc(12,19,5,225,315);dot(12,20,1);}
        else if(kind=="bluetooth"){line(12,2,12,22);line(12,2,19,8);line(19,8,5,19);line(5,5,19,16);line(19,16,12,22);}
        else if(kind=="sun"){OutlineCircle(r,white,x+size/2,y+size/2,size/5);for(int i=0;i<8;i++){float a=i*3.14159265f/4;line(12+int(7*cosf(a)),12+int(7*sinf(a)),12+int(11*cosf(a)),12+int(11*sinf(a)));}}
        else if(kind=="volume"){box(2,9,5,6);line(7,9,13,4);line(13,4,13,20);line(13,20,7,15);arc(13,12,5,-50,50);arc(13,12,9,-50,50);}
        else if(kind=="lock"){box(5,10,14,12);arc(12,8,4,180,360);line(8,8,8,10);line(16,8,16,10);dot(12,16,1);}
        else if(kind=="power"){arc(12,13,9,-53,233);line(12,1,12,12);}
        else if(kind=="bell"){arc(12,10,6,180,360);line(6,10,6,15);line(18,10,18,15);line(6,15,3,19);line(18,15,21,19);line(3,19,21,19);arc(12,19,3,0,180);}
        else if(kind=="moon"){arc(12,12,10,38,280);arc(17,7,8,85,205);}
        else if(kind=="album"){box(2,3,20,18);line(3,19,10,10);line(10,10,15,16);line(15,16,19,11);dot(17,7,2);}
        else if(kind=="battery"){box(2,6,18,12);r->RenderRectangleFill(white,x+size*20/24,y+size*10/24,size*2/24,size*4/24);}
        else if(kind=="storage"){box(3,5,18,14);line(5,14,19,14);dot(17,17,1);}
        else if(kind=="clock"){OutlineCircle(r,white,x+size/2,y+size/2,size*2/5);line(12,5,12,12);line(12,12,17,15);}
        else if(kind=="star"){for(int i=0;i<10;i++){float a=(-90+i*36)*3.14159265f/180,b=(-90+(i+1)*36)*3.14159265f/180;float ra=i%2?4.5f:10.f,rb=i%2?10.f:4.5f;line(12+int(ra*cosf(a)),12+int(ra*sinf(a)),12+int(rb*cosf(b)),12+int(rb*sinf(b)));}}
        else if(kind=="profile"){OutlineCircle(r,white,x+size/2,y+size*7/24,size*4/24);arc(12,22,8,180,360);}
        else if(kind=="browser"){OutlineCircle(r,white,x+size/2,y+size/2,size*10/24);line(8,16,15,6);line(15,6,16,15);line(16,15,8,16);dot(12,12,1);}
        else if(kind=="palette"){arc(12,12,10,30,330);dot(7,8,2);dot(12,5,2);dot(17,8,2);dot(7,15,2);arc(17,17,4,180,360);}
        else if(kind=="amiibo"){arc(12,12,9,10,160);arc(12,12,9,190,340);dot(12,12,3);dot(12,2,1);dot(12,22,1);}
        else if(kind=="mii"){OutlineCircle(r,white,x+size/2,y+size/2,size*10/24);dot(8,9,1);dot(16,9,1);arc(12,13,5,15,165);}
        else if(kind=="folder"){box(2,7,20,14);line(3,7,3,4);line(3,4,10,4);line(10,4,13,7);line(5,11,19,11);}
        else if(kind=="search"){OutlineCircle(r,white,x+size*9/24,y+size*9/24,size*7/24);line(14,14,22,22);}
        else {box(3,3,18,18);dot(12,12,2);}
    }
    void GlassShell::IconButton(Renderer &r,int x,int y,int w,int h,const std::string &kind,const std::string &label,bool selected,std::function<void()> cb) {
        Card(r,x,y,w,h,selected);
        const int sz=std::min(35,h/2);
        Glyph(r,kind,x+15,y+(h-sz)/2,sz);
        Label(r,label,x+sz+26,y+(h-37)/2,30,w-sz-40);
        hits.push_back({x,y,w,h,cb});
    }
    void GlassShell::Segment(Renderer &r,int x,int y,int w,int h,const std::string &kind,const std::string &label,bool selected,std::function<void()> cb) {
        if(selected) {
            FillShape(r,AccentColor({171,185,241,120}),x,y,w,h,h/2);
            OutlineShape(r,{218,229,255,135},x,y,w,h,h/2);
        }
        Glyph(r,kind,x+13,y+(h-32)/2,32);
        Label(r,label,x+54,y+(h-37)/2,30,w-59);
        hits.push_back({x,y,w,h,cb});
    }
    void GlassShell::RoundedArt(Renderer &r,const pu::sdl2::TextureHandle::Ref &t,int x,int y,int w,int h,int radius) {
        if(!t || !t->Get()||w<=0||h<=0)return;
        int tw=0,th=0;
        if(SDL_QueryTexture(t->Get(),nullptr,nullptr,&tw,&th)!=0 || tw<=0 || th<=0)return;
        float uw=1.f,vh=1.f;
        if(float(tw)/th>float(w)/h)uw=float(w)*th/(float(h)*tw);
        else vh=float(h)*tw/(float(w)*th);
        const float u0=(1-uw)*.5f,v0=(1-vh)*.5f;
        const float rad=float(std::clamp(radius,0,std::min(w,h)/2));
        auto rr=pu::ui::render::GetMainRenderer();
        if(quality_render&&!Conservative()&&geometry_supported){
            SDL_Vertex vertices[33]={};
            int inds[96]={};
            auto vertex=[&](float px,float py){return SDL_Vertex{{x+px,y+py},{255,255,255,255},{u0+uw*px/w,v0+vh*py/h}};};
            vertices[0]=vertex(w*.5f,h*.5f);
            const float cx[]={w-rad,w-rad,rad,rad},cy[]={rad,h-rad,h-rad,rad};
            static const auto directions=[]{
                std::array<SDL_FPoint,32> points{};
                for(int c=0;c<4;++c)for(int i=0;i<8;++i){
                    const float a=(-90.f+c*90.f+i*90.f/7.f)*3.1415926535f/180.f;
                    points[c*8+i]={cosf(a),sinf(a)};
                }
                return points;
            }();
            for(int i=0;i<32;++i)
                vertices[1+i]=vertex(cx[i/8]+rad*directions[i].x,cy[i/8]+rad*directions[i].y);
            for(int i=0;i<32;i++){inds[i*3]=0;inds[i*3+1]=1+i;inds[i*3+2]=1+(i+1)%32;}
            if(SDL_RenderGeometry(rr,t->Get(),vertices,33,inds,96)==0)return;
            geometry_supported=false;UL_LOG_WARN("GlassNX: rounded geometry unavailable; using compatibility path");
        }
        // Some Switch SDL backends do not implement textured geometry.
        // Clip using horizontal texture bands instead of falling back to square art.
        const int corner=int(rad);
        auto band=[&](int y0,int y1,int inset) {
            if(y1<=y0||w<=2*inset)return;
            const int sx0=std::clamp(int((u0+uw*float(inset)/w)*tw),0,tw-1);
            const int sx1=std::clamp(int(std::ceil((u0+uw*float(w-inset)/w)*tw)),sx0+1,tw);
            const int sy0=std::clamp(int((v0+vh*float(y0)/h)*th),0,th-1);
            const int sy1=std::clamp(int(std::ceil((v0+vh*float(y1)/h)*th)),sy0+1,th);
            SDL_Rect src{sx0,sy0,sx1-sx0,sy1-sy0};
            SDL_Rect dst{x+inset,y+y0,w-2*inset,y1-y0};
            SDL_RenderCopy(rr,t->Get(),&src,&dst);
        };
        ul::glassnx::RoundedBands(h,corner,band);
        (void)r;
    }
    void GlassShell::Tile(Renderer &r,u32 index,int x,int y,int w,int h,bool selected) {
        const bool utility=page==Page::Apps&&!IsGameEntry(index);
        const bool animated=quality_render&&motion&&!Conservative();
        const float emphasis=selected?(animated?std::clamp(focus_lift,0.f,1.f):1.f):0.f;
        if(selected){
            FillShape(r,AccentColor({146,168,228,static_cast<u8>(72+36*emphasis)}),x,y,w,h,32);
            OutlineShape(r,{226,239,255,150},x,y,w,h,32);
        }else if(!utility&&!Conservative())FillShape(r,{22,31,60,44},x,y,w,h,30);
        auto &e=entries->GetEntries().at(index);
        const char *system_glyph=nullptr;
        pu::ui::Color accent{99,125,195,255};
        if(e.Is<EntryType::SpecialEntryMiiEdit>()){system_glyph="mii";accent={154,109,181,255};}
        else if(e.Is<EntryType::SpecialEntryWebBrowser>()){system_glyph="browser";accent={67,146,195,255};}
        else if(e.Is<EntryType::SpecialEntryUserPage>()){system_glyph="profile";accent={111,139,216,255};}
        else if(e.Is<EntryType::SpecialEntrySettings>()){system_glyph="settings";accent={98,114,153,255};}
        else if(e.Is<EntryType::SpecialEntryThemes>()){system_glyph="palette";accent={186,112,164,255};}
        else if(e.Is<EntryType::SpecialEntryControllers>()){system_glyph="games";accent={77,154,174,255};}
        else if(e.Is<EntryType::SpecialEntryAlbum>()){system_glyph="album";accent={91,146,210,255};}
        else if(e.Is<EntryType::SpecialEntryAmiibo>()){system_glyph="amiibo";accent={153,117,207,255};}
        else if(e.Is<EntryType::Folder>()){system_glyph="folder";accent={99,147,220,255};}
        auto icon=e.Is<EntryType::Application>()?CustomIcon(e.app_info.app_id):pu::sdl2::TextureHandle::Ref{};
        if(!icon&&!system_glyph)icon=entries->GlassIcon(index,icon_budget);
        if(!icon && e.Is<EntryType::Application>()) icon=GetDefaultApplicationIconTexture();
        const auto layout=ul::glassnx::LayoutFrontendTile(w,h,utility,emphasis);
        const int side=layout.side,ix=x+layout.x,iy=y+layout.y,rounding=layout.radius;
        if(animated)FillShape(r,{15,20,45,92},ix,iy+5,side,side,rounding);
        if(system_glyph){
            if(auto t=SystemSymbol(system_glyph,true))RoundedArt(r,t,ix,iy,side,side,rounding);
            else {
            Surface(r,ix,iy,side,side,rounding,{accent.r,accent.g,accent.b,180},selected);
            FillShape(r,{229,239,255,32},ix+9,iy+9,side-18,side-18,rounding-4);
            FillCircle(r,{22,35,72,70},ix+side/2,iy+side/2,side*33/100);
            OutlineCircle(r,{232,244,255,90},ix+side/2,iy+side/2,side*33/100);
            const int glyph=side*48/100;
            Glyph(r,system_glyph,ix+(side-glyph)/2,iy+(side-glyph)/2,glyph);
            }
        } else if(icon)RoundedArt(r,icon,ix,iy,side,side,rounding);
        else {Card(r,ix,iy,side,side);Glyph(r,"apps",x+w/2-34,y+h/2-55,68);}
        if(utility){
            OutlineCircle(r,{231,244,255,140},ix+side/2,iy+side/2,side/2-1);
            if(animated)OutlineCircle(r,{216,235,255,65},ix+side/2,iy+side/2,side/2-5);
        }
        if(selected)OutlineShape(r,{224,236,255,235},ix-3,iy-3,side+6,side+6,rounding+3);
        const auto name=DisplayName(index);
        if(selected)FillShape(r,{18,29,55,115},x+9,y+layout.label_y-2,w-18,37,17);
        Label(r,name,x+w/2,y+layout.label_y,27,layout.label_width,true);
        if(e.Is<EntryType::Application>() && Favorite(e.app_info.app_id)) {
            FillCircle(r,{50,49,98,220},x+w-30,y+30,23);
            Label(r,"★",x+w-30,y+11,27,0,true);
        }
        hits.push_back({x,y,w,h,[this,index](){
            const bool from_dock=dock_focus>=0;
            dock_focus=-1;
            const auto list=List();const auto it=std::find(list.begin(),list.end(),index);
            if(it==list.end())return;
            const int next=static_cast<int>(it-list.begin());
            if(next!=focus||from_dock){focus=next;return;}
            OpenEntry(index);
        }});
    }
    void GlassShell::ToggleRadio(bool wifi) {
        bool &value=wifi?g_GlobalSettings.wireless_lan_enabled:g_GlobalSettings.bluetooth_enabled;
        const bool next=!value;
        const auto rc=wifi?setsysSetWirelessLanEnableFlag(next):setsysSetBluetoothEnableFlag(next);
        if(R_SUCCEEDED(rc)) {value=next;g_MenuApplication->ShowNotification(std::string(wifi?"Wi-Fi ":"Bluetooth ")+(next?"enabled":"disabled"));}
        else g_MenuApplication->ShowNotification("Unable to change system setting");
    }
    void GlassShell::ReadStatus(){
        const auto now=std::chrono::steady_clock::now();
        if(now<next_status)return;
        next_status=now+std::chrono::seconds(1);
        battery_pct=std::clamp(int(os::GetBatteryLevel()),0,100);
        battery_text=std::to_string(battery_pct)+"%";clock_text=Clock(clock_12h);
        g_MenuApplication->CheckBatteryNotification(battery_pct,os::IsConsoleCharging());
    }
    void GlassShell::OpenControlCenter(){
        CloseHub();CloseFiles();CloseGallery();keyboard_open=false;close_sheet=false;drag_slider=-1;
        if(page==Page::Control)RefreshClocks();else SetPage(Page::Control);hits.clear();touched=true;
    }
    void GlassShell::RefreshClocks(){
        clock_available=false;clock_enabled=false;clock_title=0;clock_profile=0;clock_soc=0;
        clock_actual={};clock_configured={};clock_override={};
        clock_error="sys-clk unavailable (API v4 required)";
        if(safe_mode){clock_error="Clock controls disabled in Safe Mode";return;}
        ul::glassnx::ClockClient client;
        if(!client.Open())return;
        ul::glassnx::ClockContext context{};
        if(!client.Read(context)){clock_error="Could not read sys-clk context";return;}
        clock_available=true;clock_enabled=context.enabled!=0;clock_profile=context.profile;clock_soc=context.temps[0];
        clock_title=g_GlobalSettings.system_status.suspended_app_id?g_GlobalSettings.system_status.suspended_app_id:context.applicationId;
        for(int i=0;i<3;i++){clock_actual[i]=context.realFreqs[i];clock_override[i]=context.overrideFreqs[i];}
        ul::glassnx::ClockProfiles profiles{};
        if(!clock_title||!client.GetProfiles(clock_title,profiles)){clock_error="Title profile unavailable";return;}
        for(int i=0;i<3;i++)clock_configured[i]=profiles.mhz[clock_profile][i];
        clock_error=clock_enabled?"":"Enable sys-clk using its manager first";
    }
    void GlassShell::OpenClockPanel(){
        RefreshClocks();hub_mode=14;hub_focus=0;hits.clear();touched=true;
    }
    void GlassShell::ApplyClockPreset(int preset){
        if(safe_mode||!clock_available||!clock_enabled||!clock_title||preset<0||preset>2)return;
        if(preset&&(clock_soc<10000||clock_soc>=65000)){g_MenuApplication->ShowNotification("Boost blocked: temperature unavailable or too high");return;}
        if(preset&&os::GetBatteryLevel()<20){g_MenuApplication->ShowNotification("Boost blocked: battery below 20%");return;}
        const auto title=clock_title;const auto profile=clock_profile;
        if(g_MenuApplication->DisplayDialog("Apply clock profile?",preset==0?"Clear this title's current profile settings.":"Higher clocks increase power use and heat. Keep cooling unobstructed. This changes only the selected title and power profile.",{"Apply","Cancel"},true)!=0)return;
        ul::glassnx::ClockClient client;ul::glassnx::ClockContext current{};ul::glassnx::ClockProfiles profiles{};
        if(!client.Open()||!client.Read(current)||!current.enabled||current.profile!=profile||
           (g_GlobalSettings.system_status.suspended_app_id?g_GlobalSettings.system_status.suspended_app_id:current.applicationId)!=title||
           !client.GetProfiles(title,profiles)){g_MenuApplication->ShowNotification("Clock context changed; refresh and retry");return;}
        if(preset&&(current.temps[0]<10000||current.temps[0]>=65000||os::GetBatteryLevel()<20)){g_MenuApplication->ShowNotification("Boost blocked by battery or temperature");return;}
        if(preset&&std::any_of(std::begin(current.overrideFreqs),std::end(current.overrideFreqs),[](u32 hz){return hz!=0;})){g_MenuApplication->ShowNotification("Clear external global overrides in sys-clk first");return;}
        const auto &values=ul::glassnx::ClockPresets[preset];
        for(int i=0;i<3;++i)if(values[i]&&!client.Supports(i,values[i]*1000000U)){g_MenuApplication->ShowNotification("Preset frequency not supported by this sys-clk build");return;}
        for(int i=0;i<3;++i)profiles.mhz[profile][i]=values[i];
        if(!client.SetProfiles(title,profiles)){g_MenuApplication->ShowNotification("sys-clk rejected the profile");return;}
        g_MenuApplication->ShowNotification(preset?"Title clock profile saved":"Title clock profile cleared");
        RefreshClocks();
    }
    void GlassShell::RenderClockPanel(Renderer &r){
        r->RenderRectangleFill({15,23,38,255},0,0,1920,1080);
        Label(r,"Performance",100,80,64,1200);Button(r,1500,90,310,80,"B  Back",false,[this](){CloseHub();});
        const char *profiles[]={"Handheld","Charging","USB charging","Official charger","Docked"};
        char title[40]{};snprintf(title,sizeof(title),"%016llx",static_cast<unsigned long long>(clock_title));
        Label(r,clock_available?std::string("Profile target ")+title+"  /  "+profiles[clock_profile]:"sys-clk not connected",100,174,30,1700);
        const char *modules[]={"CPU","GPU","Memory"};
        for(int i=0;i<3;++i){
            const int x=100+i*580;
            FillShape(r,{29,42,61,255},x,250,550,250,28);
            Label(r,modules[i],x+25,272,40,500);
            Label(r,clock_actual[i]?std::to_string(clock_actual[i]/1000000)+" MHz":"Unavailable",x+25,335,54,500);
            Label(r,clock_configured[i]?"Profile: "+std::to_string(clock_configured[i])+" MHz":"Profile: default / fallback",x+25,420,27,500);
            if(clock_override[i])Label(r,"External override active",x+25,457,27,500);
        }
        const char *names[]={"Clear profile","Balanced","Performance"};
        const char *details[]={"Use sys-clk defaults / fallback","1122 CPU / 384 GPU / 1600 MEM","1224 CPU / 460 GPU / 1600 MEM"};
        for(int i=0;i<3;++i){
            const int x=100+i*580;
            FillShape(r,hub_focus==i?AccentColor({52,79,113,255}):pu::ui::Color{29,42,61,255},x,550,550,155,25);
            if(hub_focus==i)OutlineShape(r,{225,239,255,235},x,550,550,155,25);
            Label(r,names[i],x+25,572,40,500);Label(r,details[i],x+25,635,27,500);
            hits.push_back({x,550,550,155,[this,i](){hub_focus=i;ApplyClockPreset(i);}});
        }
        Label(r,clock_soc?"SoC temperature: "+std::to_string(clock_soc/1000)+" C":"SoC temperature unavailable",100,750,35,1600);
        Label(r,clock_error.empty()?"Changes affect this title and power profile only.":clock_error,100,820,32,1700);
        Label(r,"Readouts are system-wide; sys-clk may cap clocks. Y refreshes.",100,875,27,1700);
        Hint(r,100,980,230,"A","Apply");Hint(r,350,980,230,"B","Back");Hint(r,600,980,260,"Y","Refresh");
    }
    void GlassShell::ReadMetrics() {
        const auto now=std::chrono::steady_clock::now();
        if(now<next_metrics||Conservative())return;
        next_metrics=now+std::chrono::seconds(page==Page::Control?8:30);
        brightness=volume=-1;temperature=-1;free_bytes=total_bytes=-1;
        if(R_SUCCEEDED(lblInitialize())) {
            float v=0;if(R_SUCCEEDED(lblGetCurrentBrightnessSetting(&v)) && std::isfinite(v))brightness=std::clamp(v,0.f,1.f);
            lblExit();
        }
        if(R_SUCCEEDED(audctlInitialize())) {
            float v=0;if(R_SUCCEEDED(audctlGetSystemOutputMasterVolume(&v)) && std::isfinite(v))volume=std::clamp(v,0.f,1.f);
            audctlExit();
        }
        if(R_SUCCEEDED(tsInitialize())) {
            if(hosversionAtLeast(10,0,0)) {
                TsSession session{};
                if(R_SUCCEEDED(tsOpenSession(&session,TsDeviceCode_LocationExternal))) {
                    float v=0;if(R_SUCCEEDED(tsSessionGetTemperature(&session,&v))&&std::isfinite(v)&&v>=0&&v<=120)temperature=int(v+.5f);
                    tsSessionClose(&session);
                }
            }
            if(temperature<0){s32 v=0;if(R_SUCCEEDED(tsGetTemperature(TsLocation_External,&v)) && v>=0 && v<=120)temperature=v;}
            tsExit();
        }
        struct statvfs sv{};
        if(statvfs("sdmc:/",&sv)==0 && sv.f_frsize>0 && sv.f_blocks>0) {
            free_bytes=static_cast<s64>(sv.f_bavail)*sv.f_frsize;
            total_bytes=static_cast<s64>(sv.f_blocks)*sv.f_frsize;
        }
        if(total_bytes<=0 || free_bytes<0) {
            FsFileSystem sd{};
            if(R_SUCCEEDED(fsOpenSdCardFileSystem(&sd))) {
                s64 v=0;if(R_SUCCEEDED(fsFsGetFreeSpace(&sd,"/",&v))&&v>=0)free_bytes=v;
                if(R_SUCCEEDED(fsFsGetTotalSpace(&sd,"/",&v))&&v>0)total_bytes=v;
                fsFsClose(&sd);
            }
        }
        if(total_bytes<=0 || free_bytes<0 || free_bytes>total_bytes)free_bytes=total_bytes=-1;
    }
    void GlassShell::AdjustSlider(bool display,float target) {
        // Keep the screen readable; never request a completely black display.
        target=std::clamp(target,display?.10f:0.f,1.f);
        bool ok=false;
        if(display) {
            if(brightness<0)return;
            if(R_SUCCEEDED(lblInitialize())) {
                if(R_SUCCEEDED(lblSetCurrentBrightnessSetting(target)))ok=R_SUCCEEDED(lblApplyCurrentBrightnessSettingToBacklight());
                lblExit();
            }
            if(ok)brightness=target;
        } else {
            if(volume<0)return;
            if(R_SUCCEEDED(audctlInitialize())) {
                ok=R_SUCCEEDED(audctlSetSystemOutputMasterVolume(target));audctlExit();
            }
            if(ok)volume=target;
        }
        if(!ok)g_MenuApplication->ShowNotification("Control is unavailable");
        next_metrics=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    }
    void GlassShell::Slider(Renderer &r,int x,int y,int w,int h,const std::string &name,float value,bool selected) {
        Card(r,x,y,w,h,selected);
        Label(r,name,x+w/2,y+22,30,w-18,true);
        Label(r,value<0?"N/A":std::to_string(int(value*100+.5f))+"%",x+w/2,y+70,30,0,true);
        const int left=x+46,top=y+115,width=w-92,height=h-166;
        const int track_radius=std::max(1,std::min(width,height)/2-2);
        FillShape(r,{15,24,52,170},left,top,width,height,track_radius);
        r->RenderRectangleFill({15,24,52,255},left,top+track_radius,width,height-2*track_radius);
        OutlineShape(r,{217,232,255,80},left,top,width,height,track_radius);
        if(value>=0) {
            const int amount=int(height*std::clamp(value,0.f,1.f));
            if(amount>0){
                const int fw=width-6,fx=left+3,fy=top+height-amount;
                const auto fill=name=="Brightness"?pu::ui::Color{250,236,196,255}:pu::ui::Color{212,229,255,255};
                const int radius=std::min(fw/2-2,amount/2-1);
                // SDL_gfx can omit the stem at an exact half-width radius.
                if(radius>1){
                    FillShape(r,fill,fx,fy,fw,amount,radius);
                    if(amount>2*radius)r->RenderRectangleFill(fill,fx,fy+radius,fw,amount-2*radius);
                }else r->RenderRectangleFill(fill,fx,fy,fw,amount);
                if(amount>24)OutlineShape(r,{255,255,255,120},fx+2,fy+2,fw-4,amount-4,std::max(1,radius-2));
            }
        }
        Glyph(r,name=="Brightness"?"sun":"volume",x+w/2-22,y+h-44,44);
    }
    std::vector<GlassShell::Choice> GlassShell::Choices() {
        std::vector<Choice> c;
        if(page==Page::Settings) {
            if(setting_section!=0) {
                auto row=[&](const std::string &name,const std::string &detail,std::function<void()> action){
                    c.push_back({466,300+int(c.size())*116,1360,98,name,detail,action});
                };
                auto noop=[](){};
                switch(setting_section) {
                    case 1:
                        row("Console firmware",g_GlobalSettings.fw_version.display_version,noop);
                        row("Atmosphere",g_GlobalSettings.ams_version.Format(),noop);
                        row("Environment",g_GlobalSettings.ams_is_emummc?"emuMMC":"sysMMC",noop);
                        row("Advanced system options","Full settings",[](){ShowSettingsMenu();});break;
                    case 2:
                        row("Controllers","Connect, update or remap",[](){ShowController();});
                        row("Touchscreen","Tap items to navigate",noop);
                        row("Controller navigation","L/R pages, ZL/ZR Control Center",noop);
                        row("Dock center shortcut",std::string(DockShortcutNames[dock_shortcut])+"  ·  A to change",[this](){CycleDockShortcut();});
                        row("Rendering profile",quality_render?"Quality (effects enabled)":"Performance (recommended)",[this](){ToggleRenderProfile();});
                        row("Prism system sounds",system_sounds?"On":"Off",[this](){ToggleSystemSounds();});break;
                    case 3:
                        row("Wi-Fi",g_GlobalSettings.wireless_lan_enabled?"On":"Off",[this](){ToggleRadio(true);});
                        row("Bluetooth",g_GlobalSettings.bluetooth_enabled?"On":"Off",[this](){ToggleRadio(false);});
                        row("Internet settings","Connection setup",[](){ShowNetConnect();});
                        row("Advanced network options","Full settings",[](){ShowSettingsMenu();});break;
                    case 4:
                        row("Power center","Sleep, restart, shutdown",[this](){OpenPowerSheet();});
                        row("Control Center","Display and sound",[this](){SetPage(Page::Control);});
                        row("Lock screen","Lock now",[](){g_MenuApplication->LoadMenu(MenuType::Lockscreen);});
                        row("Lock screen previews",hide_lockscreen_previews?"Hidden":"Visible",[this](){
                            if(ul::glassnx::SetHideLockscreenPreviews(!hide_lockscreen_previews))hide_lockscreen_previews=!hide_lockscreen_previews;
                            else g_MenuApplication->ShowNotification("Could not save lock screen preference");
                        });break;
                    case 5:
                        row("System memory",StorageSummary(internal_total,internal_free),[this](){OpenStorageSoftware(false);});
                        row("microSD card",StorageSummary(total_bytes,free_bytes),[this](){OpenStorageSoftware(true);});
                        row("Refresh storage","Refresh both drives",[this](){next_metrics={};ReadMetrics();ReadInternalStorage();});
                        row("GlassNX Files","Browse SD card (read only)",[this](){OpenFiles();});break;
                    case 6:
                        row("App Library","Browse installed homebrew",[this](){SetPage(Page::Apps);});
                        row("Manage entries","Folders and shortcuts",legacy);
                        row("Installed themes","Theme manager",[](){ShowThemesMenu();});
                        row("Artwork & Discord","Optional integrations",[](){
                            g_MenuApplication->DisplayDialog("GlassNX integrations","SteamGridDB: select a game, press right stick, choose Change artwork. Enter your API key once.\nDiscord: optional external presence companion; not connected in this version.",{"OK"},true);
                        });
                        row("Export title list","For artwork imports",[this](){
                            auto fp=fopen("sdmc:/glassnx/titles.tsv.tmp","wb");
                            if(!fp){g_MenuApplication->ShowNotification("Could not export title list");return;}
                            bool ok=true;
                            for(auto &e:entries->GetEntries())if(e.Is<EntryType::Application>()){
                                auto name=EntryName(e);for(auto &ch:name)if(ch=='\t'||ch=='\n'||ch=='\r')ch=' ';
                                if(fprintf(fp,"%016llx\t%s\n",static_cast<unsigned long long>(e.app_info.app_id),name.c_str())<0)ok=false;
                            }
                            if(fclose(fp)!=0)ok=false;
                            if(ok&&rename("sdmc:/glassnx/titles.tsv.tmp","sdmc:/glassnx/titles.tsv")==0)
                                g_MenuApplication->ShowNotification("Exported current folder to /glassnx/titles.tsv");
                            else {remove("sdmc:/glassnx/titles.tsv.tmp");g_MenuApplication->ShowNotification("Title export failed");}
                        });break;
                    case 7:
                        row("GlassNX",std::string("Version ")+ul::glassnx::Version,[](){ShowAboutDialog();});
                        row("Update Center","Check GitHub releases",[](){ShowUpdateCenter();});
                        row("Safe rendering",safe_mode?"Enabled":"Disabled",[this](){ToggleSafeMode();});
                        row("Enhanced GPU glass",enhanced_glass?(quality_render?"Enabled (experimental)":"Inactive in Performance"):"Disabled",[this](){ToggleEnhancedGlass();});
                        row("Performance overlay",diagnostics?"Enabled":"Disabled",[this](){diagnostics=!diagnostics;frame_tick={};display_fps=display_max=0;});
                        row("Recovery","Legacy interface",legacy);break;
                }
                return c;
            }
            c={{466,480,1360,90,"Glass transparency",std::to_string(glass)+"%",[this](){glass=glass>=85?35:glass+10;ClearMaterials();SavePreferences();}},
               {466,580,1360,90,"Blur strength",std::to_string(blur)+"%",[this](){blur=blur>=100?0:std::min(100,blur+20);ClearMaterials();SavePreferences();}},
               {466,680,1360,90,"UI Motion",motion?"On":"Off",[this](){motion=!motion;SavePreferences();}},
               {466,780,650,90,"Lock screen","Open now",[](){g_MenuApplication->LoadMenu(MenuType::Lockscreen);}},
               {1136,780,690,90,"System settings","Native controls",[](){ShowSettingsMenu();}},
               {466,880,650,90,"Theme Studio",std::string(AccentNames[accent_index])+" accent",[this](){OpenThemeStudio();}},
               {1136,880,690,90,"Recovery","Legacy menu",legacy}};
        } else if(page==Page::Control) {
            c={{780,255,240,475,"Brightness","",[this](){AdjustSlider(true,brightness>=.95f?.10f:brightness+.10f);}},
               {1040,255,240,475,"Volume","",[this](){AdjustSlider(false,volume>=.95f?0.f:volume+.10f);}},
               {100,270,195,190,"Wi-Fi",g_GlobalSettings.wireless_lan_enabled?"On":"Off",[this](){ToggleRadio(true);}},
               {320,270,195,190,"Bluetooth",g_GlobalSettings.bluetooth_enabled?"On":"Off",[this](){ToggleRadio(false);}},
               {540,270,195,190,"Controllers","",[](){ShowController();}},
               {100,485,195,190,"Power","",[this](){OpenPowerSheet();}},
               {320,485,195,190,"Quiet",g_MenuApplication->IsQuietMode()?"On":"Off",[](){g_MenuApplication->SetQuietMode(!g_MenuApplication->IsQuietMode());}},
               {540,485,195,190,"Lock","",[](){g_MenuApplication->LoadMenu(MenuType::Lockscreen);}},
               {100,770,635,175,"Notifications","Recent alerts",[this](){SetPage(Page::Notifications);}},
               {1310,630,510,100,"System settings","",[](){ShowSettingsMenu();}},
               {1310,480,510,125,"Performance",clock_available?"CPU / GPU / Memory":"Connect sys-clk",[this](){OpenClockPanel();}},
               {1310,255,510,205,"Now playing","",[this](){ToggleMiniMusic();}}};
        } else if(page==Page::Notifications) {
            c={{430,905,510,90,"Clear alerts","",[this](){
                   hub_mode=4;hub_focus=0;hub_id=0;hits.clear();touched=true;
               }},
               {980,905,510,90,"Back","",[this](){Back();}}};
        }
        return c;
    }
    void GlassShell::Move(int amount) {
        int count=0;
        if(page==Page::Home || page==Page::Library || page==Page::Apps)count=static_cast<int>(List().size());
        else count=static_cast<int>(Choices().size());
        if(count==0){focus=0;offset=0;return;}
        focus=std::clamp(focus+amount,0,count-1);
        const int cap=page==Page::Home?5:page==Page::Library?10:12;
        if(focus<offset)offset=(focus/cap)*cap;
        if(focus>=offset+cap)offset=(focus/cap)*cap;
    }
    void GlassShell::Activate() {
        if(page==Page::Home || page==Page::Library || page==Page::Apps) {
            auto list=List();
            if(focus>=0 && focus<static_cast<int>(list.size()))OpenEntry(list[focus]);
        } else {
            auto choices=Choices();
            if(focus>=0 && focus<static_cast<int>(choices.size()))choices[focus].action();
        }
    }
    void GlassShell::HandleInput(u64 down,pu::ui::TouchPoint touch) {
        if(hub_mode==1&&(down||!touch.IsEmpty()))ResetTrailer(false);
        if(hub_mode!=13){if(down&(HidNpadButton_A|HidNpadButton_B))PlayPrismSound(1);
        else if(down&(HidNpadButton_Up|HidNpadButton_Down|HidNpadButton_Left|HidNpadButton_Right|HidNpadButton_L|HidNpadButton_R))PlayPrismSound(0);}
        if(files_open){FilesInput(down,touch);return;}
        if(gallery.active){GalleryInput(down,touch);return;}
        if(hub_mode){HubInput(down,touch);return;}
        if(close_sheet){CloseSheetInput(down,touch);return;}
        if(keyboard_open){KeyboardInput(down,touch);return;}
        if(touch.IsEmpty()) {
            touched=false;drag_slider=-1;
        } else if(touched && drag_slider>=0 && page==Page::Control) {
            const auto now=std::chrono::steady_clock::now();
            if(now-slider_tick>=std::chrono::milliseconds(200)) {
                slider_tick=now;
                const float value=std::clamp(float(679-touch.y)/309.f,0.f,1.f);
                if(std::abs(value-(drag_slider==0?brightness:volume))>.025f)AdjustSlider(drag_slider==0,value);
            }
            return;
        } else if(!touched) {
            touched=true;
            if(page==Page::Settings && setting_section==0) {
                if(touch.HitsRegion(1216,480,530,90)){glass=std::clamp(int((touch.x-1216)*100/530),35,85);ClearMaterials();SavePreferences();return;}
                if(touch.HitsRegion(1216,580,530,90)){blur=std::clamp(int((touch.x-1216)*100/530),0,100);ClearMaterials();SavePreferences();return;}
            }
            if(page==Page::Control) {
                if(touch.HitsRegion(780,255,240,475)){focus=0;drag_slider=0;slider_tick=std::chrono::steady_clock::now();AdjustSlider(true,float(679-touch.y)/309.f);return;}
                if(touch.HitsRegion(1040,255,240,475)){focus=1;drag_slider=1;slider_tick=std::chrono::steady_clock::now();AdjustSlider(false,float(679-touch.y)/309.f);return;}
            }
            for(const auto &hit:hits)if(touch.HitsRegion(hit.x,hit.y,hit.w,hit.h)) {auto action=hit.action;action();return;}
        }
        if(down&HidNpadButton_Minus){StopAudioForTransition();legacy();return;}
        if(down&(HidNpadButton_ZL|HidNpadButton_ZR)){if(page==Page::Control)Back();else SetPage(Page::Control);return;}
        if((down&HidNpadButton_Plus)&&page!=Page::Apps){if(page==Page::Notifications)Back();else SetPage(Page::Notifications);return;}
        if(down&HidNpadButton_B){if(dock_focus>=0){dock_focus=-1;return;}Back();return;}
        if(page==Page::Notifications) {
            if(down&(HidNpadButton_Up|HidNpadButton_StickLUp)){ScrollAlerts(-1);return;}
            if(down&(HidNpadButton_Down|HidNpadButton_StickLDown)){ScrollAlerts(1);return;}
        }
        if(down&HidNpadButton_L){int p=static_cast<int>(page);SetPage(static_cast<Page>(p>=4?0:(p+3)%4));return;}
        if(down&HidNpadButton_R){int p=static_cast<int>(page);SetPage(static_cast<Page>(p>=4?0:(p+1)%4));return;}
        if(down&HidNpadButton_Y){
            if(page==Page::Control&&focus==11){NextMiniMusic();return;}
            if(page==Page::Home){dock_focus=-1;Search();return;}
            if(page==Page::Notifications){g_MenuApplication->SetQuietMode(!g_MenuApplication->IsQuietMode());return;}
            if(page==Page::Settings){Section((setting_section+1)%8);return;}
            if(page==Page::Library || page==Page::Apps){
                if(page==Page::Library&&filter==4){filter=0;search.clear();}
                else filter=(filter+1)%4;
                focus=0;offset=0;
            }return;
        }
        if((page==Page::Home||page==Page::Library||page==Page::Apps) && (down&HidNpadButton_StickR)){if(dock_focus<0)TitleOptions();return;}
        if(down&HidNpadButton_X) {
            if(page==Page::Control&&focus==11){StopMusic(true);return;}
            if(page==Page::Notifications){OpenAlert(alert_offset);return;}
            if(page==Page::Home && g_GlobalSettings.IsSuspended()){OpenCloseSheet();return;}
            if(page==Page::Home){OpenProfileOverview();return;}
            if(page==Page::Library||page==Page::Apps){Search();return;}
        }
        if(page==Page::Home){
            if(dock_focus>=0){
                if(down&(HidNpadButton_Up|HidNpadButton_StickLUp)){dock_focus=-1;return;}
                if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft)){dock_focus=std::max(0,dock_focus-1);return;}
                if(down&(HidNpadButton_Right|HidNpadButton_StickLRight)){dock_focus=std::min(4,dock_focus+1);return;}
                if(down&HidNpadButton_A){ActivateDock(dock_focus);return;}
                if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))return;
            }else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown)){dock_focus=0;return;}
        }
        if(page==Page::Apps&&(down&HidNpadButton_StickL)){OpenFiles();return;}
        if(page==Page::Apps&&(down&HidNpadButton_Plus)){
            const auto choice=g_MenuApplication->DisplayDialog("GlassNX apps","Open a built-in application",{"Store","Music","Browser","Cancel"},true);
            if(choice==0)OpenStore();else if(choice==1)OpenMusic();else if(choice==2)OpenStoreBrowser();return;
        }
        if((page==Page::Home||page==Page::Library) && (down&HidNpadButton_StickL)){if(dock_focus<0)ToggleFavorite();return;}
        if(page==Page::Settings && (down&HidNpadButton_X)){SetTheme((theme+1)%4);return;}
        if(page==Page::Settings&&setting_section==0&&focus<2&&(down&(HidNpadButton_Left|HidNpadButton_Right|HidNpadButton_StickLLeft|HidNpadButton_StickLRight))){
            const int delta=(down&(HidNpadButton_Right|HidNpadButton_StickLRight))?5:-5;
            if(focus==0)glass=std::clamp(glass+delta,35,85);else blur=std::clamp(blur+delta,0,100);
            ClearMaterials();SavePreferences();return;
        }
        if(page==Page::Control && focus<2 && (down&(HidNpadButton_Left|HidNpadButton_Right|HidNpadButton_StickLLeft|HidNpadButton_StickLRight))) {
            const float delta=(down&(HidNpadButton_Right|HidNpadButton_StickLRight))?.05f:-.05f;
            AdjustSlider(focus==0,(focus==0?brightness:volume)+delta);
            return;
        }
        if(page==Page::Control){
            // Focus follows the visible shortcut grid, not the underlying vector order.
            // Sliders reserve Left/Right for value adjustment above.
            constexpr int routes[12][4]={
                {0,1,4,1},{0,11,0,10},{2,3,2,5},{2,4,3,6},{3,0,4,7},
                {5,6,2,8},{5,7,3,8},{6,1,4,8},{8,9,6,8},{8,9,10,9},{1,10,11,9},{1,11,11,10}};
            focus=std::clamp(focus,0,11);
            if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))focus=routes[focus][0];
            else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))focus=routes[focus][1];
            else if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))focus=routes[focus][2];
            else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))focus=routes[focus][3];
            else if(down&HidNpadButton_A)Activate();
            return;
        }
        if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))Move(-1);
        else if(down&(HidNpadButton_Right|HidNpadButton_StickLRight))Move(1);
        else if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))Move(page==Page::Library?-5:page==Page::Apps?-6:-1);
        else if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))Move(page==Page::Library?5:page==Page::Apps?6:1);
        else if(down&HidNpadButton_A)Activate();
    }
    void GlassShell::HeroShade(int x,int y,int w,int h) {
        auto rr=pu::ui::render::GetMainRenderer();
        const float l=float(x),m=l+w*.67f,right=l+w,top=float(y),bottom=top+h;
        const SDL_Color solid{14,18,40,230},mid{14,18,40,190},clear{14,18,40,8};
        const SDL_Vertex v[]={{{l,top},solid,{0,0}},{{m,top},mid,{0,0}},{{right,top},clear,{0,0}},
                              {{l,bottom},solid,{0,0}},{{m,bottom},mid,{0,0}},{{right,bottom},clear,{0,0}}};
        const int inds[]={0,1,3,1,4,3,1,2,4,2,5,4};
        SDL_BlendMode old=SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(rr,&old);
        SDL_SetRenderDrawBlendMode(rr,SDL_BLENDMODE_BLEND);
        if(!geometry_supported||SDL_RenderGeometry(rr,nullptr,v,6,inds,12)!=0){
            // Small strip-based gradient on backends lacking geometry.
            for(int i=0;i<20;++i){const int left=x+i*w/20,right=x+(i+1)*w/20;
                const auto a=static_cast<Uint8>(225*(1.f-i/20.f));SDL_SetRenderDrawColor(rr,14,18,40,a);
                SDL_Rect strip{left,y,right-left,h};SDL_RenderFillRect(rr,&strip);}
        }
        SDL_SetRenderDrawBlendMode(rr,old);
    }
    void GlassShell::BatteryGlyph(Renderer &r,int x,int y,int size) {
        const auto pct=battery_pct;
        const int width=size*4/5,height=size/2;
        OutlineShape(r,{240,245,255,200},x,y+size/4,width,height,5);
        r->RenderRectangleFill({240,245,255,200},x+width+2,y+size*3/8,3,size/4);
        const int fill=(width-8)*pct/100;
        if(fill>0){
            const auto color=pct<=15?pu::ui::Color{255,122,138,255}:pu::ui::Color{235,243,255,245};
            const int radius=std::min(4,std::min(fill,height-8)/2-1);
            if(radius>0)FillShape(r,color,x+4,y+size/4+4,fill,height-8,radius);
            else r->RenderRectangleFill(color,x+4,y+size/4+4,fill,height-8);
        }
    }
    void GlassShell::OnRender(Renderer &r,const s32,const s32) {
        struct RenderTimer {
            float &out;bool enabled;std::chrono::steady_clock::time_point start;
            ~RenderTimer(){if(enabled)out=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-start).count();}
        } timer{render_cpu_ms,diagnostics,std::chrono::steady_clock::now()};
        hits.clear();icon_budget=true;material_budget=quality_render?2:1;surface_budget=2;shape_budget=4;symbol_budget=3;
        const bool conservative=Conservative();
        if(conservative!=last_conservative){
            last_conservative=conservative;PrepareTransition();
            if(!conservative)next_metrics={};
        }
        UpdateMotion();FrameDiagnostics();ReadStatus();
        if(hub_mode!=1&&trailer_file)StopTrailer();
        if(hub_mode==1&&hub_stats_pending)ReadHubStats();
        if(music_owned)UpdateMusic();
        if(hub_mode==1||hub_mode==2||hub_mode==8||hub_mode==9||hub_mode==10||hub_mode==11||hub_mode==12||hub_mode==13||hub_mode==14||hub_mode==15||hub_mode==16){
            if(liquid_glass.IsReady())liquid_glass.Release();
            RenderHub(r);return;
        }
        if(files_open||hub_mode==3||hub_mode==7){
            Picture(r,ActiveWallpaper(),0,0,1920,1080);
            const auto tint=WallpaperTint();if(tint.a)r->RenderRectangleFill(tint,0,0,1920,1080);
            if(files_open)RenderFiles(r);else if(hub_mode==7)RenderThemeStudio(r);else RenderHub(r);
            return;
        }
        if(page!=Page::Settings||setting_section!=0)theme_previews.clear();
        if(quality_render&&enhanced_glass&&!Conservative()) {
            const auto wallpaper=ActiveWallpaper();const auto tint=WallpaperTint();
            liquid_glass.Prepare(pu::ui::render::GetMainRenderer(),wallpaper?wallpaper->Get():nullptr,blur,{tint.r,tint.g,tint.b,tint.a});
        } else if(liquid_glass.IsReady())liquid_glass.Release();
        if(page==Page::Home || page==Page::Control || (page==Page::Settings && setting_section==5))ReadMetrics();
        Picture(r,ActiveWallpaper(),0,0,1920,1080);
        const auto scrim=WallpaperTint();if(scrim.a)r->RenderRectangleFill(scrim,0,0,1920,1080);
        if(gallery.active){RenderGallery(r);return;}
        if(hub_mode){RenderHub(r);return;}
        RoundedArt(r,GetSelectedUserIconTexture(),44,24,76,76,37);
        OutlineCircle(r,{228,238,255,135},82,62,39);
        Label(r,"GlassNX",132,25,45,380);
        const char *contexts[]={"Your gaming space","Your collection","App collection","Personalize","Quick controls","Activity"};
        Label(r,safe_mode?"SAFE MODE":contexts[static_cast<int>(page)],134,76,27,395);
        hits.push_back({44,24,430,76,[this](){OpenProfileOverview();}});
        Card(r,555,25,810,78);
        const char *tabs[]={"Home","Library","Apps","Settings"};
        const char *navicons[]={"home","games","apps","settings"};
        const int pill=565+int(nav_position*198);
        FillShape(r,AccentColor({171,185,241,112}),pill,32,190,64,32);
        OutlineShape(r,{218,229,255,155},pill,32,190,64,32);
        FillShape(r,{247,249,255,70},pill+25,34,140,3,1);
        for(int i=0;i<4;++i)Segment(r,565+i*198,32,190,64,navicons[i],tabs[i],false,[this,i](){SetPage(static_cast<Page>(i));});
        Surface(r,1460,25,390,78,35,{33,43,75,80});
        Label(r,clock_text,1475,43,clock_12h?27:30,clock_12h?130:115);
        if(g_GlobalSettings.wireless_lan_enabled)Glyph(r,"wifi",1610,40,34);
        else if(clock_12h){Glyph(r,"wifi",1610,40,34);FillShape(r,{235,153,167,255},1610,56,34,3,1);}
        else Label(r,"Offline",1580,43,27,105);
        Label(r,battery_text,1690,43,30);
        BatteryGlyph(r,1805,40,38);
        hits.push_back({1470,25,380,80,[this](){SetPage(Page::Control);}});
        if(diagnostics){
            char stats[90]={};snprintf(stats,sizeof(stats),"%.1f FPS | %.0f%% late",display_fps,display_late);
            FillShape(r,{16,22,45,215},1420,102,430,45,18);
            Label(r,stats,1435,107,27,400);
        }

        if(page==Page::Home) {
            const auto &list=List();
            focus=std::clamp(focus,0,std::max(0,static_cast<int>(list.size())-1));offset=(focus/5)*5;
            Card(r,70,140,1160,435);
            Card(r,1260,140,590,205);Card(r,1260,365,590,210);
            Glyph(r,"battery",1298,167,32);Label(r,"Device glance",1345,166,30);
            hits.push_back({1260,140,590,205,[this](){SetPage(Page::Control);}});
            hits.push_back({1260,365,590,210,[this](){SetPage(Page::Settings);Section(5);}});
            Label(r,battery_text,1300,214,64);
            const auto pct=battery_pct;
            FillShape(r,{25,32,70,130},1300,302,500,12,6);
            if(pct>0){
                const auto color=pct<=15?pu::ui::Color{245,131,150,230}:pu::ui::Color{165,224,207,230};
                const int width=5*pct,radius=std::min(5,width/2-1);
                if(radius>0)FillShape(r,color,1300,302,width,12,radius);
                else r->RenderRectangleFill(color,1300,302,width,12);
            }
            Label(r,temperature<0?"Temp unavailable":std::to_string(temperature)+" C",1530,241,30,275);
            Glyph(r,"storage",1298,392,32);Label(r,"Storage",1345,391,30);
            Label(r,StorageText(),1300,446,45,500);
            if(total_bytes>0&&free_bytes>=0)Label(r,free_bytes<1073741824LL?"Low space":"SD card",1620,405,27,200);
            if(total_bytes>0 && free_bytes>=0) {
                FillShape(r,{32,38,74,100},1300,520,500,17,8);
                const auto used=std::clamp(1.0-double(free_bytes)/double(total_bytes),0.0,1.0);
                const int width=int(500*used);
                if(width>0){
                    const int radius=std::min(7,width/2-1);
                    const auto color=free_bytes<1073741824LL?pu::ui::Color{246,156,141,235}:pu::ui::Color{235,240,255,225};
                    if(radius>0)FillShape(r,color,1300,520,width,17,radius);
                    else r->RenderRectangleFill(color,1300,520,width,17);
                }
            }
            if(!list.empty()) {
                const auto idx=list[focus];auto &e=entries->GetEntries()[idx];
                const bool suspended=g_GlobalSettings.IsEntrySuspended(e);
                auto wide=e.Is<EntryType::Application>()&&!Conservative()?Banner(e.app_info.app_id):pu::sdl2::TextureHandle::Ref{};
                auto icon=e.Is<EntryType::Application>()?CustomIcon(e.app_info.app_id):pu::sdl2::TextureHandle::Ref{};
                if(!icon)icon=entries->GlassIcon(idx,icon_budget);
                if(!icon&&e.Is<EntryType::Application>())icon=GetDefaultApplicationIconTexture();
                if(wide) {
                    RoundedArt(r,wide,85,155,1130,405,32);

                } else if(icon) {
                    // Installed icon as artwork-derived backdrop, not invented wide banner.
                    auto tex=icon->Get();
                    if(tex&&!Conservative()) {
                        Uint8 rr=255,gg=255,bb=255;
                        SDL_GetTextureColorMod(tex,&rr,&gg,&bb);
                        SDL_SetTextureColorMod(tex,102,108,146);
                        RoundedArt(r,icon,105,175,1090,365,32);
                        SDL_SetTextureColorMod(tex,rr,gg,bb);

                    }
                    RoundedArt(r,icon,805,165,390,390,58);
                }
                if(wide&&hero_frost&&!Conservative())RoundedArt(r,hero_frost,98,295,660,248,38);
                Surface(r,98,295,660,248,38,{20,28,52,static_cast<u8>(wide&&hero_frost?132:168)});
                if(suspended){
                    FillShape(r,{94,156,139,205},122,320,14,14,9);
                    Label(r,"CONTINUE PLAYING",150,310,27,570);
                }else Label(r,"SELECTED GAME",122,310,27);
                Label(r,DisplayName(idx),122,350,45,610);
                Label(r,suspended?"Suspended":(e.Is<EntryType::Application>() && std::find(recent.begin(),recent.end(),e.app_info.app_id)!=recent.end()?"Recently played":"Ready to play"),122,410,27,610);
                Button(r,112,445,250,78,IsGameEntry(idx)&&!safe_mode?"Game page":suspended?"Resume":"Play",true,[this,idx](){OpenEntry(idx);});
                if(suspended) {
                    Surface(r,380,445,300,78,38,{144,62,96,180});
                    Hint(r,400,465,260,"X","Close game");
                    hits.push_back({380,445,300,78,[this](){OpenCloseSheet();}});
                } else if(IsGameEntry(idx))Button(r,380,445,300,78,"Quick play",false,[this,idx](){LaunchTitle(idx);});
            } else {
                Label(r,"Your home awaits",112,245,64);
                Label(r,"Add games and organize your collection.",112,355,30);
                Button(r,112,445,360,78,"Manage entries",false,legacy);
            }
            Label(r,"Your games",75,600,37);
            if(dock_focus>=0){Hint(r,385,599,160,"A","Open");Hint(r,555,599,190,"UP","Games");Hint(r,755,599,180,"B","Back");}
            else {Hint(r,385,599,260,"A","Game page");Hint(r,660,599,200,"DOWN","Dock");}
            Surface(r,1000,590,240,52,24,{29,32,79,62});
            Hint(r,1012,597,215,"Y","Search");
            hits.push_back({1000,590,240,52,[this](){dock_focus=-1;Search();}});
            Label(r,std::to_string(list.size())+" titles",1635,606,27,205);
            Hint(r,1260,599,300,"X",g_GlobalSettings.IsSuspended()?"Close game":"Profile");
            for(int i=0;i<5&&offset+i<static_cast<int>(list.size());++i)Tile(r,list[offset+i],70+i*360,648,340,250,dock_focus<0&&focus==offset+i);
            const int pages=int((list.size()+4)/5);
            if(pages>9){
                const int track=160,thumb=std::max(12,track/pages);
                FillShape(r,{227,235,255,65},880,906,track,6,2);
                FillShape(r,{227,235,255,230},880+(track-thumb)*(offset/5)/(pages-1),906,thumb,6,2);
            }else for(int i=0;i<pages;++i)FillCircle(r,{227,235,255,static_cast<u8>(i==offset/5?230:80)},960-(pages-1)*9+i*18,909,4);
            RenderDock(r);
        } else if(page==Page::Library || page==Page::Apps) {
            const bool games=page==Page::Library;
            const int capacity=games?10:12;
            const auto &list=List();focus=std::clamp(focus,0,std::max(0,static_cast<int>(list.size())-1));offset=(focus/capacity)*capacity;
            const bool all_entries=games&&filter==4;
            Label(r,all_entries?"Search results":games?"Game Library":"App Library",70,125,64);
            Label(r,all_entries?std::to_string(list.size())+" matches in this folder":games?std::to_string(list.size())+" entries in this view":"Homebrew, media and utilities",72,208,30);
            IconButton(r,1410,145,435,76,"search",search.empty()?"Search":search,false,[this](){Search();});
            if(!games){IconButton(r,530,145,210,76,"apps","Store",false,[this](){OpenStore();});IconButton(r,750,145,285,76,"folder","Files",false,[this](){OpenFiles();});IconButton(r,1050,145,345,76,"volume","Music",false,[this](){OpenMusic();});}
            const char *gameTabs[]={"All Games","Favorites","Collections","Recently Played"};
            const char *appTabs[]={"Apps","Homebrew","Tools","Media"};
            if(!games)for(int i=0;i<4;i++)Button(r,70+i*347,275,330,75,games?gameTabs[i]:appTabs[i],filter==i,[this,i](){filter=i;focus=offset=0;});
            if(!games)Button(r,1475,275,370,75,sort_name?"A-Z":"Default order",false,[this](){sort_name=!sort_name;focus=offset=0;SavePreferences();});
            if(games) {
                Card(r,40,275,340,680);
                const char *icons[]={"games","star","storage","clock"};
                if(all_entries){
                    Glyph(r,"search",70,320,44);Label(r,"All entries",125,320,30,230);
                    Label(r,"Games, apps",70,400,30,285);Label(r,"and folders",70,440,30,285);
                    Button(r,55,535,310,75,"Clear search",false,[this](){filter=0;search.clear();focus=offset=0;});
                }else for(int i=0;i<4;i++)Segment(r,55,310+i*95,310,72,icons[i],gameTabs[i],filter==i,[this,i](){filter=i;focus=offset=0;});
                Label(r,"Sort collection",75,785,27);
                Button(r,60,835,300,75,sort_name?"A–Z":"Default order",false,[this](){sort_name=!sort_name;focus=offset=0;SavePreferences();});
            } else {
                // Leave wallpaper visible between the independent app bubbles.
                if(Conservative())Card(r,70,375,1775,580);
                else Surface(r,70,375,1775,580,38,{24,33,65,48});
            }
            if(!entries->IsInRoot())Button(r,1050,145,325,76,"Back to folder",false,[this](){Back();});
            if(list.empty()){
                Label(r,"No matching entries",960,550,45,0,true);
                Label(r,"Try another category or clear search.",960,625,30,0,true);
                Button(r,775,700,370,75,"Clear filters",true,[this](){search.clear();filter=0;focus=offset=0;});
            }
            for(int i=0;i<capacity&&offset+i<static_cast<int>(list.size());++i) {
                const int columns=games?5:6;
                Tile(r,list[offset+i],(games?400:88)+(i%columns)*(games?290:293),(games?320:389)+(i/columns)*(games?310:280),275,games?292:270,focus==offset+i);
            }
            if(all_entries){Hint(r,70,1000,290,"Y","Clear search");Hint(r,380,1000,280,"X","Edit search");Hint(r,680,1000,220,"B","Home");Hint(r,920,1000,200,"A","Open");}
            else {Hint(r,70,1000,240,"LR","Tabs");Hint(r,320,1000,190,"Y","Filter");Hint(r,520,1000,190,"X","Search");
                if(games){Hint(r,720,1000,240,"LS","Favorite");Hint(r,980,1000,300,"A","Game page");}
                else {Hint(r,720,1000,200,"A","Open");Hint(r,940,1000,230,"LS","Files");Hint(r,1190,1000,300,"+","Store / Music");}
            }
            if(static_cast<int>(list.size())>capacity)Label(r,std::to_string(offset/capacity+1)+"/"+std::to_string((list.size()+capacity-1)/capacity),1720,1005,30);
        } else if(page==Page::Settings || page==Page::Control || page==Page::Notifications) {
            const bool settings=page==Page::Settings,control=page==Page::Control;
            Label(r,settings?"Settings":control?"Control Center":"Activity",70,137,64);
            if(!settings&&!control){
                const bool quiet=g_MenuApplication->IsQuietMode();
                IconButton(r,1420,140,400,76,"moon",quiet?"Quiet on":"Quiet off",quiet,[](){g_MenuApplication->SetQuietMode(!g_MenuApplication->IsQuietMode());});
                Hint(r,1430,211,385,"Y","Toggle quiet mode");
                Hint(r,70,211,330,"X","Open newest shown");
            }
            if(settings) {
                Card(r,70,210,360,760);
                const char *sections[]={"Appearance","System","Controls","Network","Power","Storage","Homebrew","About"};
                const char *icons[]={"settings","settings","games","wifi","power","storage","apps","bell"};
                for(int i=0;i<8;i++)Segment(r,90,240+i*81,320,70,icons[i],sections[i],setting_section==i,[this,i](){Section(i);});
                Hint(r,95,890,290,"Y","Categories");
                Label(r,sections[setting_section],466,205,45);
                if(setting_section==0) {
                    Label(r,"Theme",466,265,30);
                    Hint(r,1470,261,350,"X","Cycle wallpaper");
                    bool preview_budget=true;
                    for(int i=0;i<4;i++) {
                        const int x=466+i*344;
                        auto it=theme_previews.find(i);
                        if(it==theme_previews.end()&&preview_budget&&!Conservative()){
                            preview_budget=false;it=theme_previews.emplace(i,LoadWallpaper(i,true)).first;
                        }
                        const auto preview=it!=theme_previews.end()?it->second:pu::sdl2::TextureHandle::Ref{};
                        RoundedArt(r,preview?preview:GetBackgroundTexture(),x+6,321,308,113,22);
                        if(!preview&&Tints[i].a)FillShape(r,Tints[i],x+6,321,308,113,22);
                        if(theme==i)OutlineShape(r,{233,240,255,255},x+3,318,314,119,24);
                        Label(r,Themes[i],x+160,443,27,305,true);
                        hits.push_back({x,315,320,125,[this,i](){SetTheme(i);}});
                    }
                } else Card(r,450,280,1390,670);
            } else if(control) {
                Card(r,70,225,695,505);
                Label(r,"Connections & shortcuts",100,235,27,635);
                Label(r,"Display & sound",790,212,27,490);
                Label(r,safe_mode?"Safe Mode":g_GlobalSettings.IsSuspended()?"Game suspended":quality_render?"Quality rendering":"Performance rendering",1340,212,27,480);
                Card(r,780,770,500,175);Label(r,"Battery",810,790,30);Label(r,battery_text,810,842,64);
                Card(r,1310,770,510,175);Label(r,"Temperature",1340,790,30);Label(r,temperature<0?"Unavailable":std::to_string(temperature)+" C",1340,842,45);
                Label(r,"Fan: unavailable",1340,909,27);
            } else {
                const auto &history=g_MenuApplication->GetNotificationHistory();
                if(history.empty()) {
                    Card(r,430,270,1060,310);
                    Glyph(r,"bell",926,315,68);
                    Label(r,"You're all caught up.",960,415,45,0,true);
                    Label(r,"System alerts will appear here.",960,485,30,0,true);
                    if(g_MenuApplication->IsQuietMode())Label(r,"Quiet mode is enabled",960,535,27,0,true);
                }
                const int total=static_cast<int>(history.size());
                alert_offset=std::clamp(alert_offset,0,std::max(0,total-4));
                for(int i=0;i<4&&alert_offset+i<total;++i) {
                    int y=245+i*155;Card(r,430,y,1060,130);
                    const auto message=history[total-1-alert_offset-i];
                    const bool battery_alert=message.rfind("Low battery:",0)==0;
                    const bool achievement=message.rfind("Achievement unlocked:",0)==0;
                    FillShape(r,battery_alert?pu::ui::Color{196,108,129,165}:achievement?pu::ui::Color{76,154,117,200}:pu::ui::Color{124,153,219,125},454,y+25,64,64,20);
                    Glyph(r,battery_alert?"battery":achievement?"star":"bell",465,y+35,42);
                    Label(r,battery_alert?"Battery":achievement?"Achievement":"GlassNX",545,y+12,27);
                    Label(r,message,545,y+53,37,900);
                    hits.push_back({430,y,1060,130,[this,i](){OpenAlert(alert_offset+i);}});
                }
                if(total>0)Label(r,std::to_string(alert_offset+1)+"–"+std::to_string(std::min(alert_offset+4,total))+" of "+std::to_string(total)+" alerts",960,860,27,0,true);
                if(total>4) {
                    Button(r,1520,245,290,75,"Newer",false,[this](){ScrollAlerts(-4);});
                    Button(r,1520,335,290,75,"Older",false,[this](){ScrollAlerts(4);});
                }
            }
            auto choices=Choices();focus=std::clamp(focus,0,std::max(0,static_cast<int>(choices.size())-1));
            for(size_t i=0;i<choices.size();++i) {
                auto &c=choices[i];
                if(control&&i==11){
                    const bool sel=focus==11;
                    Card(r,c.x,c.y,c.w,c.h,sel);
                    Glyph(r,"volume",c.x+25,c.y+20,42);Label(r,"Now playing",c.x+82,c.y+17,37,390);
                    const bool playing=music_owned&&music_current>=0&&music_current<static_cast<int>(music_tracks.size());
                    Label(r,playing?music_tracks[music_current]:Conservative()?"Unavailable in this mode":"Open your local music library",c.x+25,c.y+72,30,c.w-50);
                    const int x=c.x+20,y=c.y+126;
                    Button(r,x,y,145,62,playing?(Mix_PausedMusic()?"Play":"Pause"):"Open",false,[this](){focus=11;ToggleMiniMusic();});
                    Button(r,x+155,y,145,62,"Next",false,[this](){focus=11;NextMiniMusic();});
                    Button(r,x+310,y,145,62,playing?"Stop":"Music",false,[this,playing](){focus=11;if(playing)StopMusic(true);else OpenMusic();});
                    hits.push_back({c.x,c.y,c.w,118,[this](){focus=11;OpenMusic();}});
                    continue;
                }
                if(control && i<2) {Slider(r,c.x,c.y,c.w,c.h,c.label,i==0?brightness:volume,focus==static_cast<int>(i));continue;}
                if(control && i>=2 && i<=7) {
                    const char *icons[]={"wifi","bluetooth","games","power","moon","lock"};
                    const bool on=(i==2&&g_GlobalSettings.wireless_lan_enabled)||(i==3&&g_GlobalSettings.bluetooth_enabled)||(i==6&&g_MenuApplication->IsQuietMode());
                    Card(r,c.x,c.y,c.w,c.h,focus==static_cast<int>(i));
                    const auto accent=i==2?pu::ui::Color{91,174,242,225}:i==3?pu::ui::Color{128,145,242,225}:pu::ui::Color{170,138,228,225};
                    const int ix=c.x+c.w/2-46,iy=c.y+19;
                    Surface(r,ix,iy,92,92,30,on?accent:pu::ui::Color{45,58,99,150},focus==static_cast<int>(i));
                    if(on)FillCircle(r,{225,250,239,235},ix+80,iy+12,6);
                    Glyph(r,icons[i-2],c.x+c.w/2-26,c.y+39,52);
                    Label(r,c.label,c.x+c.w/2,c.y+117,27,c.w-14,true);
                    if(!c.detail.empty())Label(r,c.detail,c.x+c.w/2,c.y+148,27,c.w-14,true);
                    hits.push_back({c.x,c.y,c.w,c.h,[this,i,action=c.action](){focus=static_cast<int>(i);action();}});continue;
                }
                if(settings) {
                    const bool selected=focus==static_cast<int>(i);
                    Surface(r,c.x,c.y,c.w,c.h,26,selected?AccentColor({132,155,223,110}):pu::ui::Color{31,37,76,65},selected);
                } else Card(r,c.x,c.y,c.w,c.h,focus==static_cast<int>(i));
                Label(r,c.label,c.x+25,c.y+12,37,c.w-50);
                Label(r,c.detail,c.x+25,c.y+(settings?51:65),27,c.w-50);
                if(settings && setting_section==5 && i<2){
                    const s64 total=i==0?internal_total:total_bytes,free=i==0?internal_free:free_bytes;
                    const int x=c.x+820,y=c.y+44,w=475;
                    if(total>0&&free>=0&&free<=total){
                        FillShape(r,{30,38,75,160},x,y,w,18,9);
                        const int used=static_cast<int>(w*(1.0-double(free)/double(total)));
                        if(used>0)FillShape(r,i==0?pu::ui::Color{148,183,243,255}:pu::ui::Color{148,220,197,255},x,y,used,18,std::max(1,std::min(9,used/2)));
                    }
                }
                if(settings && setting_section==0 && i<2) {
                    if(focus==static_cast<int>(i))Hint(r,c.x+1010,c.y+5,290,"LRD","Adjust");
                    const int x=c.x+750,y=c.y+42,w=530;
                    const float value=(i==0?glass:blur)/100.f;
                    FillShape(r,{30,38,75,110},x,y,w,12,6);
                    if(value>0)FillShape(r,{236,238,255,240},x,y,int(w*value),12,6);
                    FillCircle(r,{255,255,255,255},x+int(w*value),y+6,17);
                }
                if(settings && setting_section==0 && i==2) {
                    FillShape(r,motion?AccentColor({99,161,238,255}):pu::ui::Color{70,77,120,255},c.x+c.w-180,c.y+22,125,48,24);
                    FillCircle(r,{255,255,255,255},c.x+c.w-(motion?81:156),c.y+46,21);
                }
                hits.push_back({c.x,c.y,c.w,c.h,[this,i,action=c.action](){focus=static_cast<int>(i);action();}});
            }
            Hint(r,70,1000,190,"A","Select");
            if(control){
                Hint(r,275,1000,355,"LRD",focus<2?"Adjust slider":"Navigate");
                Hint(r,650,1000,290,"UD","Navigate");Hint(r,960,1000,200,"B","Back");
                if(focus==11){Hint(r,1180,1000,285,"Y","Next track");Hint(r,1480,1000,230,"X","Stop");}
            }else{
                Hint(r,275,1000,190,"B","Back");Hint(r,485,1000,410,"ZLZR","Quick controls");Hint(r,915,1000,270,"+","Activity");
            }
        }
        if(close_sheet){RenderCloseSheet(r);return;}
        if(keyboard_open){RenderKeyboard(r);return;}
        if(quality_render&&motion&&!Conservative()) {
            const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-transition).count();
            if(elapsed>=0 && elapsed<260) {
                const float p=static_cast<float>(elapsed)/260.f;
                const float t=1.f-p*p*(3.f-2.f*p);
                r->RenderRectangleFill({47,42,91,static_cast<u8>(58*t)},0,110,1920,970);
            }
        }
    }
}
