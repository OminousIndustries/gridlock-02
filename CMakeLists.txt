cmake_minimum_required(VERSION 3.16)

project(gridlock02 VERSION 1.0 LANGUAGES CXX)

# Match the Makefile's optimized build when no build type is given.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(OpenGL REQUIRED)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
  pkg_check_modules(CAIRO REQUIRED IMPORTED_TARGET cairo)
  pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
  pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)
else()
  message(FATAL_ERROR
    "pkg-config is required to locate SDL2, Cairo, FreeType and Fontconfig. "
    "Install pkgconf or pkg-config (e.g. pkgconf on Arch/Fedora, pkg-config on Debian/Ubuntu).")
endif()

file(GLOB GRIDLOCK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
add_executable(gridlock ${GRIDLOCK_SOURCES})
target_include_directories(gridlock PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_link_libraries(gridlock PRIVATE
  PkgConfig::SDL2
  PkgConfig::CAIRO
  PkgConfig::FREETYPE
  PkgConfig::FONTCONFIG
  OpenGL::GL
  Threads::Threads
  ${CMAKE_DL_LIBS}
)

install(TARGETS gridlock RUNTIME DESTINATION bin)
