cmake_minimum_required(VERSION 3.22)
project(lethalshot_android LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# libmain.so: host Android. O workflow lethal-android faz checkout do
# XboxXBE-Recomp fixado em spike/sdk antes do Gradle. Memoria, threads,
# disco e dispatch do SDK compilam com o shim Win32->POSIX nosso em
# posix/ (win32_shim.h; windows.h e so wrapper, porque o nome colide
# com o Windows SDK no runner). boot.cpp fica fora: kernel::g_base e
# app::ExeDir sao definidos no host Android. Sem SDK, shell puro.
get_filename_component(LETHAL_SDK_DIR
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../spike/sdk ABSOLUTE)
set(LETHAL_RUNTIME_SOURCES)
if(EXISTS ${LETHAL_SDK_DIR}/runtime/core/log.cpp)
    set(LETHAL_RUNTIME_SOURCES
        ${LETHAL_SDK_DIR}/runtime/core/log.cpp
        ${LETHAL_SDK_DIR}/runtime/core/inflate.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/ordinals.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/crypto.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/memory.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/threads.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/disc.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/state.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/objects.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/guest_time.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/rtl.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/files.cpp
        ${LETHAL_SDK_DIR}/runtime/cpu/dispatch.cpp
        posix/win32_posix.cpp)
    message(STATUS "XboxXBE-Recomp runtime: ${LETHAL_SDK_DIR}")
else()
    message(WARNING "spike/sdk ausente: libmain.so sem runtime (shell)")
endif()

add_library(main SHARED main.cpp ${LETHAL_RUNTIME_SOURCES})
if(LETHAL_RUNTIME_SOURCES)
    target_include_directories(main PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/posix
        ${LETHAL_SDK_DIR}/runtime)
    target_compile_definitions(main PRIVATE LETHAL_RUNTIME_LINKED=1)
    target_compile_options(main PRIVATE
        -include ${CMAKE_CURRENT_SOURCE_DIR}/posix/win32_shim.h)
endif()

target_compile_options(main PRIVATE -O2 -fsigned-char -fno-strict-aliasing)
target_link_options(main PRIVATE -Wl,-z,max-page-size=16384)
target_link_libraries(main android log vulkan dl)
