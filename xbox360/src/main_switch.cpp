#include "bully360nx_init.h"
#include <rex/rex_app.h>
#include <rex/cvar.h>
#include <rex/ui/switch_apm.h>
#include <rex/filesystem.h>
#include <rex/system/interfaces/graphics.h>
#include <rex/x360/shader_entry.h>
#include <functional>
#include <span>
REXCVAR_DEFINE_BOOL(bully_gpu_performance_profile, true, "Bully",
                    "Request the supported handheld 460 MHz GPU profile; no forced RAM overclock");
namespace x360port {
using ShaderResolver=std::function<const rex::x360::EntradaShader*(bool,std::span<const uint32_t>)>;
std::unique_ptr<rex::system::IGraphicsSystem> CreateGpu(ShaderResolver resolver={});
}
class Bully360nxApp: public rex::ReXApp {
 public:
 using rex::ReXApp::ReXApp;
 static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
 return std::unique_ptr<Bully360nxApp>(new Bully360nxApp(ctx,"bully360nx",PPCImageConfig));
 }
 void OnPreSetup(rex::RuntimeConfig& config) override {
   if (REXCVAR_GET(bully_gpu_performance_profile)) {
     RexSwitchApmPermitirRam1600(0);
     RexSwitchApmPedirGpuMhz(460);
     RexSwitchApmAplicar();
   }
   config.graphics=x360port::CreateGpu();
 }
 void OnConfigurePaths(rex::PathConfig& paths) override {if(paths.game_data_root.empty()) paths.game_data_root=rex::filesystem::GetExecutableFolder()/"game_root";}
};
REX_DEFINE_APP(bully360nx, Bully360nxApp::Create)
