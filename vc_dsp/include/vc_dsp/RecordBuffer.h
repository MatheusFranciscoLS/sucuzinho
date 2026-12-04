#pragma once
// Fila sem trava (1 escritor = thread de áudio, 1 leitor = interface) que leva o áudio para o Gravador sem perder
// amostras. Se a interface demorar demais (mais de 3/4 da fila acumulada), descarta o mais antigo e conta a perda,
// em vez de travar a thread de áudio.
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vc {

class RecordBuffer {
public:
    static constexpr std::size_t kSize = 1u << 20; // ~21 s a 48 kHz
    RecordBuffer() : buf_(kSize, 0.0f) {}

    // Thread de áudio.
    void write(const float* x, int n) noexcept {
        const auto w = w_.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            buf_[(w + static_cast<std::uint64_t>(i)) & (kSize - 1)] = x[i];
        w_.store(w + static_cast<std::uint64_t>(n), std::memory_order_release);
    }

    // Thread da interface. Copia até maxN amostras para `out`; devolve quantas. `lost` (opcional) soma o que foi descartado.
    std::size_t read(float* out, std::size_t maxN, std::uint64_t* lost = nullptr) noexcept {
        const auto w = w_.load(std::memory_order_acquire);
        if (w - r_ > kSize / 4 * 3) {
            const auto keep = kSize / 2;
            if (lost)
                *lost += (w - r_) - keep;
            r_ = w - keep;
        }
        const std::size_t n = std::min<std::size_t>(maxN, static_cast<std::size_t>(w - r_));
        for (std::size_t i = 0; i < n; ++i)
            out[i] = buf_[(r_ + i) & (kSize - 1)];
        r_ += n;
        return n;
    }

    // Thread da interface: esquece o que está na fila (ao começar uma gravação nova).
    void clear() noexcept { r_ = w_.load(std::memory_order_acquire); }

    std::size_t pending() const noexcept { return static_cast<std::size_t>(w_.load(std::memory_order_acquire) - r_); }

private:
    std::vector<float> buf_;
    std::atomic<std::uint64_t> w_{0};
    std::uint64_t r_ = 0;
};

} // namespace vc
