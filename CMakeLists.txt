cmake_minimum_required(VERSION 3.24)
project(VoiceChanger VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    # Runtime estático: o .exe não depende do redistribuível do VC++.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/utf-8 /permissive- /W4)
endif()

option(VC_BUILD_APP "Compila o app JUCE" ON)
option(VC_BUILD_TESTS "Compila os testes" ON)

include(cmake/deps.cmake)

add_subdirectory(vc_dsp)
add_subdirectory(vc_core)
if(VC_BUILD_APP)
    add_subdirectory(app)
endif()
if(VC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(VC_BUILD_APP)
    add_subdirectory(tools/vc_probe)
endif()
