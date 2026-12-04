#pragma once
// Clique de teste para medir a latência pelo cabo: o app toca o clique na saída e procura o mesmo clique na entrada do cabo.
// A busca usa correlação normalizada, então uma voz tocando ao mesmo tempo no cabo não é confundida com o clique.
#include <vector>

namespace vc {

// Rajada de 3 kHz com janela suave, 3 ms, amplitude de pico 0,35. Mono.
std::vector<float> makeClick(double sampleRate);

struct ClickHit {
    int index = -1;     // primeira amostra do clique em `x`, ou -1 se não achou
    float score = 0.0f; // correlação normalizada (0..1)
};

// Procura `click` em `x`. Só aceita se a correlação passar de `minScore` e o clique couber inteiro.
ClickHit findClick(const float* x, int n, const std::vector<float>& click, float minScore = 0.6f);

} // namespace vc
