#pragma once
// Codificador MP3 usando o Media Foundation do Windows (já vem no Windows 10/11; sem biblioteca extra, sem custo).
// Só existe no Windows. O áudio é mono; se o codificador do Windows recusar mono, grava em estéreo (duas cópias).
#include <vc_core/Util.h>

#include <cstdint>
#include <filesystem>

namespace vc {

inline constexpr int kMp3DefaultKbps = 192;

// Escreve `frames` amostras mono (-1..1) em `file`. kbps: 128, 160, 192, 224, 256 ou 320. Taxas diferentes de
// 32/44,1/48 kHz são convertidas para 48 kHz antes de codificar.
Status encodeMp3(const std::filesystem::path& file, const float* mono, std::int64_t frames, double sampleRate,
                 int kbps = kMp3DefaultKbps);

} // namespace vc
