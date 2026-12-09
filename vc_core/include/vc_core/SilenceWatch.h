#pragma once
// Detecta "o microfone está mandando silêncio total": o pico da entrada fica no zero digital por vários segundos
// seguidos enquanto o áudio está passando. Causas comuns: botão de mudo do headset, bloqueio de privacidade do
// Windows, microfone errado. Ruído de sala (mesmo -70 dBFS) NÃO conta como silêncio. Sem JUCE e sem alocação.
namespace vc {

class SilenceWatch {
public:
    // limitSeconds: quantas leituras de 1 s seguidas em silêncio disparam o aviso (mínimo 1).
    // floorLinear: pico (0..1) abaixo do qual a leitura conta como silêncio total (padrão ~ -80 dBFS).
    explicit SilenceWatch(int limitSeconds = 10, float floorLinear = 1.0e-4f) noexcept
        : limit_(limitSeconds < 1 ? 1 : limitSeconds), floor_(floorLinear) {}

    // Uma leitura por segundo. `active`: o áudio está passando (senão não há o que avaliar e a contagem zera).
    // Devolve true enquanto o silêncio durar `limit` segundos ou mais.
    bool update(float peakLinear, bool active) noexcept {
        if (!active || peakLinear >= floor_) {
            silent_ = 0;
            return false;
        }
        if (silent_ < 1000000)
            ++silent_;
        return silent_ >= limit_;
    }

    int silentSeconds() const noexcept { return silent_; }
    void reset() noexcept { silent_ = 0; }

private:
    int limit_;
    float floor_;
    int silent_ = 0;
};

} // namespace vc
