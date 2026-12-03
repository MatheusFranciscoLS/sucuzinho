# vc_core: regras do app sem JUCE (escolha de dispositivo; depois presets e biblioteca).
add_library(vc_core STATIC
    src/DeviceNames.cpp)
target_include_directories(vc_core PUBLIC include)
target_compile_features(vc_core PUBLIC cxx_std_20)
