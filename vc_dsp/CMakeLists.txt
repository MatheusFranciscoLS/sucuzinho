# vc_dsp: DSP puro. Sem JUCE, sem UI, sem dispositivo de áudio.
add_library(vc_dsp STATIC
    src/LevelMeter.cpp
    src/ClipCounter.cpp
    src/ClickProbe.cpp
    src/LoadMeter.cpp
    src/Limiter.cpp
    src/NoiseSuppressor.cpp
    src/ClipPlayer.cpp
    src/Effect.cpp
    src/Dynamics.cpp
    src/Equalizer.cpp
    src/TimeEffects.cpp
    src/Shapers.cpp
    src/PitchFormant.cpp
    src/EffectChain.cpp)
target_include_directories(vc_dsp PUBLIC include)
target_link_libraries(vc_dsp PUBLIC signalsmith-stretch PRIVATE rnnoise)
target_compile_features(vc_dsp PUBLIC cxx_std_20)
