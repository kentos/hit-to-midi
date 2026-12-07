cmake_minimum_required(VERSION 3.25)
project(HitToMIDI VERSION 1.0.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(HTM_COPY_PLUGINS "Copy plugins to ~/Library/Audio/Plug-Ins after build" ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

enable_testing()

add_subdirectory(core)
add_subdirectory(plugin)
add_subdirectory(tools/wav2mid)
add_subdirectory(tests)
