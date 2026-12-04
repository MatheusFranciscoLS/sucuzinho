#pragma once
// Ferramentas offline do Gravador (sem JUCE, fora da thread de áudio): loudness (ITU-R BS.1770), reamostragem de
// alta qualidade, detecção de silêncios e redução de ruído por trecho.
#include <cstdint>
#include <string_view>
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

// ---- remover cliques ----------------------------------------------------------------------------------------------
// Acha estalos curtos (até 3 ms: cliques de boca, estalos de cabo) e troca cada um por uma curva que liga o som antes
// e depois. Trechos mais longos ou parecidos com o resto do som ficam como estão. sensitivity: 1 = normal, mais alto
// pega estalos mais fracos (e arrisca mexer em som de verdade). Devolve o trecho com o mesmo tamanho; clicksFound
// (opcional) diz quantos estalos foram trocados.
std::vector<float> declick(const std::vector<float>& in, double sampleRate, float sensitivity, int* clicksFound = nullptr);

// ---- emenda de regravação ----------------------------------------------------------------------------------------
// Antes de trocar um trecho por um novo, mistura as pontas do novo com o áudio antigo (n amostras de cada lado), para a
// emenda não estalar. O começo casa com o começo de old; o fim casa com o fim de old só se blendEnd (o trecho novo
// termina onde o antigo terminava). n é reduzido se os trechos forem curtos.
void crossfadeEdges(std::vector<float>& fresh, const std::vector<float>& old, std::size_t n, bool blendEnd);

// ---- tempo digitado -----------------------------------------------------------------------------------------------
// "12,5", "1:05.230", "1:02:03" (segundos, minutos:segundos ou horas:minutos:segundos). false se não for tempo válido.
bool parseTimeText(std::string_view text, double& seconds);
// "início fim" (separados por espaço, traço ou ponto e vírgula; fora de ordem é trocado). Com um valor só, end = -1
// (posicionar o cursor). false se vazio, inválido ou com mais de dois valores.
bool parseTimeRange(std::string_view text, double& start, double& end);

} // namespace vc
