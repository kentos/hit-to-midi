juce_add_plugin(HitToMIDI
    COMPANY_NAME "Placeholder"
    BUNDLE_ID com.placeholder.hittomidi
    PLUGIN_MANUFACTURER_CODE Xmpl
    PLUGIN_CODE Htmd
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "HitToMIDI"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD ${HTM_COPY_PLUGINS})

target_sources(HitToMIDI PRIVATE PluginProcessor.cpp PluginEditor.cpp AnalyseFile.cpp)
target_include_directories(HitToMIDI PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(HitToMIDI PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(HitToMIDI
    PUBLIC htm_core
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
