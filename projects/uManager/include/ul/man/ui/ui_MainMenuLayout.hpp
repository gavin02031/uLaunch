
#pragma once
#include <pu/Plutonium>

namespace ul::man::ui {

    class MainMenuLayout : public pu::ui::Layout {
        public:
            static constexpr pu::ui::Color BackgroundColor = { 31, 36, 79, 255 };
            
            static constexpr u32 InfoTextY = 174;
            static constexpr pu::ui::Color InfoTextColor = { 255, 255, 255, 255 };

            static constexpr u32 UpdateDownloadBarY = 590;
            static constexpr u32 UpdateDownloadBarHorizontalMargin = 360;
            static constexpr u32 UpdateDownloadBarWidth = pu::ui::render::ScreenWidth - 2 * UpdateDownloadBarHorizontalMargin;
            static constexpr u32 UpdateDownloadBarHeight = 38;
            
            static constexpr u32 MenuY = 365;
            static constexpr pu::ui::Color MenuColor = { 28, 36, 62, 125 };
            static constexpr pu::ui::Color MenuFocusColor = { 108, 148, 214, 185 };
            static constexpr u32 MenuItemCount = 5;
            static constexpr u32 MenuItemSize = 96;
            static constexpr pu::ui::Color MenuItemColor = { 225, 225, 225, 255 };

        private:
            pu::ui::elm::TextBlock::Ref info_text;
            pu::ui::elm::ProgressBar::Ref update_download_bar;
            pu::ui::elm::Menu::Ref options_menu;
            pu::ui::elm::MenuItem::Ref activate_menu_item;
            pu::ui::elm::MenuItem::Ref reset_menu_menu_item;
            pu::ui::elm::MenuItem::Ref reset_cache_menu_item;
            pu::ui::elm::MenuItem::Ref update_menu_item;
            pu::ui::elm::MenuItem::Ref artwork_menu_item;

            void ResetInfoText();
            void onlineUpdate_DefaultKey();
            void RunUpdateAction(int choice);

            inline void ReloadMenu() {
                this->options_menu->ClearItems();
                this->options_menu->AddItem(this->activate_menu_item);
                this->options_menu->AddItem(this->reset_menu_menu_item);
                this->options_menu->AddItem(this->reset_cache_menu_item);
                this->options_menu->AddItem(this->update_menu_item);
                this->options_menu->AddItem(this->artwork_menu_item);
            }

        public:
            MainMenuLayout();
            PU_SMART_CTOR(MainMenuLayout)

            void activate_DefaultKey();
            void resetMenu_DefaultKey();
            void resetCache_DefaultKey();
            void update_DefaultKey();
            void artwork_DefaultKey();
    };

}
