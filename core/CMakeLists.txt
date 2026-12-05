add_library(htm_core STATIC Detector.cpp MidiFile.cpp)
target_include_directories(htm_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
