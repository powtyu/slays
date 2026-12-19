juce_add_plugin(SlaysGen
    COMPANY_NAME "slays"
    BUNDLE_ID "com.slays.slaysgen"
    PLUGIN_MANUFACTURER_CODE Slay
    PLUGIN_CODE SlGn
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS VST3 Standalone
    VST3_CATEGORIES Instrument Synth
    PRODUCT_NAME "SlaysGen")

target_sources(SlaysGen PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
    PreviewSynth.cpp)

target_include_directories(SlaysGen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(SlaysGen PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SlaysGen
    PRIVATE
        slays_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
