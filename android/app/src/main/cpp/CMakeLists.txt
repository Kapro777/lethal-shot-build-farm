cmake_minimum_required(VERSION 3.22)
project(lethalshot_android LANGUAGES C CXX)
set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE "${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/posix/compile_wrapper.cmake --")
set_property(GLOBAL PROPERTY RULE_LAUNCH_LINK "${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/posix/compile_wrapper.cmake --")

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
    # files.cpp do SDK mapeia partition1..5, mas a XAPILIB recompilada
    # abre \Device\Harddisk0\partition0 para ler a tabela de particoes
    # ao montar a utility drive; sem o device ela pede para sair
    # (HalReturnToFirmware). Compilamos uma copia com partition0/6/7
    # mapeadas para pastas do app, sem tocar no checkout do SDK.
    file(READ ${LETHAL_SDK_DIR}/runtime/kernel/files.cpp LETHAL_FILES_CPP)
    string(REPLACE
        "g_devices[\"\\\\DEVICE\\\\HARDDISK0\\\\PARTITION1\"] = d / \"E\";"
        "g_devices[\"\\\\DEVICE\\\\HARDDISK0\\\\PARTITION0\"] = d / \"partition0\";\n    g_devices[\"\\\\DEVICE\\\\HARDDISK0\\\\PARTITION1\"] = d / \"E\";\n    g_devices[\"\\\\DEVICE\\\\HARDDISK0\\\\PARTITION6\"] = d / \"F\";\n    g_devices[\"\\\\DEVICE\\\\HARDDISK0\\\\PARTITION7\"] = d / \"G\";"
        LETHAL_FILES_CPP "${LETHAL_FILES_CPP}")
    if(NOT LETHAL_FILES_CPP MATCHES "PARTITION0")
        message(FATAL_ERROR "patch partition0 nao aplicou em files.cpp do SDK")
    endif()
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/patched)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/patched/files.cpp "${LETHAL_FILES_CPP}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${LETHAL_SDK_DIR}/runtime/kernel/files.cpp)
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
        ${CMAKE_CURRENT_BINARY_DIR}/patched/files.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/boot.cpp
        ${LETHAL_SDK_DIR}/runtime/kernel/xboxkrnl.cpp
        ${LETHAL_SDK_DIR}/runtime/cpu/dispatch.cpp
        posix/win32_posix.cpp)
    message(STATUS "XboxXBE-Recomp runtime: ${LETHAL_SDK_DIR}")
else()
    message(WARNING "spike/sdk ausente: libmain.so sem runtime (shell)")
endif()

# Codigo gerado da recompilacao (spike/generated/game), produzido no
# runner pelo passo scan+recompilar antes do Gradle. Linkado
# estaticamente no libmain.so, sem DLL PE: as tabelas X86* sao
# resolvidas via RTLD_DEFAULT pelo shim POSIX. Nunca entra no repo.
get_filename_component(LETHAL_GEN_DIR
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../spike/generated/game ABSOLUTE)
file(GLOB LETHAL_GEN_SOURCES ${LETHAL_GEN_DIR}/*.cpp)
if(LETHAL_GEN_SOURCES AND LETHAL_RUNTIME_SOURCES)
    # HLE da XAPI e do D3D8 do SDK: sem o D3D8, a biblioteca
    # recompilada escreve nos registradores NV2A (0xFD000000) e crasha.
    # O backend grafico e nulo por enquanto (null_backend.cpp).
    # HLE da XAPI do SDK: XMountUtilityDrive/XInitDevices/XInput*
    # substituem a biblioteca recompilada, que abriria partition0 para
    # ler a tabela de particoes e sairia sem ela. Precisa do
    # image_symbols.h real do codigo gerado, por isso so com GEN.
    list(APPEND LETHAL_RUNTIME_SOURCES ${LETHAL_SDK_DIR}/runtime/xdk/xapi.cpp
        ${LETHAL_SDK_DIR}/runtime/xdk/d3d8.cpp
        null_backend.cpp)
endif()
if(LETHAL_GEN_SOURCES)
    message(STATUS "codigo gerado linkado: ${LETHAL_GEN_DIR}")
else()
    message(WARNING "spike/generated/game ausente: sem codigo gerado")
endif()

foreach(src IN ITEMS
    ${LETHAL_SDK_DIR}/runtime/xdk/d3d8.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/null_backend.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp)
    try_compile(LETHAL_OK ${CMAKE_CURRENT_BINARY_DIR}/check
        SOURCES ${src}
        CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${LETHAL_GEN_DIR};${CMAKE_CURRENT_SOURCE_DIR}/posix;${LETHAL_SDK_DIR}/runtime"
        COMPILE_DEFINITIONS -include ${CMAKE_CURRENT_SOURCE_DIR}/posix/win32_shim.h -DLETHAL_RUNTIME_LINKED=1 -DLETHAL_GENERATED_LINKED=1
        OUTPUT_VARIABLE LETHAL_LOG)
    if(NOT LETHAL_OK)
        string(SUBSTRING "${LETHAL_LOG}" 0 3000 LETHAL_LOG_SHORT)
        message(FATAL_ERROR "FONTE ${src} FALHOU: ${LETHAL_LOG_SHORT}")
    endif()
endforeach()
add_library(main SHARED main.cpp ${LETHAL_RUNTIME_SOURCES} ${LETHAL_GEN_SOURCES})
if(LETHAL_RUNTIME_SOURCES)
    # GEN antes de posix: image_symbols.h real vence o stub de posix/
    target_include_directories(main PRIVATE
        ${LETHAL_GEN_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/posix
        ${LETHAL_SDK_DIR}/runtime)
    target_compile_definitions(main PRIVATE LETHAL_RUNTIME_LINKED=1)
    target_compile_options(main PRIVATE
        -include ${CMAKE_CURRENT_SOURCE_DIR}/posix/win32_shim.h -UNDEBUG)
    if(LETHAL_GEN_SOURCES)
        target_compile_definitions(main PRIVATE LETHAL_GENERATED_LINKED=1)
        set_source_files_properties(${LETHAL_GEN_SOURCES} PROPERTIES
            COMPILE_OPTIONS "-O2;-w;-fno-strict-aliasing;-include;${CMAKE_CURRENT_SOURCE_DIR}/posix/generated_elf.h")
        target_link_options(main PRIVATE
            -Wl,--export-dynamic-symbol=X86FuncMappings
            -Wl,--export-dynamic-symbol=X86Continuations
            -Wl,--export-dynamic-symbol=X86CodeBase
            -Wl,--export-dynamic-symbol=X86CodeEnd
            -Wl,--export-dynamic-symbol=X86EntryPoint
            -Wl,--export-dynamic-symbol=X86Symbols)
    endif()
endif()

target_compile_options(main PRIVATE -O2 -fsigned-char -fno-strict-aliasing)
target_link_options(main PRIVATE -Wl,-z,max-page-size=16384)
target_link_libraries(main android log vulkan dl)
