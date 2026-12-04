#pragma once
// Taxa de quadros exata (fração inteira, sem ponto flutuante) e timecode, incluindo drop frame.
// Usado pela exportação para o DaVinci Resolve: cada posição é convertida direto da amostra absoluta, nunca somando
// durações arredondadas (assim não há deriva em gravações longas).
#include <cstdint>
#include <string>
#include <vector>

namespace vc {

struct FrameRate {
    int num = 24;
    int den = 1;
    bool drop = false; // drop frame: só faz sentido em 29,97 e 59,94
    bool operator==(const FrameRate&) const = default;
};

// 23,976 · 24 · 25 · 29,97 · 29,97 drop frame · 30 · 50 · 59,94 · 60
const std::vector<FrameRate>& frameRates();
std::string frameRateLabel(const FrameRate& fr);   // "23,976 fps", "29,97 fps DF"...
int nominalFps(const FrameRate& fr);               // 24, 24, 25, 30, 30, 50, 60...

// Posição em quadros (arredondada ao quadro mais próximo) de uma amostra absoluta. sampleRate em Hz inteiros.
std::int64_t samplesToFrames(std::int64_t samples, int sampleRate, const FrameRate& fr);

// Contagem de quadros desde 00:00:00:00 para texto "HH:MM:SS:FF" ("HH:MM:SS;FF" em drop frame).
std::string formatTimecode(std::int64_t frames, const FrameRate& fr);
// Faz o caminho inverso; aceita ":" ou ";" antes dos quadros. false se o texto é inválido.
bool parseTimecode(const std::string& text, const FrameRate& fr, std::int64_t& frames);

} // namespace vc
