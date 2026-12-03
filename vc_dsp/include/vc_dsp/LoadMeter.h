#pragma once
// Mede quanto do tempo de cada bloco de áudio o processamento consome. Um escritor (thread de áudio),
// um leitor (UI). Sem alocação e sem lock: o escritor acumula e publica com um contador de sequência.
#include <atomic>
#include <cstdint>

namespace vc {

struct LoadStats {
    double maxLoad = 0.0;      // pior bloco: tempo gasto / duração do bloco (1.0 = 100%)
    double avgLoad = 0.0;      // média dos blocos desde a última leitura
    double maxProcessMs = 0.0; // pior tempo de processamento, em ms
    int blocks = 0;            // blocos medidos desde a última leitura
};

class LoadMeter {
public:
    void record(double elapsedSeconds, int numSamples, double sampleRate) noexcept;
    LoadStats read() noexcept;

private:
    // Acumuladores publicados atomicamente; read() troca por zero.
    std::atomic<double> maxLoad_{0.0};
    std::atomic<double> sumLoad_{0.0};
    std::atomic<double> maxMs_{0.0};
    std::atomic<int> blocks_{0};
};

} // namespace vc
