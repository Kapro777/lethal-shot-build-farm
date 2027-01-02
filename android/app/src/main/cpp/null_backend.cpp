// Backend grafico nulo temporario: o HLE D3D8 do SDK substitui a
// biblioteca recompilada (que escreve direto nos registradores NV2A em
// 0xFD000000 e crasha sem hardware), mas ainda nao desenha nada.
// Present so conta frames e registra no log; o backend Vulkan Android
// de verdade e o proximo bloco.
#include "gpu/backend.h"
#include "gpu/capture.h"
#include "gpu/shaders.h"
#include "gpu/texture.h"
#include "gpu/vertex.h"
#include "core/log.h"

#include <atomic>
#include <chrono>
#include <thread>

namespace gpu {
namespace {
class NullBackend final : public Backend {
public:
    bool Init(uint32_t width, uint32_t height) override {
        LOGI("d3d: backend nulo %ux%u (sem desenho ainda)", width, height);
        return true;
    }
    void Clear(const State&, uint32_t, const uint8_t*, uint32_t, uint32_t, float, uint32_t) override {}
    void Draw(const State&, uint32_t, uint32_t, uint32_t, const uint8_t*) override { draws_++; }
    void Copy(const Surface&, const Surface&, uint32_t, uint32_t, uint32_t, float, float) override {}
    void Present(const Surface&) override {
        uint64_t n = ++presents_;
        if (n <= 5 || n % 300 == 0)
            LOGI("d3d: present %llu (backend nulo, draws %llu)",
                 (unsigned long long)n, (unsigned long long)draws_.load());
        // ritmo minimo para o guest nao girar livre sem vsync
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    void Sync(uint32_t, uint32_t) override {}
    void SyncLate(uint32_t) override {}
    void Flush() override {}
    void SetGamma(const uint8_t*) override {}

private:
    std::atomic<uint64_t> presents_{0};
    std::atomic<uint64_t> draws_{0};
};
}  // namespace

std::unique_ptr<Backend> CreateBackend() { return std::make_unique<NullBackend>(); }
std::unique_ptr<Backend> CreateD3D11Backend() { return std::make_unique<NullBackend>(); }
std::unique_ptr<Backend> CreateVulkanBackend() { return std::make_unique<NullBackend>(); }
bool D3D12Supported() { return false; }
bool VulkanSupported() { return false; }
app::Renderer Renderer(app::Renderer setting) { return setting; }
std::unique_ptr<Backend> CreateRenderer(app::Renderer) { return std::make_unique<NullBackend>(); }
std::unique_ptr<Backend> CreateThreadedBackend(std::unique_ptr<Backend> inner) { return inner; }
std::unique_ptr<Backend> CreateThreadedBackend(std::unique_ptr<Backend> inner, app::Renderer) { return inner; }
}  // namespace gpu

// Stubs minimos das funcoes gpu:: que o HLE D3D8 referencia; as fontes
// gpu/texture|vertex|shaders|capture do SDK nao compilam no NDK ainda.
namespace gpu {
uint64_t Hash(const void* p, size_t n, uint64_t h) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; }
    return h;
}
bool Describe(uint32_t, TextureDesc&) { return false; }
uint32_t LinearColorFormat(uint32_t fmt) { return fmt; }
uint32_t LinearDepthFormat(uint32_t fmt) { return fmt; }
void SurfaceSize(const Surface&, uint32_t& w, uint32_t& h) { w = 640; h = 480; }
void MarkDirty(uint32_t) {}
void ParseDeclaration(VertexShader&) {}
void ApplyPixelConstants(State&, uint32_t, uint32_t) {}
void FvfInputs(uint32_t, VertexShader&) {}
void CallLog::Open(const std::filesystem::path&) {}
void CallLog::Close() {}
void CallLog::Add(const char*, ...) {}
}  // namespace gpu

namespace gpu {
bool DescribeStage(const State&, int, TextureDesc&) { return false; }
bool DescribeSurface(const Surface&, TextureDesc&) { return false; }
uint32_t LevelSize(const TextureDesc&, uint32_t) { return 0; }
uint32_t LevelOffset(const TextureDesc&, uint32_t) { return 0; }
uint32_t FaceSize(const TextureDesc&) { return 0; }
uint32_t TotalSize(const TextureDesc&) { return 0; }
void DecodeLevel(const TextureDesc&, uint32_t, uint32_t, const uint8_t*, const uint32_t*, std::vector<uint8_t>&, uint32_t&) {}
bool CopySurfaceMemory(const Surface&, const Surface&, uint32_t, uint32_t, uint32_t) { return false; }
uint64_t DirtyMarks() { return 0; }
uint64_t DirtyEpoch(uint32_t) { return 0; }
uint32_t PackColor(const std::array<float, 4>&) { return 0; }
const FormatInfo& Format(uint32_t) { static const FormatInfo f{"none", 32, false, false, false, Host::BGRA8}; return f; }
std::filesystem::path CaptureFolder(const std::string&) { return {}; }
void CapSkip(std::FILE*, uint32_t, const State&, uint32_t, uint32_t, const char*) {}
void CapPassed(std::FILE*, const std::vector<DrawSamples>&) {}
}  // namespace gpu
