add_executable(vc_tests
    test_level_meter.cpp
    test_clip_counter.cpp
    test_click_probe.cpp
    test_load_meter.cpp
    test_device_names.cpp
    test_effects_dynamics.cpp
    test_effects_eq.cpp
    test_effects_time.cpp
    test_effects_shapers.cpp
    test_effects_pitch.cpp
    test_effect_chain.cpp
    test_limiter.cpp
    test_clip_player.cpp
    test_preset_json.cpp
    test_preset_apply.cpp
    test_preset_swap.cpp
    test_library.cpp
    test_zip.cpp
    test_factory.cpp
    test_ogg_opus.cpp
    test_noise_suppressor.cpp
    test_monitor_buffer.cpp
    test_render.cpp
    test_recording.cpp
    test_record_buffer.cpp
    test_recorder_guards.cpp
    test_timecode.cpp
    test_resolve_export.cpp
    test_take_ops.cpp
    test_audio_tools.cpp
    test_mp3.cpp
    test_stall_detector.cpp
    test_default_mic_policy.cpp)
target_link_libraries(vc_tests PRIVATE vc_dsp vc_core nlohmann_json::nlohmann_json miniz opus Catch2::Catch2WithMain)

include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(vc_tests DISCOVERY_MODE PRE_TEST)
