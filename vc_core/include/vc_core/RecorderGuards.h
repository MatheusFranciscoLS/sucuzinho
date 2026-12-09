#pragma once
// Regras simples do Gravador sem JUCE: espaço em disco durante a gravação e legibilidade do texto sobre as cores.
#include <cstdint>
#include <cstddef>

namespace vc {

// Durante a gravação o áudio também vai para um arquivo de recuperação em disco (32 bits flutuante, mono).
enum class DiskLevel { Ok, Low, Critical, Stop };

inline constexpr std::uint64_t kDiskLowBytes = 2ull * 1024 * 1024 * 1024;      // abaixo disso: avisa
inline constexpr std::uint64_t kDiskCriticalBytes = 500ull * 1024 * 1024;       // abaixo disso: aviso forte
inline constexpr std::uint64_t kDiskStopBytes = 100ull * 1024 * 1024;           // abaixo disso: para a gravação e guarda o que tem

DiskLevel diskLevel(std::uint64_t freeBytes) noexcept;
// Quantos minutos de gravação ainda cabem no disco na taxa dada (4 bytes por amostra, mono).
double minutesOfRecordingLeft(std::uint64_t freeBytes, double sampleRate) noexcept;

// Queda do áudio durante a gravação: o motor deixa de rodar (microfone ou cabo desconectado, serviço de áudio reiniciado).
// Sem áudio chegando, a gravação ficaria mais curta que o tempo real e os marcadores sairiam do lugar; por isso para.
class OutageWatch {
public:
    explicit OutageWatch(double limitSeconds = 1.5) noexcept : limit_(limitSeconds > 0.0 ? limitSeconds : 0.1) {}
    // Chamar a cada tick com o intervalo em segundos. true quando o motor ficou parado por limitSeconds seguidos.
    bool update(bool engineRunning, double dtSeconds) noexcept {
        if (engineRunning) {
            off_ = 0.0;
            return false;
        }
        off_ += dtSeconds;
        return off_ >= limit_;
    }
    void reset() noexcept { off_ = 0.0; }
    double offSeconds() const noexcept { return off_; }

private:
    double limit_;
    double off_ = 0.0;
};

// Estouro (clipping) de um trecho já gravado: mesma regra do Painel (3 amostras seguidas a -0,1 dBFS ou mais contam como 1 estouro).
struct ClipStats {
    float peak = 0.0f;            // maior valor absoluto, 0..1 (ou mais, se já veio acima do teto)
    std::int64_t events = 0;      // quantas sequências de estouro
};
ClipStats measureClipping(const float* x, std::size_t n) noexcept;

// Texto preto (true) ou branco (false) sobre uma cor 0xRRGGBB, pelo brilho percebido.
bool darkTextOn(std::uint32_t rgb) noexcept;

} // namespace vc
