# Spike Lethal Shot sobre o XboxXBE-Recomp (SDK em ./sdk no runner).
# Estrutura minima nossa; a API usada (add_xbe_scan/add_xbe_image/
# xbe_config_value) e a documentada no README/template do SDK (MIT).
cmake_minimum_required(VERSION 3.25)
project(lethal_spike LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/sdk)
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBE-Recomp/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBE-Recomp)
else()
    message(FATAL_ERROR "SDK nao encontrado: coloque o XboxXBE-Recomp em spike/sdk")
endif()
include(${SDK}/cmake/XbeRecomp.cmake)

file(GLOB XBE_HOST_SOURCES CONFIGURE_DEPENDS src/*/*.cpp)
list(FILTER XBE_HOST_SOURCES EXCLUDE REGEX "/src/game/")

if(GAME_XBE)
    add_xbe_scan(${GAME_XBE} game.toml)
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/game.toml)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config/game.toml)
    file(STRINGS config/game.toml GAME_SYMBOLS REGEX "^\\[symbols\\]")
endif()
if(NOT GAME_SYMBOLS)
    message(STATUS "config/game.toml ainda nao escaneado: rode o target symbols")
    return()
endif()

xbe_config_value(GAME_PATH game.toml path)
xbe_config_value(GAME_LIBRARY game.toml library)
xbe_config_value(GAME_TITLE game.toml title_name)
xbe_config_value(GAME_PARTITIONS game.toml partitions)
get_filename_component(GAME_XBE "${GAME_PATH}" NAME)
get_filename_component(GAME_EXE "${GAME_LIBRARY}" NAME_WLE)

file(WRITE ${CMAKE_BINARY_DIR}/game_exe.txt "${GAME_EXE}\n")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/names/game_names.h @ONLY CONTENT
"#define GAME_TITLE \"@GAME_TITLE@\"\n#define GAME_EXE \"@GAME_EXE@\"\n#define GAME_XBE \"@GAME_XBE@\"\n")

add_xbe_image(${GAME_EXE} ${GAME_XBE} game.toml ${GAME_PARTITIONS} game)
target_include_directories(${GAME_EXE} PRIVATE ${CMAKE_BINARY_DIR}/names)

# O FetchContent baixa dependencias (ex.: SDL3) que trazem um
# gradle-wrapper.jar de exemplo. Sem remover esse jar ao fim do build,
# o setup-gradle da etapa Android valida o workspace inteiro e falha
# com wrapper desconhecido antes de compilar o APK.
add_custom_command(TARGET ${GAME_EXE} POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -DLETHAL_DEPS_DIR=${CMAKE_BINARY_DIR}/_deps
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/remove-downloaded-gradle-wrappers.cmake
    COMMENT "Removendo wrappers Gradle baixados com dependencias"
    VERBATIM
)
