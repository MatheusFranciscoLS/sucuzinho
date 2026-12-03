#pragma once
// Decodificador de arquivos OGG Opus (extensão .ogg/.opus; formato dos áudios do WhatsApp e do Discord).
// O JUCE só lê OGG Vorbis, então o Soundboard usa isto como segunda tentativa. Sem JUCE e sem dependência de UI.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vc {

struct DecodedAudio {
    std::vector<float> mono; // estéreo é misturado em mono
    double sampleRate = 48000.0;
};

// Retorna true e preenche `out`; senão retorna false e `error` explica (em português).
// `maxSeconds` limita o tamanho decodificado (protege a memória contra arquivo malicioso).
bool decodeOggOpus(const std::uint8_t* data, std::size_t size, double maxSeconds, DecodedAudio& out,
                   std::string& error);

// true se o conteúdo parece um OGG com fluxo Opus (começa com "OggS" e traz "OpusHead" na primeira página).
bool looksLikeOggOpus(const std::uint8_t* data, std::size_t size);

} // namespace vc
