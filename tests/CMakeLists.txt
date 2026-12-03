add_executable(vc_tests
    test_level_meter.cpp)
target_link_libraries(vc_tests PRIVATE vc_dsp Catch2::Catch2WithMain)

include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(vc_tests DISCOVERY_MODE PRE_TEST)
