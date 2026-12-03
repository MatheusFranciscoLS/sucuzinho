juce_add_gui_app(VoiceChangerApp
    PRODUCT_NAME "VoiceChanger"
    COMPANY_NAME "VoiceChanger"
    VERSION ${PROJECT_VERSION})

target_sources(VoiceChangerApp PRIVATE
    src/Main.cpp
    src/MainComponent.cpp
    src/AudioEngine.cpp
    src/EffectsPanel.cpp
    src/AppState.cpp
    src/TestPlayer.cpp
    src/LiveMonitor.cpp
    src/Ui.cpp
    src/Theme.cpp
    src/Hotkeys.cpp
    src/HotkeysPage.cpp
    src/Soundboard.cpp
    src/SoundboardPage.cpp
    src/DashboardPage.cpp
    src/LibraryPage.cpp
    src/EditorPage.cpp
    src/SettingsPage.cpp
    src/SetupGuide.cpp)

target_compile_definitions(VoiceChangerApp PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:VoiceChangerApp,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:VoiceChangerApp,JUCE_VERSION>"
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(VoiceChangerApp
    PRIVATE
        vc_dsp
        vc_core
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
