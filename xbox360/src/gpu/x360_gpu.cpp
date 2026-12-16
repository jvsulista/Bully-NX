#include "x360_gpu.h"
#include "constant_bank.h"
#include <rex/x360/xenos.h>
#include <array>
#include <chrono>
#include <filesystem>
#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/x360/render_hooks.h>
#include <bit>
#include <map>
#include <vector>
#include <tuple>
#include <set>
#include <rex/graphics/register_file.h>
#include <rex/graphics/registers.h>
#include <cstdint>
#include <rex/ui/deko3d/cache_dksh.h>
#include "halo3_traductor.h"
#include <rex/graphics/graphics_system.h>
#include <rex/graphics/command_processor.h>
#include <rex/graphics/pipeline/shader/shader.h>
#include <rex/ui/deko3d/presentador.h>
#include <rex/x360/deko/render.h>
#include <rex/x360/decodificador.h>
#include <rex/logging.h>

// Opt-in, one-frame capture. Never replace the normal presented image.
REXCVAR_DEFINE_INT32(x360_capture_frame, 0, "Xbox360",
                    "Request an intermediate-surface dump after this many swaps (0 = disabled)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace x360port {
namespace g = rex::graphics;
namespace x = rex::x360;
class Processor final : public g::CommandProcessor {
 public:
  Processor(g::GraphicsSystem* gs, rex::system::KernelState* ks, ShaderResolver resolver)
      : CommandProcessor(gs, ks), resolver_(std::move(resolver)) {}
 protected:
  bool SetupContext() override {
    auto* provider = static_cast<rex::deko3d::ProveedorDeko3d*>(graphics_system_->provider());
    if (!provider) return false;
    rex::deko3d::FijarSalCache(halo3::HuellaPreludio());
    renderer_ = std::make_unique<x::RenderDk>(*provider, memory_);
    REXLOG_INFO("Xbox360 GPU: native deko3d command processor initialized");
    return true;
  }
  void ShutdownContext() override {
    renderer_.reset();
    vertex_cache_ = {}; pixel_cache_ = {};
    framing_valid_ = false;
    constants_vs_ = {}; constants_ps_ = {};
    dirty_constants_ = {0, 256, 0, 256};
    translated_.clear(); failed_.clear(); shaders_.clear();
  }
  g::Shader* LoadShader(g::xenos::ShaderType type, uint32_t, const uint32_t* raw, uint32_t count) override {
    if (!raw || !count || count > 65535) return nullptr;
    if (type != g::xenos::ShaderType::kVertex && type != g::xenos::ShaderType::kPixel) return nullptr;
    std::vector<uint32_t> key; key.reserve(size_t(count)+1);
    key.push_back(uint32_t(type));
    uint64_t hash = 14695981039346656037ull;
    for (uint32_t i=0; i<count; ++i) {
      const uint32_t word = std::byteswap(raw[i]);
      key.push_back(word); hash = (hash ^ word)*1099511628211ull;
    }
    auto found = shaders_.find(key);
    if (found == shaders_.end()) {
      auto shader = std::make_unique<g::Shader>(type, hash, raw, count);
      found = shaders_.emplace(std::move(key), std::move(shader)).first;
      REXLOG_INFO("Xbox360 GPU: guest shader type={} words={} hash={:016X}", uint32_t(type), count, hash);
    }
    if (type == g::xenos::ShaderType::kVertex) ++vs_generation_;
    return found->second.get();
  }
  bool IssueDraw(g::xenos::PrimitiveType, uint32_t, IndexBufferInfo*, bool) override {
    if (!renderer_) return false;
    if (x::EsCopia(register_file_->values)) return IssueCopy();
    auto* vs = active_vertex_shader(); auto* ps = active_pixel_shader();
    if (!vs) return MissingShader();
    const auto program = register_file_->Get<g::reg::SQ_PROGRAM_CNTL>();
    const auto context = register_file_->Get<g::reg::SQ_CONTEXT_MISC>();
    const uint32_t interpolators = program.vs_export_count + 1;
    const uint32_t pixel_position = program.param_gen ? context.param_gen_pos : 0xFF;
    const auto* ve = ResolveShader(true, vs, interpolators, 0xFF);
    const auto* pe = ps ? ResolveShader(false, ps, interpolators, pixel_position) : nullptr;
    if (!ve || (ps && !pe)) return MissingShader();
    x::PeticionDibujo draw;
    draw.registros = register_file_->values; draw.vs = ve; draw.ps = pe;
    draw.vs_microcodigo = vs->ucode_data();
    draw.generacion_vs = vs_generation_;
    // Compare complete guest float-constant banks, including unchanged writes.
    // The renderer consumes the dirty intervals only after uploading them.
    // Do not infer texture memory validity or viewport state from these counters.
    draw.generacion_constantes_vs = constants_vs_.Update(draw.registros + x::kRegConstantesVs, dirty_constants_.data());
    draw.generacion_constantes_ps = constants_ps_.Update(draw.registros + x::kRegConstantesPs, dirty_constants_.data() + 2);
    draw.sucio_constantes = dirty_constants_.data();
    draw.generacion_fetch = ++draw_generation_;
    // Exact comparison, not a hash: all guest registers used by the pinned
    // SDK's CalcularEncuadre. RenderDk independently checks the pass serial.
    namespace gr = rex::graphics;
    const auto* r = draw.registros;
    const std::array<uint32_t, 12> framing{
        r[gr::XE_GPU_REG_PA_CL_VTE_CNTL],
        r[gr::XE_GPU_REG_PA_CL_VPORT_XSCALE], r[gr::XE_GPU_REG_PA_CL_VPORT_XOFFSET],
        r[gr::XE_GPU_REG_PA_CL_VPORT_YSCALE], r[gr::XE_GPU_REG_PA_CL_VPORT_YOFFSET],
        r[gr::XE_GPU_REG_PA_CL_VPORT_ZSCALE], r[gr::XE_GPU_REG_PA_CL_VPORT_ZOFFSET],
        r[gr::XE_GPU_REG_PA_SC_WINDOW_OFFSET],
        r[gr::XE_GPU_REG_PA_SC_WINDOW_SCISSOR_TL], r[gr::XE_GPU_REG_PA_SC_WINDOW_SCISSOR_BR],
        r[gr::XE_GPU_REG_PA_CL_CLIP_CNTL], r[gr::XE_GPU_REG_PA_SU_SC_MODE_CNTL]};
    if (!framing_valid_ || framing != framing_registers_) {
      framing_registers_ = framing;
      framing_generation_ = draw_generation_;
      framing_valid_ = true;
    }
    draw.generacion_encuadre = framing_generation_;
    return renderer_->Dibujar(draw);
  }
  bool IssueCopy() override {
    framing_valid_ = false;  // conservative across resolve/copy boundaries
    return renderer_ && renderer_->Copiar(x::LeerRegistrosCopia(register_file_->values));
  }
 public:
  void IssueSwap(uint32_t, uint32_t width, uint32_t height) override {
    framing_valid_ = false;  // do not reuse viewport state across presentation
    if (renderer_ && graphics_system_->presenter()) {
      ++swap_count_;
      const int32_t capture_frame = REXCVAR_GET(x360_capture_frame);
      if (capture_frame > 0 && swap_count_ == static_cast<uint64_t>(capture_frame)) {
        std::error_code ec;
        std::filesystem::create_directories(rex::filesystem::GetExecutableFolder() / "capturas", ec);
        if (!ec) {
          x::g_volcar_dibujos_captura.store(1, std::memory_order_relaxed);
          REXLOG_WARN("Xbox360 GPU: requesting one-frame surface capture after swap {}", swap_count_);
        } else {
          REXLOG_ERROR("Xbox360 GPU: capture directory creation failed: {}", ec.message());
        }
      }
      if (!renderer_->Presentar(graphics_system_->presenter(), x::LeerTexturaSwap(register_file_->values), width, height)) {
        if (!reported_swap_) { REXLOG_WARN("Xbox360 GPU: no resolved swap texture yet"); reported_swap_=true; }
      }
    }
  }
 private:
  // Shader objects are owned by shaders_ and remain stable until ShutdownContext.
  // Keep the complete microcode key on misses; avoid allocating and comparing it
  // on repeated draws, including alternation between immutable shaders.
  struct RecentTranslation {
    const g::Shader* shader = nullptr;
    uint32_t interpolators = 0, pixel_position = 0;
    const x::EntradaShader* result = nullptr;
  };
  const x::EntradaShader* ResolveShader(bool vertex, const g::Shader* shader,
                                      uint32_t interpolators, uint32_t pixel_position) {
    // The external resolver may have its own lifetime and invalidation policy.
    if (resolver_) return resolver_(vertex, shader->ucode_data());
    auto& cache = vertex ? vertex_cache_ : pixel_cache_;
    // Fixed-size, exact-key memoization. Hash collisions only evict; the
    // complete original translation key remains authoritative on misses.
    const uint64_t key = (uint64_t(reinterpret_cast<uintptr_t>(shader)) >> 4) ^
        (uint64_t(interpolators) * 0x9E3779B97F4A7C15ull) ^
        (uint64_t(pixel_position) * 0xBF58476D1CE4E5B9ull);
    auto& recent = cache[(key ^ (key >> 32) ^ (key >> 17)) & (cache.size() - 1)];
    if (recent.shader == shader && recent.interpolators == interpolators &&
        recent.pixel_position == pixel_position) return recent.result;
    const auto* result = Resolve(vertex, shader->ucode_data(), interpolators, pixel_position);
    recent = {shader, interpolators, pixel_position, result};
    return result;
  }
  std::array<RecentTranslation, 256> vertex_cache_{}, pixel_cache_{};
  std::array<uint32_t, 12> framing_registers_{};
  uint64_t framing_generation_ = 0;
  bool framing_valid_ = false;
  ConstantBank constants_vs_, constants_ps_;
  std::array<uint32_t, 4> dirty_constants_{0, 256, 0, 256};
  using TranslationKey = std::tuple<bool, uint32_t, uint32_t, std::vector<uint32_t>>;
  const x::EntradaShader* Resolve(bool vertex, std::span<const uint32_t> words,
                                uint32_t interpolators, uint32_t pixel_position) {
    if (resolver_) return resolver_(vertex, words);
    TranslationKey key{vertex, interpolators, pixel_position, {words.begin(), words.end()}};
    if (auto it = translated_.find(key); it != translated_.end()) return it->second.get();
    if (failed_.contains(key)) return nullptr;
    auto entry = std::make_unique<x::EntradaShader>();
    std::string error;
    const auto started = std::chrono::steady_clock::now();
    if (!halo3::TraducirMicrocodigo(vertex, words, interpolators, pixel_position, *entry, error)) {
      REXLOG_ERROR("Xbox360 GPU: Xenos translation failed, vertex={} words={} reason={}", vertex, words.size(), error);
      failed_.insert(std::move(key));
      return nullptr;
    }
    entry->numero = static_cast<uint32_t>(translated_.size());
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    if (elapsed_ms >= 20.0) {
      REXLOG_WARN("Xbox360 GPU: slow Xenos translation shader={} vertex={} words={} ms={:.1f}",
                  entry->numero, vertex, words.size(), elapsed_ms);
    }
    // The upstream translator provides this opt-in exporter, but the Xbox360
    // adapter did not invoke it. Keep shader IDs aligned with draw diagnostics.
    halo3::VolcarShader(vertex, entry->numero, words, entry->glsl);
    REXLOG_INFO("Xbox360 GPU: translated guest shader {} vertex={} GLSL bytes={}", entry->numero, vertex, entry->glsl.size());
    return translated_.emplace(std::move(key), std::move(entry)).first->second.get();
  }
  bool MissingShader() {
    if (!reported_shader_) { REXLOG_ERROR("Xbox360 GPU: untranslated guest shader; draw rejected"); reported_shader_=true; }
    return false;
  }
  ShaderResolver resolver_;
  std::map<TranslationKey, std::unique_ptr<x::EntradaShader>> translated_;
  std::set<TranslationKey> failed_;
  std::unique_ptr<x::RenderDk> renderer_;
  std::map<std::vector<uint32_t>, std::unique_ptr<g::Shader>> shaders_;
  uint64_t vs_generation_=0, draw_generation_=0, swap_count_=0;
  bool reported_shader_=false, reported_swap_=false;
};
class Graphics final : public g::GraphicsSystem {
 public:
  explicit Graphics(ShaderResolver resolver) : resolver_(std::move(resolver)) {}
  std::string name() const override { return "Xbox360 deko3d"; }
 protected:
  void CreateProvider(bool) override { provider_ = rex::deko3d::ProveedorDeko3d::Crear(); }
  std::unique_ptr<g::CommandProcessor> CreateCommandProcessor() override {
    return std::make_unique<Processor>(this, kernel_state(), resolver_);
  }
 private:
  ShaderResolver resolver_;
};
std::unique_ptr<rex::system::IGraphicsSystem> CreateGpu(ShaderResolver resolver) {
  return std::make_unique<Graphics>(std::move(resolver));
}
}
