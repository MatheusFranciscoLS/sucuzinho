#pragma once
// Limitador de pico com antecipação (lookahead ~1,5 ms): nenhum pico passa do teto, sem corte duro.
// Uso: prepare() uma vez; process() em blocos (mono, no lugar). Sem alocação em process(). Uma thread só.
#include <vector>

namespace vc {

class Limiter {
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    // 0 dBFS = 1.0. Pode ser chamado a qualquer momento da thread que processa.
    void setCeilingDb(float db) noexcept;
    void setReleaseMs(float ms) noexcept;
    int latencySamples() const noexcept { return look_; }
    // Maior redução de ganho (em dB, >= 0) desde a última chamada; para mostrar na interface.
    float takeReductionDb() noexcept;

    void process(float* x, int n) noexcept;

private:
    double sr_ = 48000.0;
    int look_ = 72;
    float ceiling_ = 0.891f; // -1 dBFS
    float releaseCoef_ = 0.999f;
    std::vector<float> delay_, req_, minRing_;
    int dPos_ = 0, rPos_ = 0, mPos_ = 0;
    double avgSum_ = 0.0;
    float out_ = 1.0f, maxReduction_ = 1.0f;
};

} // namespace vc
