#pragma once
// Autoteste de exportação (uso de desenvolvimento): "Sucuzinho.exe --autoteste-exportar <pasta>" grava um tom de 2 s em
// todos os formatos, lê cada arquivo de volta e escreve o resultado em <pasta>\resultado.txt. Não abre janela.
#include <juce_events/juce_events.h>

void runExportSelfTest(const juce::File& dir);

// Autoteste da imagem colada: "Sucuzinho.exe --autoteste-colar <pasta>" decodifica um bitmap do Windows montado na hora (de baixo
// para cima e de cima para baixo, 24 e 32 bits), confere os pixels e grava o PNG quadrado que vira a foto da voz.
void runPasteSelfTest(const juce::File& dir);

// Autoteste da onda: "Sucuzinho.exe --autoteste-onda <pasta>" monta uma gravação com 3 vozes, manda cliques e arrastos sintéticos
// (sem usar o mouse do PC) para a onda e a visão geral e confere: clique seleciona a voz, botão direito avisa a amostra, as três
// alças (fade in, fade out e volume) devolvem os valores arrastados e a visão geral rola e seleciona.
void runWaveSelfTest(const juce::File& dir);

// Autoteste do microfone padrão do Windows: "Sucuzinho.exe --autoteste-padrao <pasta>" lê os três padrões de captura, põe o CABLE Output como
// padrão, lê de volta, devolve os originais e confere que voltaram. MEXE no Windows por uns instantes e sempre tenta devolver.
void runDefaultMicSelfTest(const juce::File& dir);
// Só lê (não muda nada): "Sucuzinho.exe --ler-padrao <pasta>" escreve os nomes dos três padrões de captura em padrao_atual.txt.
void runDefaultMicRead(const juce::File& dir);
// Muda de verdade: "Sucuzinho.exe --definir-padrao <começo do nome do microfone>" põe esse microfone como padrão nos três papéis (simula o usuário trocando por fora).
void runDefaultMicSet(const juce::String& namePrefix);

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
