cmake_minimum_required(VERSION 3.22)
project(gridlock LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GRIDLOCK_FETCH_FALLBACK "Fetch missing SDL/OpenAL dependencies" ON)

find_package(Threads REQUIRED)
find_package(OpenGL REQUIRED)
find_package(SDL3 QUIET CONFIG)
find_package(SDL3_image QUIET CONFIG)
find_package(SDL3_ttf QUIET CONFIG)
find_package(OpenAL QUIET CONFIG)
if(NOT OpenAL_FOUND)
  find_package(OpenAL QUIET)
endif()

if(GRIDLOCK_FETCH_FALLBACK AND (NOT SDL3_FOUND OR NOT SDL3_image_FOUND OR NOT SDL3_ttf_FOUND OR NOT OpenAL_FOUND))
  include(FetchContent)
  set(FETCHCONTENT_QUIET OFF)

  if(NOT SDL3_FOUND)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
      GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
      GIT_TAG release-3.2.16
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(SDL3)
  endif()
  if(NOT SDL3_image_FOUND)
    FetchContent_Declare(SDL3_image
      GIT_REPOSITORY https://github.com/libsdl-org/SDL_image.git
      GIT_TAG release-3.2.4
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(SDL3_image)
  endif()
  if(NOT SDL3_ttf_FOUND)
    FetchContent_Declare(SDL3_ttf
      GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
      GIT_TAG release-3.2.2
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(SDL3_ttf)
  endif()
  if(NOT OpenAL_FOUND)
    set(ALSOFT_UTILS OFF CACHE BOOL "" FORCE)
    set(ALSOFT_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(ALSOFT_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(openal-soft
      GIT_REPOSITORY https://github.com/kcat/openal-soft.git
      GIT_TAG 1.23.1
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(openal-soft)
  endif()
endif()

if(NOT TARGET SDL3::SDL3 OR NOT TARGET SDL3_image::SDL3_image OR NOT TARGET SDL3_ttf::SDL3_ttf)
  message(FATAL_ERROR "SDL3, SDL3_image and SDL3_ttf are required; install their CMake packages or enable GRIDLOCK_FETCH_FALLBACK")
endif()
if(TARGET OpenAL::OpenAL)
  set(GRIDLOCK_OPENAL OpenAL::OpenAL)
elseif(TARGET OpenAL)
  set(GRIDLOCK_OPENAL OpenAL)
else()
  message(FATAL_ERROR "OpenAL is required; install its CMake package or enable GRIDLOCK_FETCH_FALLBACK")
endif()

add_executable(gridlock gridlock.cpp)
target_link_libraries(gridlock PRIVATE
  SDL3::SDL3
  SDL3_image::SDL3_image
  SDL3_ttf::SDL3_ttf
  ${GRIDLOCK_OPENAL}
  OpenGL::GL
  Threads::Threads)
