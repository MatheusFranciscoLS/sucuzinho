#pragma once
// Redução de ruído por rede neural (RNNoise, BSD-3), 100% local. Mono, no lugar.
// O RNNoise trabalha em quadros de 480 amostras a 48 kHz (10 ms); em outras taxas o sinal é reamostrado
// (sinc com janela) para 48 kHz e de volta. Atraso fixo: latencySamples() (~30 ms a 48 kHz: 10 ms de quadro + 20 ms internos do RNNoise).
// Uso: prepare() fora da thread de áudio (aloca); process() sem alocação, sem lock, sem I/O.
#include <atomic>
#include <memory>
#include <vector>

struct DenoiseState;

namespace vc {

class NoiseSuppressor {
public:
    NoiseSuppressor();
    ~NoiseSuppressor();
    NoiseSuppressor(const NoiseSuppressor&) = delete;
    NoiseSuppressor& operator=(const NoiseSuppressor&) = delete;

    void prepare(double sampleRate);
    void reset() noexcept; // zera o estado (usar ao ligar a função, para não ouvir resto do áudio antigo)

    // 0 = só o sinal original (atrasado), 1 = totalmente tratado. Pode mudar a qualquer momento.
    void setAmount(float amount) noexcept { amount_.store(amount < 0 ? 0.0f : (amount > 1 ? 1.0f : amount)); }
    float amount() const noexcept { return amount_.load(); }

    // Só para testes: passa o sinal pelo mesmo caminho (quadros, reamostragem) sem a rede neural.
    void setNetworkBypass(bool b) noexcept { bypassNetwork_.store(b); }

    int latencySamples() const noexcept { return latency_; }
    // Probabilidade de voz (0..1) do último quadro processado; serve para mostrar atividade na interface.
    float voiceProbability() const noexcept { return vad_.load(std::memory_order_relaxed); }

    void process(float* x, int n) noexcept;

private:
    // Tabela de interpolação por sinc com janela (reamostragem de taxa fixa).
    struct Kernel {
        int half = 0;             // meia largura, em amostras do domínio de entrada
        int phases = 256;         // sub-posições entre duas amostras
        std::vector<float> table; // (phases + 1) linhas de 2 * half pesos
        void build(double cutoff);
        float interpolate(const float* ring, int mask, long long base, double frac) const noexcept;
    };

    void runFrame() noexcept;

    struct Deleter {
        void operator()(DenoiseState* s) const noexcept;
    };
    std::unique_ptr<DenoiseState, Deleter> state_;

    bool native_ = true;
    int latency_ = 480;
    std::atomic<float> amount_{1.0f};
    std::atomic<bool> bypassNetwork_{false};
    std::atomic<float> vad_{0.0f};

    // quadro de 48 kHz
    std::vector<float> in48_, tmp48_, out48_, dryHist_;
    int fill_ = 0;
    long long frameCount_ = 0;

    // fila de saída a 48 kHz (anel) e quantas amostras já foram escritas nela
    std::vector<float> fifo_;
    int fifoMask_ = 0;
    long long written_ = 0;

    // lado da entrada (taxa do dispositivo -> 48 kHz)
    Kernel upKernel_;
    std::vector<float> hist_;
    int histMask_ = 0;
    long long inTotal_ = 0;
    double tUp_ = 0.0, stepUp_ = 1.0; // posição (em amostras do dispositivo) da próxima amostra de 48 kHz

    // lado da saída (48 kHz -> taxa do dispositivo); posição em amostras de 48 kHz
    Kernel downKernel_;
    double tDown_ = 0.0, stepDown_ = 1.0, tDownStart_ = 0.0;
    long long rdNative_ = -480;
};

} // namespace vc
