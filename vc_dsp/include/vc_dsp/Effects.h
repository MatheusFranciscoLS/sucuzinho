#pragma once
// Os efeitos da v1. Cada um: parâmetros em ParamInfo, process() sem alocação/lock/I/O.
// Todos processam in-place, 1 ou 2 canais (kMaxChannels).
#include <vc_dsp/Dsp.h>
#include <vc_dsp/Effect.h>

#include <array>
#include <memory>
#include <vector>

namespace vc {

class Volume final : public Effect { // 0: ganho
public:
    Volume();
    void process(float* const* ch, int numCh, int n) noexcept override;
};

class NoiseGate final : public Effect { // 0 limiar, 1 ataque, 2 liberação, 3 redução
public:
    NoiseGate();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    void onReset() noexcept override;
    float env_ = 0, gain_ = 0, hold_ = 0;
    bool open_ = false;
};

class Compressor final : public Effect { // 0 limiar, 1 razão, 2 ataque, 3 liberação, 4 ganho de compensação
public:
    Compressor();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    void onReset() noexcept override;
    float ms_ = 0;  // média móvel do quadrado do sinal (detector RMS)
    float gr_ = 0;  // redução de ganho suavizada, em dB (>= 0)
};

class Equalizer final : public Effect { // 0 graves, 1 médios, 2 agudos (dB), 3 corte de graves, 4 corte de agudos (Hz)
public:
    Equalizer();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    static constexpr int kStages = 7; // 0 low shelf, 1 peak, 2 high shelf, 3-4 HPF (2x), 5-6 LPF (2x)
    void onReset() noexcept override;
    std::array<std::array<Biquad, kStages>, kMaxChannels> st_;
};

class Echo final : public Effect { // 0 tempo, 1 realimentação, 2 mistura, 3 tom
public:
    Echo();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    void onPrepare(const ProcessSpec&) override;
    void onReset() noexcept override;
    std::array<DelayLine, kMaxChannels> dl_;
    std::array<float, kMaxChannels> lp_{};
};

class Chorus final : public Effect { // 0 velocidade, 1 profundidade, 2 mistura
public:
    Chorus();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    void onPrepare(const ProcessSpec&) override;
    void onReset() noexcept override;
    std::array<DelayLine, kMaxChannels> dl_;
    double phase_ = 0;
};

class Flanger final : public Effect { // 0 velocidade, 1 profundidade, 2 realimentação, 3 mistura
public:
    Flanger();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    void onPrepare(const ProcessSpec&) override;
    void onReset() noexcept override;
    std::array<DelayLine, kMaxChannels> dl_;
    std::array<float, kMaxChannels> fb_{};
    double phase_ = 0;
};

class Reverb final : public Effect { // 0 tamanho, 1 amortecimento, 2 mistura
public:
    Reverb();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    static constexpr int kCombs = 8, kAllpass = 4;
    struct Comb { std::vector<float> buf; int pos = 0; float store = 0; };
    struct Allpass { std::vector<float> buf; int pos = 0; };
    void onPrepare(const ProcessSpec&) override;
    void onReset() noexcept override;
    std::array<std::array<Comb, kCombs>, kMaxChannels> combs_;
    std::array<std::array<Allpass, kAllpass>, kMaxChannels> aps_;
};

class Distortion final : public Effect { // 0 ganho de entrada, 1 tom, 2 nível, 3 tipo (0 suave, 1 dura, 2 dobra)
public:
    Distortion();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    void onReset() noexcept override;
    std::array<Biquad, kMaxChannels> tone_;
};

class Modulation final : public Effect { // 0 tipo (0 anel, 1 tremolo), 1 frequência, 2 profundidade
public:
    Modulation();
    void process(float* const* ch, int numCh, int n) noexcept override;

private:
    void onReset() noexcept override { phase_ = 0; }
    double phase_ = 0;
};

class PitchFormant; // em PitchFormant.h (inclui a biblioteca signalsmith-stretch)

} // namespace vc
