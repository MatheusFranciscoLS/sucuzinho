#pragma once
// Ferramentas de medição para os testes de DSP.
#include <vc_dsp/Effect.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

namespace tu {

inline constexpr double kSr = 48000.0;

inline std::vector<float> sine(float amp, double freq, int n, double sr = kSr) {
    std::vector<float> x(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        x[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * freq * i / sr));
    return x;
}

// Ruído branco determinístico em [-amp, amp].
inline std::vector<float> noise(float amp, int n, uint32_t seed = 12345) {
    std::vector<float> x(static_cast<size_t>(n));
    for (auto& v : x) {
        seed = seed * 1664525u + 1013904223u;
        v = amp * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
    }
    return x;
}

inline double rms(const float* x, int n) {
    double s = 0;
    for (int i = 0; i < n; ++i)
        s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / n);
}
inline double db(double ratio) { return 20.0 * std::log10(std::max(ratio, 1e-12)); }

// Amplitude (pico) da componente senoidal em freq, com janela de Hann.
inline double amplitudeAt(const float* x, int n, double freq, double sr = kSr) {
    double re = 0, im = 0, wsum = 0;
    for (int i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
        const double ph = 2.0 * std::numbers::pi * freq * i / sr;
        re += w * x[i] * std::cos(ph);
        im -= w * x[i] * std::sin(ph);
        wsum += w;
    }
    return 2.0 * std::sqrt(re * re + im * im) / wsum;
}

inline void set(vc::Effect& fx, const char* id, float v) {
    const int i = fx.findParam(id);
    REQUIRE(i >= 0);
    fx.setParam(i, v);
}

inline void prepare(vc::Effect& fx, int maxBlock = 480, int channels = 1, double sr = kSr) {
    fx.prepare({sr, maxBlock, channels});
}

// Processa um canal em blocos (no lugar).
inline void run(vc::Effect& fx, std::vector<float>& x, int block = 480) {
    for (size_t pos = 0; pos < x.size(); pos += static_cast<size_t>(block)) {
        const int n = static_cast<int>(std::min<size_t>(static_cast<size_t>(block), x.size() - pos));
        float* ch[1] = {x.data() + pos};
        fx.process(ch, 1, n);
    }
}

// Ganho (dB) em regime: seno de freq, mede a segunda metade de 1 s.
inline double gainDbAt(vc::Effect& fx, double freq, float amp = 0.25f) {
    auto x = sine(amp, freq, 48000);
    const auto in = x;
    run(fx, x);
    return db(rms(x.data() + 24000, 24000) / rms(in.data() + 24000, 24000));
}

inline bool allFinite(const std::vector<float>& x, float limit = 100.0f) {
    for (float v : x)
        if (!std::isfinite(v) || std::abs(v) > limit)
            return false;
    return true;
}

} // namespace tu
