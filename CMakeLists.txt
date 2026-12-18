cmake_minimum_required(VERSION 3.20)

project(NexusLauncher VERSION 1.0.0 LANGUAGES CXX)
add_compile_definitions(NEXUS_VERSION="${PROJECT_VERSION}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

option(BUILD_CLI "Build CLI interface" OFF)

find_package(nlohmann_json REQUIRED)
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBZIP REQUIRED IMPORTED_TARGET libzip)

if(BUILD_CLI)
  find_package(CLI11 REQUIRED)
  add_subdirectory(cli)
endif()

add_subdirectory(core)
add_subdirectory(gui)
