cmake_minimum_required(VERSION 3.22)
project(EpsilonCohesion VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(COHESION_BUILD_PLUGIN "Build the JUCE plugin (VST3/AU/Standalone)" ON)
option(COHESION_BUILD_TESTS  "Build unit and integration tests" ON)
option(COHESION_SANITIZE     "Build with AddressSanitizer + UndefinedBehaviorSanitizer" OFF)
option(COHESION_TSAN         "Build with ThreadSanitizer" OFF)
option(COHESION_LINUX_TEST_BENCH "Linux: headless test bench without optional X11 extensions/ALSA" OFF)

if(COHESION_SANITIZE AND NOT MSVC)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
  add_link_options(-fsanitize=address,undefined)
endif()
if(COHESION_TSAN AND NOT MSVC)
  add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
  add_link_options(-fsanitize=thread)
endif()

# Measurement code relies on IEEE semantics (std::isfinite, exact sums). Never fast-math.
if(MSVC)
  add_compile_options(/fp:precise)
else()
  add_compile_options(-fno-fast-math)
endif()

# ---- Core: JUCE-free, header-only DSP / analysis -----------------------------------
add_library(cohesion_core INTERFACE)
target_include_directories(cohesion_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/core/include)
target_compile_features(cohesion_core INTERFACE cxx_std_17)

if(COHESION_BUILD_TESTS)
  enable_testing()
  find_package(Threads REQUIRED)
  foreach(t meters tap_waveform_queue ideal_summer answers)
    add_executable(test_${t} tests/core/test_${t}.cpp)
    target_link_libraries(test_${t} PRIVATE cohesion_core Threads::Threads)
    if(NOT MSVC)
      target_compile_options(test_${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
    endif()
    add_test(NAME core.${t} COMMAND test_${t})
  endforeach()
endif()

# ---- Plugin ---------------------------------------------------------------------------
if(COHESION_BUILD_PLUGIN)
  # JUCE 9.0.6 (pinned, see docs/DECISIONS.md D-003). Use a local checkout when
  # provided (-DJUCE_DIR=...) or one bundled at ./JUCE, otherwise fetch the tag.
  set(JUCE_DIR "" CACHE PATH "Path to a JUCE 9.0.6 checkout")
  if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" juce EXCLUDE_FROM_ALL)
  elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/JUCE" juce EXCLUDE_FROM_ALL)
  else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                              GIT_TAG 9.0.6 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
  endif()
  add_subdirectory(plugin)
endif()
