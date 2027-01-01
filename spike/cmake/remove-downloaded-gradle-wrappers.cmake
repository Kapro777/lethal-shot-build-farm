# Dependencias baixadas pelo FetchContent (ex.: SDL3) podem trazer um
# projeto Android de exemplo com gradle-wrapper.jar proprio. O passo
# setup-gradle do CI valida todos os wrappers do workspace e rejeita
# esse jar desconhecido, embora ele nao faca parte do nosso build.
# Remover os wrappers baixados apos o build do spike mantem o workspace
# limpo para a etapa Android sem tocar no workflow.
if(NOT DEFINED LETHAL_DEPS_DIR)
    message(FATAL_ERROR "LETHAL_DEPS_DIR nao definido")
endif()

file(GLOB_RECURSE LETHAL_DOWNLOADED_WRAPPERS
    "${LETHAL_DEPS_DIR}/*/gradle/wrapper/gradle-wrapper.jar"
    "${LETHAL_DEPS_DIR}/*/*/gradle/wrapper/gradle-wrapper.jar"
)
foreach(LETHAL_WRAPPER IN LISTS LETHAL_DOWNLOADED_WRAPPERS)
    file(REMOVE "${LETHAL_WRAPPER}")
    message(STATUS "removido wrapper Gradle baixado: ${LETHAL_WRAPPER}")
endforeach()
