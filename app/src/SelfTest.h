#pragma once
// Autoteste de exportação (uso de desenvolvimento): "Sucuzinho.exe --autoteste-exportar <pasta>" grava um tom de 2 s em
// todos os formatos, lê cada arquivo de volta e escreve o resultado em <pasta>\resultado.txt. Não abre janela.
#include <juce_events/juce_events.h>

void runExportSelfTest(const juce::File& dir);

// Autoteste de gravação longa (desenvolvimento): "Sucuzinho.exe --instancia-teste --autoteste-longa <minutos> <relatorio.txt>"
// grava do jeito do Gravador (fila da thread de áudio, vetor em memória e arquivo de recuperação) pelo tempo pedido, com o
// microfone de verdade, e escreve no relatório: duração medida, amostras recebidas, perdas, uso de memória e disco.
#include <functional>
class AudioEngine;
class LongRecordingSelfTest final : private juce::Timer {
public:
    LongRecordingSelfTest(AudioEngine& engine, double minutes, const juce::File& report, std::function<void()> done);
    ~LongRecordingSelfTest() override;

private:
    void timerCallback() override;
    void drain();
    void finish(const juce::String& verdict);

    AudioEngine& e_;
    double seconds_;
    juce::File report_;
    std::function<void()> done_;
    std::vector<float> all_;
    std::unique_ptr<juce::FileOutputStream> raw_;
    juce::File rawFile_;
    std::uint64_t lost_ = 0, frames_ = 0;
    double t0_ = 0.0, tStart_ = 0.0, nextLog_ = 60.0, rate_ = 0.0;
    float peak_ = 0.0f;
    std::size_t peakMem_ = 0;
    int phase_ = 0;
};
