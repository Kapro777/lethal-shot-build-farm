// Implementacao POSIX do shim em windows.h (ver comentario la).
#include "win32_shim.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <string>
#include <map>
#include <mutex>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

namespace {
struct Mapping { int fd; size_t size; };
struct ThreadHandle { pthread_t thread; };
thread_local DWORD g_last_error = 0;
std::mutex g_regions_lock;
std::map<void*, size_t> g_regions;
std::string Narrow(PCWSTR w) {
    std::string s;
    if (w) for (; *w; ++w) s += (*w < 128) ? char(*w) : '?';
    return s;
}
}  // namespace

extern "C" {

void* VirtualAlloc(void* addr, size_t size, DWORD type, DWORD protect) {
    if (type & MEM_COMMIT) {
        // Commit dentro de reserva existente: so muda protecao.
        if (mprotect(addr, size, PROT_READ | PROT_WRITE) != 0) return nullptr;
        return addr;
    }
    int prot = (protect == PAGE_NOACCESS) ? PROT_NONE : PROT_READ | PROT_WRITE;
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    if (addr) flags |= MAP_FIXED_NOREPLACE;
    void* p = mmap(addr, size, prot, flags, -1, 0);
    if (p == MAP_FAILED) { g_last_error = DWORD(errno); return nullptr; }
    std::lock_guard<std::mutex> lock(g_regions_lock);
    g_regions[p] = size;
    return p;
}

BOOL VirtualFree(void* addr, size_t size, DWORD type) {
    if (type & MEM_DECOMMIT) {
        madvise(addr, size, MADV_DONTNEED);
        return mprotect(addr, size, PROT_NONE) == 0;
    }
    // MEM_RELEASE com size 0 libera a reserva inteira pela base. O
    // tamanho vem do registro das reservas: sem munmap real, a sonda
    // de 4 GB do mem::Init continua mapeada e os cortes seguintes,
    // com MAP_FIXED_NOREPLACE, falham todos no Android.
    if (size == 0) {
        std::lock_guard<std::mutex> lock(g_regions_lock);
        auto it = g_regions.find(addr);
        if (it == g_regions.end()) return TRUE;
        size = it->second;
        g_regions.erase(it);
    }
    return munmap(addr, size) == 0;
}

HANDLE CreateFileMappingW(HANDLE, void*, DWORD, DWORD size_high, DWORD size_low, PCWSTR) {
    size_t size = (size_t(size_high) << 32) | size_low;
    // memfd via syscall: a bionic so expoe memfd_create na API 30 e o
    // minSdk e 29, mas a syscall existe desde o kernel 3.17. tmpfile
    // nao serve no Android: nao ha /tmp gravavel para o app.
    int fd = -1;
#ifdef SYS_memfd_create
    fd = int(syscall(SYS_memfd_create, "lethal-ram", 0));
#endif
    if (fd < 0) {
        std::FILE* tmp = std::tmpfile();
        if (!tmp) { g_last_error = DWORD(errno); return nullptr; }
        fd = fileno(tmp);
    }
    if (fd < 0 || ftruncate(fd, off_t(size)) != 0) {
        g_last_error = DWORD(errno);
        return nullptr;
    }
    return new Mapping{fd, size};
}

void* MapViewOfFileEx(HANDLE mapping, DWORD, DWORD, DWORD, size_t size, void* addr) {
    auto* m = static_cast<Mapping*>(mapping);
    void* p = mmap(addr, size, PROT_READ | PROT_WRITE,
                   MAP_SHARED | MAP_FIXED, m->fd, 0);
    if (p == MAP_FAILED) { g_last_error = DWORD(errno); return nullptr; }
    std::lock_guard<std::mutex> lock(g_regions_lock);
    g_regions[p] = size;
    return p;
}

BOOL UnmapViewOfFile(const void* addr) {
    std::lock_guard<std::mutex> lock(g_regions_lock);
    auto it = g_regions.find(const_cast<void*>(addr));
    if (it == g_regions.end()) return TRUE;
    size_t size = it->second;
    g_regions.erase(it);
    return munmap(const_cast<void*>(addr), size) == 0;
}

HANDLE CreateThread(void*, size_t stack, LPTHREAD_START_ROUTINE fn,
                    void* param, DWORD, DWORD*) {
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    if (stack) pthread_attr_setstacksize(&attr, stack);
    struct Start { LPTHREAD_START_ROUTINE fn; void* param; };
    auto* start = new Start{fn, param};
    auto* h = new ThreadHandle{};
    int rc = pthread_create(&h->thread, &attr,
        [](void* p) -> void* {
            auto* s = static_cast<Start*>(p);
            s->fn(s->param);
            delete s;
            return nullptr;
        }, start);
    pthread_attr_destroy(&attr);
    if (rc != 0) { delete start; delete h; return nullptr; }
    pthread_detach(h->thread);
    return h;
}

void ExitThread(DWORD) { pthread_exit(nullptr); }
HANDLE GetCurrentThread() { return nullptr; }

BOOL CloseHandle(HANDLE h) {
    if (!h || h == INVALID_HANDLE_VALUE) return FALSE;
    if (uintptr_t(h) < 65536) return close(int(intptr_t(h))) == 0;  // fd cru (disc)
    delete static_cast<ThreadHandle*>(h);
    return TRUE;
}

HANDLE CreateEventW(void*, BOOL, BOOL, PCWSTR) {
    return new ThreadHandle{};  // leitura sincrona nao espera evento
}

HANDLE CreateFileW(PCWSTR path, DWORD, DWORD, void*, DWORD, DWORD, HANDLE) {
    int fd = open(Narrow(path).c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) g_last_error = DWORD(errno);
    return fd < 0 ? INVALID_HANDLE_VALUE : HANDLE(intptr_t(fd));
}

BOOL ReadFile(HANDLE file, void* buf, DWORD len, DWORD* got, OVERLAPPED* o) {
    off_t at = o ? off_t((uint64_t(o->OffsetHigh) << 32) | o->Offset) : 0;
    ssize_t n = pread(int(intptr_t(file)), buf, len, at);
    if (n < 0) { g_last_error = DWORD(errno); return FALSE; }
    if (got) *got = DWORD(n);
    if (o) o->Internal = uintptr_t(n);
    return TRUE;
}

BOOL GetOverlappedResult(HANDLE, OVERLAPPED* o, DWORD* got, BOOL) {
    if (got) *got = DWORD(o->Internal);
    return TRUE;
}

DWORD GetLastError() { return g_last_error; }

HMODULE LoadLibraryW(PCWSTR path) {
    std::string p = Narrow(path);
    if (p.empty()) return HMODULE(intptr_t(1));  // codigo gerado estatico
    return dlopen(p.c_str(), RTLD_NOW | RTLD_LOCAL);
}

HMODULE GetModuleHandleW(PCWSTR) { return nullptr; }

FARPROC GetProcAddress(HMODULE module, const char* name) {
    // Sem modulo: tabelas do codigo gerado linkadas estaticamente no
    // libmain.so aparecem via RTLD_DEFAULT quando exportadas.
    void* p = dlsym(module && module != HMODULE(intptr_t(1)) ? module : RTLD_DEFAULT, name);
    return reinterpret_cast<FARPROC>(p);
}

void OutputDebugStringA(const char* text) {
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "LETHALSHOT", "%s", text);
#else
    (void)text;
#endif
}

}  // extern "C"

HANDLE CreateFileW(const char* path, DWORD, DWORD, void*, DWORD, DWORD, HANDLE) {
    // ISO do seletor do Android chega como /proc/self/fd/N. Reabrir
    // esse caminho resolve para o caminho real do arquivo, que o
    // scoped storage nega ao app (EACCES): a permissao concedida e
    // sobre o fd, nao sobre o caminho. dup() usa o fd ja concedido.
    static const char kFdPrefix[] = "/proc/self/fd/";
    if (path && std::strncmp(path, kFdPrefix, sizeof(kFdPrefix) - 1) == 0) {
        char* end = nullptr;
        long src = std::strtol(path + sizeof(kFdPrefix) - 1, &end, 10);
        if (end && *end == '\0' && src >= 0) {
            int fd = fcntl(int(src), F_DUPFD_CLOEXEC, 0);
            if (fd < 0) { g_last_error = DWORD(errno); return INVALID_HANDLE_VALUE; }
            return HANDLE(intptr_t(fd));
        }
    }
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) g_last_error = DWORD(errno);
    return fd < 0 ? INVALID_HANDLE_VALUE : HANDLE(intptr_t(fd));
}
HMODULE LoadLibraryW(const char* path) {
    if (!path || !*path) return HMODULE(intptr_t(1));
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
}
