#pragma once
// Interface comum de qualquer processador de voz (efeitos hoje; IA e plugins depois da v1).
// Regras da thread de áudio: process() não aloca, não trava e não faz I/O.

namespace vc {

struct ProcessSpec {
    double sampleRate = 48000.0;
    int maxBlockSize = 512;
    int numChannels = 1;
};

class IVoiceProcessor {
public:
    virtual ~IVoiceProcessor() = default;
    // Chamado fora da thread de áudio; pode alocar.
    virtual void prepare(const ProcessSpec& spec) = 0;
    // Processa no lugar. channels[c][i], 0 <= c < numChannels, 0 <= i < numSamples.
    virtual void process(float* const* channels, int numChannels, int numSamples) noexcept = 0;
    virtual void reset() noexcept = 0;
    // Latência própria do processador, em amostras.
    virtual int latencySamples() const noexcept { return 0; }
};

} // namespace vc
