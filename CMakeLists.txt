cmake_minimum_required(VERSION 3.22)
project(SlaysGen VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SLAYSGEN_BUILD_PLUGIN "Build the JUCE VST3/Standalone plugin (needs internet for JUCE)" OFF)
option(SLAYSGEN_BUILD_TESTS "Build engine tests" ON)

add_library(slays_engine STATIC
  engine/src/engine.cpp
)
target_include_directories(slays_engine PUBLIC engine/include)
if(MSVC)
  target_compile_options(slays_engine PRIVATE /W3)
else()
  target_compile_options(slays_engine PRIVATE -Wall -Wextra)
endif()

add_executable(slays-cli cli/main.cpp)
target_link_libraries(slays-cli PRIVATE slays_engine)

if(SLAYSGEN_BUILD_TESTS)
  enable_testing()
  add_executable(slays-tests tests/engine_test.cpp)
  target_link_libraries(slays-tests PRIVATE slays_engine)
  add_test(NAME engine COMMAND slays-tests)
endif()

if(SLAYSGEN_BUILD_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(JUCE)
  add_subdirectory(plugin)
endif()
