#pragma once
// Fila sem trava (1 escritor, 1 leitor) que leva o áudio final do motor para um segundo dispositivo (o fone).
// Os dois dispositivos têm relógios diferentes: o leitor reamostra de leve (até 0,5 %) para manter o nível de
// enchimento perto do alvo, sem estalos nem acúmulo de atraso.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vc {

class MonitorBuffer {
public:
    static constexpr std::size_t kSize = 1u << 15; // 32768 amostras
    MonitorBuffer() : buf_(kSize, 0.0f) {}

    // Thread de áudio do motor.
    void write(const float* x, int n) noexcept {
        auto w = w_.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            buf_[(w + static_cast<std::uint64_t>(i)) & (kSize - 1)] = x[i];
        w_.store(w + static_cast<std::uint64_t>(n), std::memory_order_release);
    }

    // Thread de áudio do fone. srcRate = taxa do motor, dstRate = taxa do fone, target = enchimento desejado (amostras da fonte).
    // Volta a "armar" sozinho depois de falta de dados (silêncio até encher de novo).
    void read(float* out, int n, double srcRate, double dstRate, double target) noexcept {
        const auto w = w_.load(std::memory_order_acquire);
        double avail = static_cast<double>(w) - pos_;
        if (!primed_ || avail > static_cast<double>(kSize) * 0.75 || avail < 0.0) {
            if (static_cast<double>(w) < target + 2.0) {
                std::fill(out, out + n, 0.0f);
                primed_ = false;
                return;
            }
            pos_ = static_cast<double>(w) - target;
            primed_ = true;
            avail = target;
        }
        const double err = avail - target; // >0: fila cheia demais, lê um pouco mais depressa
        const double adj = std::clamp(err / srcRate * 0.5, -0.005, 0.005);
        const double step = srcRate / dstRate * (1.0 + adj);
        for (int i = 0; i < n; ++i) {
            const double a = static_cast<double>(w) - pos_;
            if (a < 2.0) { // faltou dado: silêncio e rearma
                std::fill(out + i, out + n, 0.0f);
                primed_ = false;
                return;
            }
            const auto i0 = static_cast<std::uint64_t>(pos_);
            const float f = static_cast<float>(pos_ - static_cast<double>(i0));
            const float s0 = buf_[i0 & (kSize - 1)], s1 = buf_[(i0 + 1) & (kSize - 1)];
            out[i] = s0 + (s1 - s0) * f;
            pos_ += step;
        }
    }

    double fill() const noexcept { return static_cast<double>(w_.load(std::memory_order_acquire)) - pos_; }

private:
    std::vector<float> buf_;
    std::atomic<std::uint64_t> w_{0};
    double pos_ = 0.0;     // só o leitor mexe
    bool primed_ = false;  // só o leitor mexe
};

} // namespace vc
