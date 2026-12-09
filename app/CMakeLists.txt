juce_add_gui_app(VoiceChangerApp
    PRODUCT_NAME "Sucuzinho"
    COMPANY_NAME "Sucuzinho"
    ICON_BIG "${CMAKE_SOURCE_DIR}/assets/icon-256.png"
    ICON_SMALL "${CMAKE_SOURCE_DIR}/assets/icon-32.png"
    VERSION ${PROJECT_VERSION})

juce_add_binary_data(SucuzinhoAssets HEADER_NAME SucuzinhoAssets.h NAMESPACE SucuzinhoAssets SOURCES ${CMAKE_SOURCE_DIR}/assets/icon-256.png
    ${CMAKE_SOURCE_DIR}/assets/fonts/Manrope-Medium.ttf ${CMAKE_SOURCE_DIR}/assets/fonts/Manrope-Bold.ttf
    ${CMAKE_SOURCE_DIR}/assets/fonts/JetBrainsMono-Regular.ttf)

target_sources(VoiceChangerApp PRIVATE
    src/Main.cpp
    src/MainComponent.cpp
    src/SideNav.cpp
    src/LatencyProbe.cpp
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
    src/SetupGuide.cpp
    src/WaveformView.cpp
    src/VoiceGrid.cpp
    src/ClipboardImage.cpp
    src/DefaultMic.cpp
    src/DiagnosticReport.cpp
    src/RecorderPage.cpp
    src/AudioExport.cpp
    src/SelfTest.cpp)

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
        SucuzinhoAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
