cmake_minimum_required(VERSION 3.23)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(SQ10 VERSION 0.3.5 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)   # the Contenu kit (contenu/ui) uses C++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(SQ10_BUILD_PLUGIN "Build the JUCE plugin (OFF: core, tools and tests only)" ON)
option(SQ10_BUILD_SNAPSHOT "Build the headless UI snapshot tool" OFF)
set(SQ10_JUCE_PATH "" CACHE PATH "Use a local JUCE checkout instead of downloading")

execute_process(COMMAND git describe --always --dirty
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE SQ10_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT SQ10_COMMIT)
    set(SQ10_COMMIT "unknown")
endif()

# --- core (no JUCE) --------------------------------------------------------------------
add_library(sq10_core STATIC core/Presets.cpp core/Presets.h core/Sq10Engine.h core/Assist.h)
target_include_directories(sq10_core PUBLIC core)
set_target_properties(sq10_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(sq10_core PUBLIC /W4)
else()
    target_compile_options(sq10_core PUBLIC -Wall -Wextra)
endif()

add_executable(render tools/render.cpp)
target_link_libraries(render PRIVATE sq10_core)

# --- tests -----------------------------------------------------------------------------
enable_testing()
add_executable(core_tests tests/core_tests.cpp)
target_link_libraries(core_tests PRIVATE sq10_core)
add_test(NAME core_tests COMMAND core_tests)
add_test(NAME cpu_budget COMMAND render --bench 5)

if(SQ10_BUILD_PLUGIN)
    include(cmake/Plugin.cmake)
endif()
