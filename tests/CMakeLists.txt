add_executable(vc_tests
    test_level_meter.cpp
    test_load_meter.cpp
    test_device_names.cpp)
target_link_libraries(vc_tests PRIVATE vc_dsp vc_core Catch2::Catch2WithMain)

include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(vc_tests DISCOVERY_MODE PRE_TEST)
