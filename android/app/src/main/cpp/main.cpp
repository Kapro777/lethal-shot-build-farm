// Host nativo do bring-up. Reporta o estado real da etapa e, quando o
// subconjunto portatil do runtime XboxXBE-Recomp esta linkado, exercita
// crypto/inflate/log dele para provar execucao arm64 no aparelho.
#include <jni.h>
#include <android/log.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <unwind.h>
#include <dlfcn.h>

#define LOG_TAG "LETHALSHOT"

#ifdef LETHAL_RUNTIME_LINKED
#include "core/inflate.h"
#include "core/log.h"
#include "kernel/crypto.h"
#include "app/app.h"
#include "kernel/disc.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "core/input.h"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>

// Host Android minimo para boot.cpp/xboxkrnl.cpp do SDK: sem janela,
// sem painel, sem D3D8/Vulkan nesta etapa. O guest roda a biblioteca
// XDK recompilada; o limite aparece no log quando ela pede hardware.
namespace app {
std::filesystem::path ExeDir() { return std::filesystem::current_path(); }
bool Widescreen() { return false; }
void* Window() { return nullptr; }
void LoadUiFont(std::vector<uint8_t>) {}
void LoadUiFont(PictureFont) {}
const GameInfo kGame = {
    .title = L"Lethal Shot", .short_title = L"Lethal Shot",
    .name = L"LethalShot", .log = "lethalshot",
    .settings = "settings.toml", .splash = L"splash",
    .missing = L"Escolha o ISO/XISO do jogo.",
    .images = {{"default.xbe", "LethalShot"}},
    .options = {}, .load = nullptr, .save = nullptr, .init = nullptr,
    .loaded = nullptr, .window = nullptr, .message = nullptr,
    .ui = nullptr, .pad = nullptr, .rumble = nullptr,
    .releases = {}, .frame_aspect = nullptr, .frame_colour = nullptr,
    .language = nullptr, .hdd = nullptr, .font = nullptr,
    .picture_font = nullptr, .title_frame_rate = true,
    .keyboard = false,
};
}  // namespace app
namespace app {
Settings& Get() { static Settings s; s.renderer = Renderer::Vulkan; return s; }
Renderer DefaultRenderer() { return Renderer::Vulkan; }
void Pace(uint32_t) {}
void WaitForFocus() {}
void SplashFirstFrame() {}
bool HandingOver() { return false; }
void FinishHandover() {}
}  // namespace app
namespace dsound { uint32_t AudioFlags() { return 0; } }
// Sem controle ainda: XAPI HLE ve nenhum pad conectado (XInitDevices
// zera os registros e XInputOpen nao e chamado pelo guest sem pad).
namespace input {
Pad Poll(int) { return {}; }
void Rumble(int, uint16_t, uint16_t) {}
}  // namespace input
namespace xnet { void CloseSockets() {} }
namespace dispatch { bool Load(const std::filesystem::path& dll); }

namespace {
// SHA-1("abc") conhecido; prova que o codigo do runtime roda, nao so linka.
std::string g_selftest_detail;
bool RuntimeSelfTest() {
    uint8_t ctx[128] = {};
    uint8_t digest[20] = {};
    static const uint8_t kAbcSha1[20] = {
        0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e,
        0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d};
    crypto::ShaInit(ctx);
    crypto::ShaUpdate(ctx, reinterpret_cast<const uint8_t*>("abc"), 3);
    crypto::ShaFinal(ctx, digest);
    if (std::memcmp(digest, kAbcSha1, sizeof(digest)) != 0) { g_selftest_detail = "sha1 FALHOU"; return false; }
    g_selftest_detail = "sha1 OK";
    std::vector<uint8_t> out;
    const uint8_t empty_zlib[] = {0x78, 0x9c, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01};
    if (!core::Inflate(empty_zlib, sizeof(empty_zlib), out) || !out.empty()) { g_selftest_detail += " | inflate FALHOU"; return false; }
    g_selftest_detail += " | inflate OK";
    // Memoria guest: reserva 4 GB, commit e escrita/leitura reais.
    if (!mem::Init() || !mem::Base()) { g_selftest_detail += " | memoria guest FALHOU (reserva 4 GB)"; return false; }
    g_selftest_detail += " | memoria guest OK";
    kernel::g_base = mem::Base();
    if (!mem::Commit(0x00010000, 0x1000)) { g_selftest_detail += " | commit FALHOU"; return false; }
    g_selftest_detail += " | commit OK";
    kernel::g_base[0x00010000] = 0x42;
    bool rw = kernel::g_base[0x00010000] == 0x42 && mem::IsCommitted(0x00010000);
    g_selftest_detail += rw ? " | escrita/leitura OK" : " | escrita/leitura FALHOU";
    return rw;
}
}  // namespace
#endif

extern "C" JNIEXPORT jstring JNICALL
Java_com_kapro_lethalshot_MainActivity_nativeStatus(JNIEnv* env, jobject) {
#ifdef LETHAL_RUNTIME_LINKED
    const bool ok = RuntimeSelfTest();
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG,
                        "runtime XboxXBE-Recomp arm64 linkado, autoteste %s",
                        ok ? "OK" : "FALHOU");
    std::string status = ok
        ? "libmain.so arm64 OK | runtime XboxXBE-Recomp linkado (memoria/threads/disco/dispatch via shim POSIX) e autoteste OK"
        : "libmain.so arm64 OK | runtime linkado mas autoteste FALHOU";
    status += " [" + g_selftest_detail + "] | codigo gerado "
#ifdef LETHAL_GENERATED_LINKED
        "linkado, boot pelo ISO";
#else
        "ausente neste build";
#endif
    return env->NewStringUTF(status.c_str());
#else
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "libmain.so carregada (shell sem runtime)");
    return env->NewStringUTF(
        "libmain.so arm64 OK | shell bring-up sem runtime (spike/sdk ausente no build)");
#endif
}

#ifdef LETHAL_RUNTIME_LINKED

namespace {
char g_crash_path[512] = {};
struct Frame { void* pcs[32]; int n; };
_Unwind_Reason_Code CollectFrame(_Unwind_Context* ctx, void* arg) {
    auto* f = static_cast<Frame*>(arg);
    uintptr_t pc = _Unwind_GetIP(ctx);
    if (pc && f->n < 32) f->pcs[f->n++] = reinterpret_cast<void*>(pc);
    return _URC_NO_REASON;
}
void CrashHandler(int sig, siginfo_t* info, void*) {
    int fd = ::open(g_crash_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) {
        char buf[256];
        int len = std::snprintf(buf, sizeof(buf),
            "sinal %d (%s) fault_addr %p si_code %d\n", sig,
            sig == SIGSEGV ? "SIGSEGV" : sig == SIGBUS ? "SIGBUS" :
            sig == SIGABRT ? "SIGABRT" : sig == SIGILL ? "SIGILL" : "outro",
            info ? info->si_addr : nullptr, info ? info->si_code : 0);
        if (len > 0) { ssize_t w = ::write(fd, buf, size_t(len)); (void)w; }
        Frame f{}; _Unwind_Backtrace(CollectFrame, &f);
        for (int i = 0; i < f.n; i++) {
            Dl_info di{};
            const char* mod = "?";
            uintptr_t off = 0;
            if (dladdr(f.pcs[i], &di) && di.dli_fname) {
                mod = di.dli_fname;
                off = uintptr_t(f.pcs[i]) - uintptr_t(di.dli_fbase);
            }
            len = std::snprintf(buf, sizeof(buf), "frame %d pc %p %s+0x%lx\n", i,
                                f.pcs[i], mod, (unsigned long)off);
            if (len > 0) { ssize_t w = ::write(fd, buf, size_t(len)); (void)w; }
        }
        ::fsync(fd); ::close(fd);
    }
    std::signal(sig, SIG_DFL);
    ::raise(sig);
}
void InstallCrashHandler(const std::string& data_dir) {
    std::snprintf(g_crash_path, sizeof(g_crash_path), "%s/crash.log", data_dir.c_str());
    struct sigaction sa{};
    sa.sa_sigaction = CrashHandler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    for (int sig : {SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE})
        sigaction(sig, &sa, nullptr);
}
}  // namespace

namespace {
std::atomic<bool> g_boot_started{false};
std::string g_boot_log_path;
std::string Stage(const char* step, bool ok, const std::string& detail) {
    std::string line = std::string("boot[") + step + "] " + (ok ? "OK" : "FALHOU") +
                       (detail.empty() ? "" : ": " + detail);
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "%s", line.c_str());
    if (ok) LOGI("%s", line.c_str()); else LOGE("%s", line.c_str());
    logx::Flush();
    return line;
}
}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_kapro_lethalshot_MainActivity_nativeBoot(JNIEnv* env, jobject, jint fd,
                                                  jstring data_dir_j) {
    const char* raw = env->GetStringUTFChars(data_dir_j, nullptr);
    std::string data_dir = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(data_dir_j, raw);
    if (g_boot_started.exchange(true))
        return env->NewStringUTF("boot[host] ja iniciado neste processo; feche e reabra o app para tentar de novo");
    InstallCrashHandler(data_dir);
    logx::Init(data_dir + "/logs", "lethalshot", false);
    g_boot_log_path = logx::Path();
    std::string out = Stage("host", true, "log do runtime em logs/lethalshot_*.log");
#ifndef LETHAL_GENERATED_LINKED
    out += "\n" + Stage("codigo-gerado", false, "ausente neste build");
    return env->NewStringUTF(out.c_str());
#else
    out += "\n" + Stage("codigo-gerado", true, "linkado estaticamente no libmain.so");
    if (!dispatch::Load("")) {
        out += "\n" + Stage("tabelas", false, "X86FuncMappings nao resolvidas via RTLD_DEFAULT");
        return env->NewStringUTF(out.c_str());
    }
    out += "\n" + Stage("tabelas", true, "dispatch resolvido sem DLL PE");
    auto disc = std::make_unique<kernel::Disc>();
    std::string err;
    std::string fd_path = "/proc/self/fd/" + std::to_string(fd);
    if (!disc->Open(fd_path, err)) {
        // errno do shim (dup/open), sem caminho real do arquivo.
        DWORD e = GetLastError();
        out += "\n" + Stage("iso", false, err + " (errno " + std::to_string(e) +
                            ": " + std::strerror(int(e)) + ", fd " +
                            std::to_string(fd) + ")");
        return env->NewStringUTF(out.c_str());
    }
    std::vector<uint8_t> xbe;
    if (!disc->Load("default.xbe", xbe)) {
        out += "\n" + Stage("iso", false, "default.xbe nao lido da imagem");
        return env->NewStringUTF(out.c_str());
    }
    out += "\n" + Stage("iso", true, "montado, default.xbe lido (" +
                        std::to_string(xbe.size()) + " bytes)");
    kernel::MountDisc(std::move(disc));
    // Filesystem guest: E:\\TDATA e E:\\UDATA do titulo precisam existir
    // antes do entry, como no console; MountDefaults cria as raizes
    // C/E/X/Y/Z e partition0/6/7.
    {
        std::error_code ec;
        for (const char* sub : {"E/TDATA/54430004", "E/UDATA/54430004",
                                "C", "X", "Y", "Z", "partition0", "F", "G"})
            std::filesystem::create_directories(
                std::filesystem::path(data_dir) / sub, ec);
    }
    // MMIO do console (GPU NV2A 0xFD000000, APU etc.): regiao dummy
    // gravavel para codigo recompilado que ainda acessa hardware direto
    // nao derrubar o processo; o HLE D3D8 cobre o caminho principal.
    mem::Commit(0xFD000000, 0x03000000);
    bool ok = kernel::Boot(std::move(xbe), "default.xbe", data_dir + "/game", data_dir);
    out += "\n" + Stage("entry", ok, ok ? "thread do guest iniciada; arquivos abertos aparecem no log do runtime"
                                        : "kernel::Boot recusou, detalhe no log do runtime");
    return env->NewStringUTF(out.c_str());
#endif
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kapro_lethalshot_MainActivity_nativeBootLog(JNIEnv* env, jobject,
                                                     jstring data_dir_j) {
    const char* raw = env->GetStringUTFChars(data_dir_j, nullptr);
    std::string data_dir = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(data_dir_j, raw);
    logx::Flush();
    std::string path = g_boot_log_path;
    if (path.empty()) {
        // sessao anterior (ex.: crash no guest): o log mais recente
        std::error_code ec;
        std::filesystem::file_time_type best{};
        for (auto& e : std::filesystem::directory_iterator(data_dir + "/logs", ec)) {
            auto t = e.last_write_time(ec);
            if (path.empty() || t > best) { best = t; path = e.path().string(); }
        }
    }
    std::ifstream f(path);
    if (!f) return env->NewStringUTF("");
    std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    constexpr size_t kMax = 24000;
    if (all.size() > kMax) all = "...(inicio cortado)\n" + all.substr(all.size() - kMax);
    return env->NewStringUTF(all.c_str());
}
#endif
