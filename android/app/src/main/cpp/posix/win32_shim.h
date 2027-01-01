// Shim Win32 minimo sobre POSIX, nosso, para compilar no Android os
// modulos do runtime XboxXBE-Recomp (MIT) que ainda sao Windows-only:
// kernel/memory, kernel/threads, kernel/disc e cpu/dispatch. So cobre
// a superficie que esses quatro arquivos usam; nao e uma camada geral.
#pragma once
#include <cstddef>
#include <cstdint>

#define WINAPI
#define __declspec(x)
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define PAGE_NOACCESS 0x01
#define PAGE_READWRITE 0x04
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_DECOMMIT 0x4000
#define MEM_RELEASE 0x8000
#define MEM_PRIVATE 0x20000
#define FILE_MAP_ALL_ACCESS 0xF001F
#define GENERIC_READ 0x80000000u
#define FILE_SHARE_READ 0x1
#define OPEN_EXISTING 3
#define FILE_FLAG_OVERLAPPED 0x40000000
#define ERROR_IO_PENDING 997
#define STACK_SIZE_PARAM_IS_A_RESERVATION 0x10000

using BOOL = int;
using DWORD = uint32_t;
using HRESULT = int32_t;
using HANDLE = void*;
using HMODULE = void*;
using LPVOID = void*;
using PCWSTR = const wchar_t*;
using FARPROC = void (*)();

struct OVERLAPPED {
    uintptr_t Internal = 0;
    uintptr_t InternalHigh = 0;
    union {
        struct { DWORD Offset; DWORD OffsetHigh; };
        void* Pointer;
    };
    HANDLE hEvent = nullptr;
};

using LPTHREAD_START_ROUTINE = DWORD (*)(void*);

extern "C" {
void* VirtualAlloc(void* addr, size_t size, DWORD type, DWORD protect);
BOOL VirtualFree(void* addr, size_t size, DWORD type);
HANDLE CreateFileMappingW(HANDLE file, void* attrs, DWORD protect,
                          DWORD size_high, DWORD size_low, PCWSTR name);
void* MapViewOfFileEx(HANDLE mapping, DWORD access, DWORD off_high,
                      DWORD off_low, size_t size, void* addr);
BOOL UnmapViewOfFile(const void* addr);
HANDLE CreateThread(void* attrs, size_t stack, LPTHREAD_START_ROUTINE fn,
                    void* param, DWORD flags, DWORD* id);
void ExitThread(DWORD code);
HANDLE GetCurrentThread();
BOOL CloseHandle(HANDLE h);
HANDLE CreateEventW(void* attrs, BOOL manual, BOOL initial, PCWSTR name);
HANDLE CreateFileW(PCWSTR path, DWORD access, DWORD share, void* attrs,
                   DWORD disposition, DWORD flags, HANDLE templ);
BOOL ReadFile(HANDLE file, void* buf, DWORD len, DWORD* got, OVERLAPPED* o);
BOOL GetOverlappedResult(HANDLE file, OVERLAPPED* o, DWORD* got, BOOL wait);
DWORD GetLastError();
HMODULE LoadLibraryW(PCWSTR path);
HMODULE GetModuleHandleW(PCWSTR name);
FARPROC GetProcAddress(HMODULE module, const char* name);
void OutputDebugStringA(const char* text);
}
// Caminhos std::filesystem sao char no POSIX, wchar no Windows.
HANDLE CreateFileW(const char* path, DWORD access, DWORD share, void* attrs,
                   DWORD disposition, DWORD flags, HANDLE templ);
HMODULE LoadLibraryW(const char* path);
#define OutputDebugString OutputDebugStringA

// CRT do MSVC usado por kernel/state e kernel/files.
#include <cstdio>
static inline std::FILE* _wfopen(const char* path, const wchar_t*) {
    return std::fopen(path, "w");
}
static inline int _fseeki64(std::FILE* f, int64_t pos, int whence) {
    return fseeko(f, off_t(pos), whence);
}

// boot.cpp: janela/relaunch Windows nao existem no Android; stubs
// honestos (sem janela, CreateProcess falha e o log registra).
using HWND = void*;
struct RECT { long left = 0, top = 0, right = 0, bottom = 0; };
#ifndef MAX_PATH
#define MAX_PATH 260
#endif
#define CREATE_SUSPENDED 0x4
struct STARTUPINFOW { DWORD cb = 0; };
struct PROCESS_INFORMATION {
    HANDLE hProcess = nullptr;
    HANDLE hThread = nullptr;
    DWORD dwProcessId = 0;
    DWORD dwThreadId = 0;
};
extern "C" {
static inline BOOL IsIconic(HWND) { return FALSE; }
static inline BOOL GetWindowRect(HWND, RECT*) { return FALSE; }
static inline DWORD GetModuleFileNameW(void*, wchar_t* buf, DWORD n) {
    if (n) buf[0] = 0;
    return 0;
}
static inline wchar_t* GetCommandLineW() {
    static wchar_t empty[] = L"";
    return empty;
}
static inline BOOL CreateProcessW(const wchar_t*, wchar_t*, void*, void*, BOOL,
                                  DWORD, void*, const wchar_t*,
                                  STARTUPINFOW*, PROCESS_INFORMATION*) {
    return FALSE;
}
static inline BOOL AllowSetForegroundWindow(DWORD) { return FALSE; }
static inline DWORD ResumeThread(HANDLE) { return 0; }
static inline DWORD WaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD) {
    return 0xFFFFFFFFu;
}
}
// Stubs para o HLE D3D8 do SDK no Android.
extern "C" {
static inline const wchar_t* _wgetenv(const wchar_t*) { return nullptr; }
static inline int MessageBoxW(void*, const wchar_t*, const wchar_t*, unsigned) { return 0; }
}
#ifndef MB_ICONERROR
#define MB_ICONERROR 0x10
#define MB_TOPMOST 0x40000
#endif

struct SYSTEMTIME { unsigned short wYear=2027,wMonth=1,wDayOfWeek=0,wDay=1,wHour=0,wMinute=0,wSecond=0,wMilliseconds=0; };
static inline void GetLocalTime(SYSTEMTIME*) {}
