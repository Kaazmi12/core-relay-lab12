cmake_minimum_required(VERSION 3.16)
project(CoreRelay LANGUAGES C CXX)

option(RELAY_BUILD_WINDOW "Build the raylib windows (game and warm-up)" ON)
set(RELAY_RAYLIB_SOURCE_DIR "" CACHE PATH "Optional path to an unpacked raylib source tree")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Instructor helpers
add_library(relay_support STATIC src/relay_support.cpp)
target_include_directories(relay_support PUBLIC include)
target_compile_features(relay_support PUBLIC cxx_std_17)

# Our simulation: BFS, queues, ticks, maze generation (no raylib)
add_library(relay_sim STATIC src/sim.cpp)
target_link_libraries(relay_sim PUBLIC relay_support)

# Console checks for Tasks 1-6
add_executable(core_relay_console src/console_main.cpp)
target_link_libraries(core_relay_console PRIVATE relay_sim)

if(RELAY_BUILD_WINDOW)
    if(RELAY_RAYLIB_SOURCE_DIR)
        set(BUILD_EXAMPLES OFF CACHE BOOL "Build raylib examples" FORCE)
        add_subdirectory("${RELAY_RAYLIB_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/raylib")
    else()
        find_package(raylib CONFIG REQUIRED)
    endif()
    add_executable(core_relay src/main.cpp)
    target_link_libraries(core_relay PRIVATE relay_sim raylib)
    add_executable(raylib_warmup src/warmup.cpp)
    target_link_libraries(raylib_warmup PRIVATE raylib)
endif()
