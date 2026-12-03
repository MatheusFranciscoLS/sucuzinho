#include <vc_dsp/Effects.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace vc {

namespace {
constexpr ParamInfo kDistParams[] = {
    {"drive", "Ganho de entrada", "dB", 0.0f, 40.0f, 12.0f},
    {"tone", "Tom", "Hz", 500.0f, 12000.0f, 6000.0f},
    {"level", "Nível de saída", "dB", -24.0f, 6.0f, -6.0f},
    {"type", "Tipo (0 suave, 1 dura, 2 dobra)", "", 0.0f, 2.0f, 0.0f, false},
};
constexpr ParamInfo kModParams[] = {
    {"type", "Tipo (0 anel, 1 tremolo)", "", 0.0f, 1.0f, 0.0f, false},
    {"freq", "Frequência", "Hz", 0.1f, 5000.0f, 30.0f},
    {"depth", "Profundidade", "", 0.0f, 1.0f, 1.0f},
};
} // namespace

// ---------------------------------------------------------------- Distortion
Distortion::Distortion() : Effect("distortion", "Distorção", kDistParams) {}

void Distortion::onReset() noexcept {
    for (auto& t : tone_)
        t.reset();
}

void Distortion::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float g0 = dbToGain(prev(0)), g1 = dbToGain(cur(0));
    const float l0 = dbToGain(prev(2)), l1 = dbToGain(cur(2));
    const int type = static_cast<int>(std::lround(cur(3)));
    const auto tone = biquad::lowpass(spec_.sampleRate, std::min<double>(cur(1), 0.45 * spec_.sampleRate), 0.7071);

    for (int c = 0; c < numCh; ++c) {
        auto& lp = tone_[static_cast<size_t>(c)];
        for (int i = 0; i < n; ++i) {
            const float t = static_cast<float>(i + 1) / static_cast<float>(n);
            const float x = ch[c][i] * (g0 + (g1 - g0) * t);
            float y;
            switch (type) {
            case 1: y = std::clamp(x, -1.0f, 1.0f); break; // dura
            case 2: y = std::sin(x); break;                 // dobra: passa de 1 e volta
            default: y = std::tanh(x); break;               // suave
            }
            ch[c][i] = lp.process(tone, y) * (l0 + (l1 - l0) * t);
        }
    }
}

// ---------------------------------------------------------------- Modulation
Modulation::Modulation() : Effect("modulation", "Modulação", kModParams) {}

void Modulation::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    const bool tremolo = cur(0) >= 0.5f;
    const double inc0 = kTwoPi * prev(1) / spec_.sampleRate, inc1 = kTwoPi * cur(1) / spec_.sampleRate;
    const float d0 = prev(2), d1 = cur(2);

    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i + 1) / static_cast<float>(n);
        const float depth = d0 + (d1 - d0) * t;
        const float s = static_cast<float>(std::sin(phase_));
        phase_ += inc0 + (inc1 - inc0) * t;
        if (phase_ > kTwoPi)
            phase_ -= kTwoPi;
        const float gain = tremolo ? 1.0f - depth * (0.5f + 0.5f * s) : (1.0f - depth) + depth * s;
        for (int c = 0; c < numCh; ++c)
            ch[c][i] *= gain;
    }
}

} // namespace vc
