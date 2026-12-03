#pragma once
// Medição de nível (pico e RMS) segura para a thread de áudio: sem alocação e sem lock.
#include <atomic>

namespace vc {

inline constexpr float kMinDecibels = -100.0f;

struct Levels {
    float peak = 0.0f; // maior |amostra|, linear (1.0 = 0 dBFS)
    float rms = 0.0f;  // raiz da média dos quadrados, linear
};

// Mede um bloco de um canal.
Levels measureBlock(const float* data, int numSamples) noexcept;

// Ganho linear -> dB, com piso em kMinDecibels.
float gainToDecibels(float gain) noexcept;

// Acumula níveis vindos da thread de áudio (push) para a UI ler (read).
// push: guarda o maior pico e o maior RMS desde a última leitura.
// read: devolve o acumulado e zera. Um escritor e um leitor.
class LevelMeter {
public:
    void push(const float* const* channels, int numChannels, int numSamples) noexcept;
    Levels read() noexcept;

private:
    std::atomic<float> peak_{0.0f};
    std::atomic<float> rms_{0.0f};
};

} // namespace vc
