cmake_minimum_required(VERSION 3.16)

project(projeto1 LANGUAGES CXX)

# std::byte (usado no protocolo) exige C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# gera compile_commands.json -> clangd/zed completam os includes sozinhos
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# os executaveis de teste saem na raiz do repo (./checkFileSize), nao em build/
# a libcommon.a continua dentro de build/, que e lixo de build
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}")
foreach(config IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config} "${CMAKE_SOURCE_DIR}")
endforeach()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# Biblioteca com o codigo compartilhado.
# Por enquanto so common/infra, porque common/protocol/packet_factory.cpp ainda
# nao compila (include inexistente + corpo vazio). Quando ele compilar, troque
# o glob de baixo por "${CMAKE_CURRENT_SOURCE_DIR}/common/*.cpp".
# ---------------------------------------------------------------------------
file(GLOB_RECURSE COMMON_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/common/infra/*.cpp"
)

add_library(common STATIC ${COMMON_SOURCES})

# a raiz do repo entra no include path: assim da para escrever
#   #include "common/infra/file/file.hpp"
# de qualquer arquivo, sem "../..".
target_include_directories(common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

target_compile_options(common PRIVATE -Wall -Wextra -Wpedantic -Wshadow)

# ---------------------------------------------------------------------------
# Testes: um executavel por arquivo em tests/*.cpp
# ---------------------------------------------------------------------------
enable_testing()

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
)

foreach(test_source IN LISTS TEST_SOURCES)
    get_filename_component(test_name "${test_source}" NAME_WE)

    add_executable(${test_name} "${test_source}")
    target_link_libraries(${test_name} PRIVATE common)
    target_include_directories(${test_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)

    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()