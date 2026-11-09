cmake_minimum_required(VERSION 3.16)

project(projeto1 LANGUAGES CXX)

# std::byte (usado no protocolo) exige C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# gera compile_commands.json -> clangd/zed completam os includes sozinhos
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# os executaveis saem em build/ para nao colidir com as pastas client/ e server/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
foreach(config IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}")
endforeach()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# Codigo compartilhado entre cliente e servidor.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE COMMON_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/common/infra/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/common/protocol/*.cpp"
)

add_library(common STATIC ${COMMON_SOURCES})

# a raiz do repo entra no include path: assim da para escrever
#   #include "common/infra/file/file.hpp"
# de qualquer arquivo, sem "../..".
target_include_directories(common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

target_compile_options(common PRIVATE -Wall -Wextra -Wpedantic -Wshadow)

# ---------------------------------------------------------------------------
# Alvos principais: executaveis separados para cliente e servidor.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE CLIENT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/client/*.cpp"
)

add_executable(client ${CLIENT_SOURCES})
target_link_libraries(client PRIVATE common)
target_include_directories(client PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(client PRIVATE -Wall -Wextra -Wpedantic -Wshadow)

file(GLOB_RECURSE SERVER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/server/*.cpp"
)

add_executable(server ${SERVER_SOURCES})
target_link_libraries(server PRIVATE common)
target_include_directories(server PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(server PRIVATE -Wall -Wextra -Wpedantic -Wshadow)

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
    if(test_name STREQUAL "command_service_test")
        target_sources(${test_name} PRIVATE
            server/services/command_service.cpp
            common/protocol/packet_factory.cpp)
        find_package(Threads REQUIRED)
        target_link_libraries(${test_name} PRIVATE Threads::Threads)
    endif()
    target_link_libraries(${test_name} PRIVATE common)
    target_include_directories(${test_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)

    if(test_name STREQUAL "command_service_test")
        add_test(NAME ${test_name} COMMAND sh "${CMAKE_SOURCE_DIR}/tests/run_command_service_test.sh" $<TARGET_FILE:${test_name}>)
        set_tests_properties(${test_name} PROPERTIES SKIP_RETURN_CODE 77)
    else()
        add_test(NAME ${test_name} COMMAND ${test_name})
    endif()
endforeach()