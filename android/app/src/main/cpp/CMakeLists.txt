cmake_minimum_required(VERSION 3.22)
project(lethalshot_android LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# libmain.so: host Android. Nesta etapa e o shell de bring-up
# (status/log); runtime XboxXBE-Recomp + codigo gerado entram aqui
# nas proximas iteracoes, linkados estaticamente como no modelo
# provado pelo Black-Android (MIT), nunca como DLL de primeiro start.
add_library(main SHARED main.cpp)

target_compile_options(main PRIVATE -O2 -fsigned-char -fno-strict-aliasing)
target_link_options(main PRIVATE -Wl,-z,max-page-size=16384)
target_link_libraries(main android log vulkan)
