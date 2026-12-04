#pragma once
// Regras simples do Gravador sem JUCE: espaço em disco durante a gravação e legibilidade do texto sobre as cores.
#include <cstdint>

namespace vc {

// Durante a gravação o áudio também vai para um arquivo de recuperação em disco (32 bits flutuante, mono).
enum class DiskLevel { Ok, Low, Critical, Stop };

inline constexpr std::uint64_t kDiskLowBytes = 2ull * 1024 * 1024 * 1024;      // abaixo disso: avisa
inline constexpr std::uint64_t kDiskCriticalBytes = 500ull * 1024 * 1024;       // abaixo disso: aviso forte
inline constexpr std::uint64_t kDiskStopBytes = 100ull * 1024 * 1024;           // abaixo disso: para a gravação e guarda o que tem

DiskLevel diskLevel(std::uint64_t freeBytes) noexcept;
// Quantos minutos de gravação ainda cabem no disco na taxa dada (4 bytes por amostra, mono).
double minutesOfRecordingLeft(std::uint64_t freeBytes, double sampleRate) noexcept;

// Texto preto (true) ou branco (false) sobre uma cor 0xRRGGBB, pelo brilho percebido.
bool darkTextOn(std::uint32_t rgb) noexcept;

} // namespace vc
