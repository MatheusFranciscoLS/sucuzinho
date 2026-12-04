#pragma once
// Ferramentas offline do Gravador (sem JUCE, fora da thread de áudio): loudness (ITU-R BS.1770), reamostragem de
// alta qualidade, detecção de silêncios e redução de ruído por trecho.
#include <cstdint>
#include <utility>
#include <vector>

namespace vc {

// ---- loudness -----------------------------------------------------------------------------------------------------
struct LoudnessResult {
    double integratedLufs = -120.0; // com as duas portas (absoluta -70 LUFS e relativa -10 LU); -120 se o áudio é curto/mudo
    double truePeakDb = -120.0;     // pico verdadeiro estimado (4x de sobreamostragem), dBTP
    double samplePeakDb = -120.0;
    bool valid = false;             // false: menos de 400 ms de áudio ou tudo abaixo da porta absoluta
};
// Mono. Medida K-ponderada de BS.1770 (blocos de 400 ms com 75% de sobreposição).
LoudnessResult measureLoudness(const float* x, std::size_t n, double sampleRate);
// Ganho em dB para chegar a `targetLufs` sem passar de `ceilingDb` de pico verdadeiro. `limited` diz se o teto mandou.
double loudnessGainDb(const LoudnessResult& m, double targetLufs, double ceilingDb, bool& limited);

// ---- reamostragem -------------------------------------------------------------------------------------------------
// sinc com janela de Blackman-Harris (24 cruzamentos por lado), filtro anti-aliasing quando reduz a taxa.
// O tamanho de saída é round(n * dst / src): a duração se mantém.
std::vector<float> resample(const std::vector<float>& in, double srcRate, double dstRate);

// ---- silêncios ----------------------------------------------------------------------------------------------------
struct SilenceOptions {
    double thresholdDb = -45.0; // abaixo disso (RMS de 10 ms) é silêncio
    double minSeconds = 0.6;    // só silêncios mais longos que isso
    double keepSeconds = 0.25;  // sobra desse tempo de cada lado (respiração, cauda)
    bool protectStart = true;   // não corta o silêncio do início da gravação (mantém a origem do tempo para o vídeo)
};
// Trechos [início, fim) a apagar, em ordem.
std::vector<std::pair<std::int64_t, std::int64_t>> findSilences(const float* x, std::size_t n, double sampleRate,
                                                                const SilenceOptions& o);

// ---- redução de ruído (RNNoise) -----------------------------------------------------------------------------------
// Devolve o trecho tratado, com o mesmo tamanho (o atraso do filtro é compensado). amount 0..1.
std::vector<float> denoise(const std::vector<float>& in, double sampleRate, float amount);

} // namespace vc
