#pragma once
// Conta estouros (clipping) de verdade na thread de áudio: uma sequência de amostras no teto (>= -0,1 dBFS), não um pico alto isolado.
// Sem alocação e sem lock. Um escritor (áudio) e um leitor (interface). Guarda também o pico desde o último reset.
#include <atomic>
#include <cstdint>

namespace vc {

class ClipCounter {
public:
    static constexpr float kThreshold = 0.98855f; // -0,1 dBFS
    static constexpr int kMinRun = 3;             // amostras seguidas no teto para valer como estouro
    static constexpr int kMaxChannels = 8;

    void push(const float* const* channels, int numChannels, int numSamples) noexcept;
    std::uint32_t events() const noexcept { return events_.load(std::memory_order_relaxed) - base_.load(std::memory_order_relaxed); }
    float sessionPeak() const noexcept { return peak_.load(std::memory_order_relaxed); }
    // Chamado pela interface: zera a contagem e o pico.
    void reset() noexcept;

private:
    std::atomic<std::uint32_t> events_{0}, base_{0};
    std::atomic<float> peak_{0.0f};
    int run_[kMaxChannels] = {}; // só a thread de áudio mexe
};

} // namespace vc
