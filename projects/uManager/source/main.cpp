#include <ul/glassnx/Brand.hpp>
#include <ul/man/man_Manager.hpp>
#include <ul/man/ui/ui_MainApplication.hpp>
#include <ul/sf/sf_PublicService.hpp>

ul::man::ui::MainApplication::Ref g_MainApplication;

namespace {

    bool g_IsAvailable;
    ul::Version g_GotVersion;

    void Initialize() {
        UL_RC_ASSERT(nsInitialize());
        
        g_IsAvailable = ul::sf::IsAvailable();
        if(g_IsAvailable) {
            UL_RC_ASSERT(ul::sf::Initialize());
            UL_RC_ASSERT(ul::sf::GetVersion(&g_GotVersion));
        }
    }

    void Finalize() {
        ul::sf::Finalize();
        nsExit();
    }

}

int main(int argc,char **argv) {
    // The separate NRO owns the recovery operation. Never infer it from SD state.
    const std::string path=argc>0&&argv&&argv[0]?argv[0]:"";
    const auto slash=path.find_last_of("/\\");
    ul::man::SetGlassRecoveryMode(path.substr(slash==std::string::npos?0:slash+1)=="GlassNXRecovery.nro");
    ul::InitializeLogging("uManager");
    UL_LOG_INFO("%s v%s",ul::glassnx::Manager,ul::glassnx::Version);
    Initialize();

    auto renderer_opts = pu::ui::render::RendererInitOptions(SDL_INIT_EVERYTHING, pu::ui::render::RendererHardwareFlags);

    renderer_opts.UseImage(pu::ui::render::ImgAllFlags);

    renderer_opts.SetPlServiceType(PlServiceType_User);
    renderer_opts.AddDefaultAllSharedFonts();
    renderer_opts.AddExtraDefaultFontSize(35);
    renderer_opts.AddExtraDefaultFontSize(45);
    renderer_opts.AddExtraDefaultFontSize(64);

    renderer_opts.UseRomfs();

    renderer_opts.SetInputPlayerCount(1);
    renderer_opts.AddInputNpadStyleTag(HidNpadStyleSet_NpadStandard);
    renderer_opts.AddInputNpadIdType(HidNpadIdType_Handheld);
    renderer_opts.AddInputNpadIdType(HidNpadIdType_No1);

    auto renderer = pu::ui::render::Renderer::New(renderer_opts);

    g_MainApplication = ul::man::ui::MainApplication::New(renderer);
    g_MainApplication->Set(g_IsAvailable, g_GotVersion.Equals(ul::CurrentVersion), g_GotVersion);
    UL_RC_ASSERT(g_MainApplication->Load());
    g_MainApplication->ShowWithFadeIn();

    Finalize();
    return 0;
}