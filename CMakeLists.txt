cmake_minimum_required(VERSION 3.25)
project(GBEMU LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/**.cpp)

find_package(SDL3 REQUIRED)
include_directories(${SDL3_INCLUDE_DIRS})

include(FetchContent)

FetchContent_Declare(
    SDL3_mixer
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_mixer.git
    GIT_TAG release-3.2.4
)
FetchContent_MakeAvailable(SDL3_mixer)

set(CMAKE_BUILD_TYPE Debug)

add_executable(GBEMU ${SOURCES})
target_link_libraries(GBEMU ${SDL3_LIBRARIES} SDL3_mixer::SDL3_mixer)