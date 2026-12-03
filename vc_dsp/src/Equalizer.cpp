#include <vc_dsp/Effects.h>

#include <algorithm>
#include <cmath>

namespace vc {

namespace {
constexpr ParamInfo kEqParams[] = {
    {"low", "Graves", "dB", -18.0f, 18.0f, 0.0f},
    {"mid", "Médios", "dB", -18.0f, 18.0f, 0.0f},
    {"high", "Agudos", "dB", -18.0f, 18.0f, 0.0f},
    {"lowcut", "Corte de graves", "Hz", 20.0f, 500.0f, 20.0f},
    {"highcut", "Corte de agudos", "Hz", 2000.0f, 20000.0f, 20000.0f},
};
// Butterworth de 4ª ordem = dois biquads com estes Q.
constexpr double kQ1 = 0.5412, kQ2 = 1.3066;
} // namespace

Equalizer::Equalizer() : Effect("equalizer", "Equalizador", kEqParams) {}

void Equalizer::onReset() noexcept {
    for (auto& ch : st_)
        for (auto& s : ch)
            s.reset();
}

void Equalizer::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const double sr = spec_.sampleRate;
    std::array<BiquadCoeffs, kStages> k{};
    std::array<bool, kStages> on{};

    on[0] = std::abs(cur(0)) > 0.01f;
    if (on[0]) k[0] = biquad::lowShelf(sr, 250.0, cur(0));
    on[1] = std::abs(cur(1)) > 0.01f;
    if (on[1]) k[1] = biquad::peaking(sr, 1200.0, 0.7, cur(1));
    on[2] = std::abs(cur(2)) > 0.01f;
    if (on[2]) k[2] = biquad::highShelf(sr, 4000.0, cur(2));

    on[3] = on[4] = cur(3) > 20.5f;
    if (on[3]) {
        k[3] = biquad::highpass(sr, cur(3), kQ1);
        k[4] = biquad::highpass(sr, cur(3), kQ2);
    }
    const double nyquistLimit = std::min(20000.0, 0.45 * sr);
    on[5] = on[6] = cur(4) < 0.98f * nyquistLimit;
    if (on[5]) {
        k[5] = biquad::lowpass(sr, cur(4), kQ1);
        k[6] = biquad::lowpass(sr, cur(4), kQ2);
    }

    for (int c = 0; c < numCh; ++c) {
        auto& st = st_[static_cast<size_t>(c)];
        for (int s = 0; s < kStages; ++s)
            if (!on[static_cast<size_t>(s)])
                st[static_cast<size_t>(s)].reset(); // estágio desligado não guarda eco de antes
        for (int i = 0; i < n; ++i) {
            float x = ch[c][i];
            for (size_t s = 0; s < kStages; ++s)
                if (on[s])
                    x = st[s].process(k[s], x);
            ch[c][i] = x;
        }
    }
}

} // namespace vc
