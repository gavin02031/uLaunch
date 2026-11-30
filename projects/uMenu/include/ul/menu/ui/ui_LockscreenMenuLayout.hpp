
#pragma once
#include <ul/menu/ui/ui_IMenuLayout.hpp>
#include <ul/menu/ui/ui_GlassSystemPanel.hpp>

namespace ul::menu::ui {

    class LockscreenMenuLayout : public IMenuLayout {
        private:
            bool touch_latched=true,hide_previews=false,unlock_armed=false,clock_12h=false;
            std::chrono::steady_clock::time_point entered{},next_status{};
            void RefreshStatus();
            void RefreshNotifications();
            GlassSystemPanel::Ref notification_panel;
            pu::ui::elm::TextBlock::Ref clock_text;
            GlassSystemWallpaper::Ref prism_wallpaper;
            pu::sdl2::TextureHandle::Ref custom_wallpaper;
            pu::ui::elm::TextBlock::Ref info_text;
            pu::ui::elm::TextBlock::Ref notification_text;
            pu::ui::elm::TextBlock::Ref notification_heading;
            pu::ui::elm::TextBlock::Ref older_notification;
            GlassSystemPanel::Ref older_panel;
            pu::ui::elm::Image::Ref connection_top_icon;
            MultiTextBlock::Ref time_mtext;
            pu::ui::elm::TextBlock::Ref date_text;
            pu::ui::elm::TextBlock::Ref battery_text;
            pu::ui::elm::Image::Ref battery_top_icon;
            pu::ui::elm::Image::Ref battery_charging_top_icon;

        public:
            LockscreenMenuLayout();
            PU_SMART_CTOR(LockscreenMenuLayout)
            
            void Enter(const pu::sdl2::TextureHandle::Ref &wallpaper);
            void Leave(){prism_wallpaper->SetWallpaper({});}
            void OnMenuInput(const u64 keys_down, const u64 keys_up, const u64 keys_held, const pu::ui::TouchPoint touch_pos) override;
            bool OnHomeButtonPress() override;
            void LoadSfx() override;
            void DisposeSfx() override;
    };

}
