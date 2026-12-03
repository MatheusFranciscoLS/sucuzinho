#include <vc_dsp/Limiter.h>

#include <algorithm>
#include <cmath>

namespace vc {

void Limiter::prepare(double sampleRate) {
    sr_ = sampleRate > 0 ? sampleRate : 48000.0;
    look_ = std::max(8, static_cast<int>(std::lround(sr_ * 0.0015)));
    delay_.assign(static_cast<std::size_t>(look_), 0.0f);
    req_.assign(static_cast<std::size_t>(look_ + 1), 1.0f);  // janela do mínimo: look_ + 1
    minRing_.assign(static_cast<std::size_t>(look_), 1.0f);  // janela da média: look_
    setReleaseMs(80.0f);
    reset();
}

void Limiter::reset() noexcept {
    std::fill(delay_.begin(), delay_.end(), 0.0f);
    std::fill(req_.begin(), req_.end(), 1.0f);
    std::fill(minRing_.begin(), minRing_.end(), 1.0f);
    dPos_ = rPos_ = mPos_ = 0;
    avgSum_ = static_cast<double>(look_);
    out_ = 1.0f;
    maxReduction_ = 1.0f;
}

void Limiter::setCeilingDb(float db) noexcept { ceiling_ = std::pow(10.0f, std::clamp(db, -24.0f, 24.0f) / 20.0f); }

void Limiter::setReleaseMs(float ms) noexcept {
    const double t = std::max(1.0, static_cast<double>(ms)) * 0.001 * sr_;
    releaseCoef_ = static_cast<float>(1.0 - std::exp(-1.0 / t));
}

float Limiter::takeReductionDb() noexcept {
    const float g = maxReduction_;
    maxReduction_ = 1.0f;
    return g >= 1.0f ? 0.0f : -20.0f * std::log10(std::max(g, 1e-6f));
}

void Limiter::process(float* x, int n) noexcept {
    if (delay_.empty())
        return;
    const int W = look_ + 1;
    for (int i = 0; i < n; ++i) {
        const float in = x[i];
        // ganho necessário para esta amostra não passar do teto
        const float a = std::fabs(in);
        req_[static_cast<std::size_t>(rPos_)] = a > ceiling_ ? ceiling_ / a : 1.0f;
        rPos_ = (rPos_ + 1) % W;
        // mínimo das últimas W necessidades (W pequeno: laço simples)
        float m = 1.0f;
        for (int k = 0; k < W; ++k)
            m = std::min(m, req_[static_cast<std::size_t>(k)]);
        // média móvel de look_ valores: a redução entra em rampa, antes do pico sair do atraso
        avgSum_ += static_cast<double>(m) - static_cast<double>(minRing_[static_cast<std::size_t>(mPos_)]);
        minRing_[static_cast<std::size_t>(mPos_)] = m;
        mPos_ = (mPos_ + 1) % look_;
        const float avg = static_cast<float>(avgSum_ / look_);
        // descida imediata (já antecipada), subida (release) suave; nunca passa de `avg`
        out_ = avg < out_ ? avg : out_ + (avg - out_) * releaseCoef_;
        maxReduction_ = std::min(maxReduction_, out_);

        const float delayed = delay_[static_cast<std::size_t>(dPos_)];
        delay_[static_cast<std::size_t>(dPos_)] = in;
        dPos_ = (dPos_ + 1) % look_;
        x[i] = delayed * out_;
    }
}

} // namespace vc
