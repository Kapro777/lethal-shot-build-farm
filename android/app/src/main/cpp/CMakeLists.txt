cmake_minimum_required(VERSION 3.22)
project(lethalshot_android LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# libmain.so: host Android. O workflow lethal-android faz checkout do
# XboxXBE-Recomp fixado em spike/sdk antes do Gradle; quando presente,
# compilamos para arm64 o subconjunto portatil do runtime (log, inflate,
# ordinais do kernel e crypto) e linkamos estaticamente no libmain.so.
# E a primeira prova runtime-arm64 -> libmain.so; memoria/threads/disc/
# dispatch ainda sao Windows-only no SDK e entram com patches POSIX
# proprios nas proximas iteracoes. Sem SDK (build local), shell puro.
get_filename_component(LETHAL_SDK_DIR
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../spike/sdk ABSOLUTE)
set(LETHAL_RUNTIME_SOURCES)
if(EXISTS ${LETHAL_SDK_DIR}/runtime/core/log.cpp)
    # Memoria, threads, disco e dispatch entram com o shim Win32->POSIX
    # nosso em posix/ (windows.h/intrin.h/win32_posix.cpp), junto dos
    # modulos do kernel que eles puxam. boot.cpp (janela Windows) fica
    # fora: g_base e app::ExeDir sao definidos no host Android.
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
    message(STATUS "XboxXBE-Recomp runtime subset: ${LETHAL_SDK_DIR}")
else()
    message(WARNING "spike/sdk ausente: libmain.so sem runtime (shell)")
endif()

add_library(runtime_posix OBJECT ${LETHAL_RUNTIME_SOURCES})
add_library(main SHARED main.cpp
    ${LETHAL_SDK_DIR}/runtime/core/log.cpp
    ${LETHAL_SDK_DIR}/runtime/core/inflate.cpp
    ${LETHAL_SDK_DIR}/runtime/kernel/ordinals.cpp
    ${LETHAL_SDK_DIR}/runtime/kernel/crypto.cpp)
if(LETHAL_RUNTIME_SOURCES)
    # generated/game (image_symbols.h do scan) antes do stub em posix/.
    target_include_directories(runtime_posix PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/posix
        ${LETHAL_SDK_DIR}/runtime)
    target_compile_options(runtime_posix PRIVATE
        -include ${CMAKE_CURRENT_SOURCE_DIR}/posix/windows.h)
    target_include_directories(main PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/posix
        ${LETHAL_SDK_DIR}/runtime)
    target_compile_definitions(main PRIVATE LETHAL_RUNTIME_LINKED=1)
    target_compile_options(main PRIVATE
        -include ${CMAKE_CURRENT_SOURCE_DIR}/posix/windows.h)
endif()

target_compile_options(main PRIVATE -O2 -fsigned-char -fno-strict-aliasing)
target_link_options(main PRIVATE -Wl,-z,max-page-size=16384)
target_link_libraries(main android log vulkan dl)

# Etapa 0.4: shim POSIX linkado (ver posix/).
# diagnostico CI
# diagnostico 2

add_dependencies(main runtime_posix)
