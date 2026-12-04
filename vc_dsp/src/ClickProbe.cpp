#include <vc_dsp/ClickProbe.h>

#include <cmath>
#include <numbers>

namespace vc {

std::vector<float> makeClick(double sampleRate) {
    const int n = static_cast<int>(std::lround(sampleRate * 0.003));
    std::vector<float> c(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / sampleRate;
        const double win = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1)); // Hann: começa e termina em zero
        c[static_cast<std::size_t>(i)] = static_cast<float>(0.35 * win * std::sin(2.0 * std::numbers::pi * 3000.0 * t));
    }
    return c;
}

namespace {
// Passa-alta de 2ª diferença: corta a voz (graves) e deixa o clique de 3 kHz.
std::vector<float> highPass(const float* x, int n) {
    std::vector<float> y(static_cast<std::size_t>(n), 0.0f);
    for (int i = 2; i < n; ++i)
        y[static_cast<std::size_t>(i)] = x[i] - 2.0f * x[i - 1] + x[i - 2];
    return y;
}
} // namespace

ClickHit findClick(const float* xRaw, int n, const std::vector<float>& clickRaw, float minScore) {
    const int m = static_cast<int>(clickRaw.size());
    if (xRaw == nullptr || m == 0 || n < m)
        return {};
    const auto xf = highPass(xRaw, n);
    const auto click = highPass(clickRaw.data(), m);
    const float* x = xf.data();
    double tt = 0.0;
    for (float v : click)
        tt += static_cast<double>(v) * v;
    const double tn = std::sqrt(tt);
    ClickHit best;
    // energia da janela deslizante, atualizada a cada passo
    double xx = 0.0;
    for (int i = 0; i < m; ++i)
        xx += static_cast<double>(x[i]) * x[i];
    for (int i = 0; i + m <= n; ++i) {
        if (i > 0) {
            xx += static_cast<double>(x[i + m - 1]) * x[i + m - 1] - static_cast<double>(x[i - 1]) * x[i - 1];
            if (xx < 0.0)
                xx = 0.0;
        }
        if (xx < 1e-9)
            continue; // silêncio
        double dot = 0.0;
        for (int k = 0; k < m; ++k)
            dot += static_cast<double>(x[i + k]) * click[static_cast<std::size_t>(k)];
        const float score = static_cast<float>(dot / (std::sqrt(xx) * tn));
        if (score > best.score) {
            best.score = score;
            best.index = i;
        }
    }
    if (best.score < minScore)
        return {};
    return best;
}

} // namespace vc
