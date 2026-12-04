#pragma once
// Exporta áudio mono para arquivo: WAV (16/24 bits e 32 bits flutuante), FLAC, OGG Vorbis (formatos do JUCE) e MP3
// (Media Foundation do Windows, em vc_core). Tudo local e gratuito.
#include <vc_core/Util.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdint>
#include <vector>

namespace audioexport {

enum class Format { Wav16, Wav24, Wav32f, Flac, Ogg, Mp3 };

struct FormatInfo {
    Format format;
    const char* label; // texto do menu (UTF-8)
    const char* ext;   // sem ponto
};
const std::vector<FormatInfo>& formats();
const FormatInfo& info(Format f);

// Escreve `n` amostras mono de `x` em `file` (substitui o arquivo se existir). Acima de 0 dBFS o excesso é cortado
// (exceto WAV 32 bits flutuante, que guarda o valor como está).
vc::Status write(const juce::File& file, const float* x, std::int64_t n, double sampleRate, Format f);

} // namespace audioexport
