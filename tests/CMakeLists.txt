FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)

add_executable(htm_tests DetectorTests.cpp MidiFileTests.cpp)
target_link_libraries(htm_tests PRIVATE htm_core Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(htm_tests)

add_executable(htm_plugin_tests ProcessorTests.cpp)
target_link_libraries(htm_plugin_tests PRIVATE HitToMIDI Catch2::Catch2WithMain)
# JUCE modules are compiled into HitToMIDI, so take only its include paths and defines.
target_include_directories(htm_plugin_tests PRIVATE $<TARGET_PROPERTY:HitToMIDI,INCLUDE_DIRECTORIES>)
target_compile_definitions(htm_plugin_tests PRIVATE $<TARGET_PROPERTY:HitToMIDI,COMPILE_DEFINITIONS>)
catch_discover_tests(htm_plugin_tests)
