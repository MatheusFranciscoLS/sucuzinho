#pragma once
// Peças pequenas de DSP: biquad (receitas do "Audio EQ Cookbook" de R. Bristow-Johnson) e linha de atraso.
#include <cmath>
#include <numbers>
#include <vector>

namespace vc {

struct BiquadCoeffs {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; // já divididos por a0
};

namespace biquad {
inline BiquadCoeffs make(double b0, double b1, double b2, double a0, double a1, double a2) {
    return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}
inline BiquadCoeffs lowpass(double sr, double f, double q) {
    const double w = 2 * std::numbers::pi * f / sr, c = std::cos(w), al = std::sin(w) / (2 * q);
    return make((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}
inline BiquadCoeffs highpass(double sr, double f, double q) {
    const double w = 2 * std::numbers::pi * f / sr, c = std::cos(w), al = std::sin(w) / (2 * q);
    return make((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
inline BiquadCoeffs peaking(double sr, double f, double q, double gainDb) {
    const double A = std::pow(10.0, gainDb / 40), w = 2 * std::numbers::pi * f / sr, c = std::cos(w),
                 al = std::sin(w) / (2 * q);
    return make(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
inline BiquadCoeffs lowShelf(double sr, double f, double gainDb) { // inclinação S = 1
    const double A = std::pow(10.0, gainDb / 40), w = 2 * std::numbers::pi * f / sr, c = std::cos(w),
                 al = std::sin(w) / 2 * std::sqrt(2.0), sA = 2 * std::sqrt(A) * al;
    return make(A * ((A + 1) - (A - 1) * c + sA), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sA),
                (A + 1) + (A - 1) * c + sA, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sA);
}
inline BiquadCoeffs highShelf(double sr, double f, double gainDb) {
    const double A = std::pow(10.0, gainDb / 40), w = 2 * std::numbers::pi * f / sr, c = std::cos(w),
                 al = std::sin(w) / 2 * std::sqrt(2.0), sA = 2 * std::sqrt(A) * al;
    return make(A * ((A + 1) + (A - 1) * c + sA), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sA),
                (A + 1) - (A - 1) * c + sA, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sA);
}
} // namespace biquad

// Forma transposta II, estado em double (filtros graves em 48 kHz ficam estáveis).
struct Biquad {
    double z1 = 0, z2 = 0;
    float process(const BiquadCoeffs& c, float x) noexcept {
        const double in = x, out = c.b0 * in + z1;
        z1 = c.b1 * in - c.a1 * out + z2;
        z2 = c.b2 * in - c.a2 * out;
        return static_cast<float>(out);
    }
    void reset() noexcept { z1 = z2 = 0; }
};

// Linha de atraso circular. tap(d) lê d amostras atrás (d >= 1) ANTES de write(): d = 1 é a amostra anterior.
class DelayLine {
public:
    void init(int maxDelay) {
        int n = 2;
        while (n < maxDelay + 4)
            n <<= 1;
        buf_.assign(static_cast<size_t>(n), 0.0f);
        mask_ = n - 1;
        w_ = 0;
    }
    void clear() noexcept { std::fill(buf_.begin(), buf_.end(), 0.0f); }
    void write(float x) noexcept {
        buf_[static_cast<size_t>(w_)] = x;
        w_ = (w_ + 1) & mask_;
    }
    float tap(float delay) const noexcept {
        const int di = static_cast<int>(delay);
        const float fr = delay - static_cast<float>(di);
        const float older = buf_[static_cast<size_t>((w_ - di - 1) & mask_)];
        const float newer = buf_[static_cast<size_t>((w_ - di) & mask_)];
        return older * fr + newer * (1.0f - fr);
    }
    int capacity() const noexcept { return static_cast<int>(buf_.size()); }

private:
    std::vector<float> buf_;
    int mask_ = 0, w_ = 0;
};

} // namespace vc
