# vc_core: regras do app sem JUCE (escolha de dispositivo, presets, biblioteca, pacotes zip).
add_library(vc_core STATIC
    src/DeviceNames.cpp
    src/Util.cpp
    src/Preset.cpp
    src/PresetApply.cpp
    src/PresetSwap.cpp
    src/PresetLibrary.cpp
    src/ZipPackage.cpp
    src/FactoryPresets.cpp
    src/OggOpus.cpp
    src/Recording.cpp
    src/RecorderGuards.cpp
    src/Timecode.cpp
    src/AudioTools.cpp
    src/ResolveExport.cpp
    src/Mp3Encoder.cpp)
target_include_directories(vc_core PUBLIC include)
target_compile_features(vc_core PUBLIC cxx_std_20)
target_link_libraries(vc_core PUBLIC vc_dsp nlohmann_json::nlohmann_json PRIVATE miniz opus)
