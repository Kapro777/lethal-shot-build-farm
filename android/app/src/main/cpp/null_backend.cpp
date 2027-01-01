// Backend grafico nulo temporario: o HLE D3D8 do SDK substitui a
// biblioteca recompilada (que escreve direto nos registradores NV2A em
// 0xFD000000 e crasha sem hardware), mas ainda nao desenha nada.
// Present so conta frames e registra no log; o backend Vulkan Android
// de verdade e o proximo bloco.
#include "gpu/backend.h"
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
