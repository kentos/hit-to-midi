juce_add_console_app(wav2mid PRODUCT_NAME "wav2mid")
target_sources(wav2mid PRIVATE main.cpp ${PROJECT_SOURCE_DIR}/plugin/AnalyseFile.cpp)
target_include_directories(wav2mid PRIVATE ${PROJECT_SOURCE_DIR}/plugin)
target_compile_definitions(wav2mid PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(wav2mid
    PRIVATE htm_core juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
