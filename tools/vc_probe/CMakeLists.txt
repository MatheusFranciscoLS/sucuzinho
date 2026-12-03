# vc_probe: ferramenta de medição real (nível no CABLE Output e latência do cabo). Não vai para o usuário final.
juce_add_console_app(vc_probe PRODUCT_NAME "vc_probe")
target_sources(vc_probe PRIVATE Probe.cpp)
target_compile_definitions(vc_probe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(vc_probe
    PRIVATE vc_dsp juce::juce_audio_devices
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
