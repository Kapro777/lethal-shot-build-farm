// Host nativo do bring-up. Reporta o estado real da etapa e, quando o
// subconjunto portatil do runtime XboxXBE-Recomp esta linkado, exercita
// crypto/inflate/log dele para provar execucao arm64 no aparelho.
#include <jni.h>
#include <android/log.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#define LOG_TAG "LETHALSHOT"

#ifdef LETHAL_RUNTIME_LINKED
#include "core/inflate.h"
#include "core/log.h"
#include "kernel/crypto.h"
#include "kernel/memory.h"
#include <filesystem>

// kernel/boot.cpp e Windows-only; o host Android define o que os
// modulos linkados precisam dele.
namespace kernel { uint8_t* g_base = nullptr; }
namespace app {
std::filesystem::path ExeDir() { return std::filesystem::current_path(); }
}  // namespace app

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
    status += " [" + g_selftest_detail + "] | boot ainda nao";
    return env->NewStringUTF(status.c_str());
#else
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "libmain.so carregada (shell sem runtime)");
    return env->NewStringUTF(
        "libmain.so arm64 OK | shell bring-up sem runtime (spike/sdk ausente no build)");
#endif
}
