#pragma once
// Atalhos de teclado globais (funcionam com outro programa em primeiro plano, como um jogo ou o Discord).
// Em vez de registrar a tecla no Windows (o que "roubaria" a tecla dos outros apps), o estado das teclas é lido
// ~40 vezes por segundo; assim também dá para ter o modo "segurar para mudar a voz".
#include "AppState.h"

#include <array>
#include <functional>

enum class HotAction { ToggleEffects, HoldEffects, ToggleMute, NextPreset, PrevPreset, ToggleNoise, SwapPreset, Count };

struct Combo {
    int mods = 0; // 1 = Ctrl, 2 = Shift, 4 = Alt
    int vk = 0;   // código de tecla virtual do Windows; 0 = sem atalho
    bool valid() const noexcept { return vk != 0; }
    bool operator==(const Combo&) const = default;
};

class Hotkeys final : private juce::Timer {
public:
    explicit Hotkeys(AppState& state);
    ~Hotkeys() override;

    static constexpr int kCount = static_cast<int>(HotAction::Count);
    static constexpr int kPads = Soundboard::kSlots;   // um atalho opcional por posição do soundboard
    static constexpr int kVoices = 9;                  // Ctrl+Shift+1..9 = 1º..9º favorito
    static constexpr int kMarkers = 16;                    // um atalho por categoria de marcador do Gravador (valem durante a gravação)
    static constexpr int kEffects = vc::kEffectCount;          // um atalho opcional por efeito da cadeia (liga/desliga só ele)
    static constexpr int kTotal = kCount + kPads + kVoices + kMarkers + kEffects; // ações; sons; vozes favoritas; marcadores; efeitos
    static juce::String actionName(HotAction);
    static juce::String actionHelp(HotAction);
    static Combo defaultCombo(HotAction);
    static juce::String describe(Combo);

    Combo combo(HotAction a) const { return combos_[static_cast<std::size_t>(a)]; }
    Combo combo(int index) const { return combos_[static_cast<std::size_t>(index)]; }
    static Combo defaultCombo(int index);
    juce::String nameOf(int index) const; // nome da ação ou do som
    // false (com mensagem) se a combinação é inválida ou já usada por outra ação.
    bool setCombo(HotAction a, Combo c, juce::String& error) { return setCombo(static_cast<int>(a), c, error); }
    bool setCombo(int index, Combo c, juce::String& error);

    bool enabled() const noexcept { return enabled_; }
    void setEnabled(bool on);
    bool soundOn() const noexcept { return sound_; }
    void setSoundOn(bool on);
    bool startOriginal() const noexcept { return startOriginal_; }
    void setStartOriginal(bool on);

    // Aguarda o usuário apertar uma combinação. `done(error)` roda ao terminar (error vazio = deu certo; Esc cancela).
    void beginCapture(HotAction a, std::function<void(const juce::String& error)> done) { beginCapture(static_cast<int>(a), std::move(done)); }
    void beginCapture(int index, std::function<void(const juce::String& error)> done);
    bool capturing() const noexcept { return capturing_; }

    // Chamado quando um atalho de marcador é apertado (categoria 0..15). Devolve true se o marcador foi colocado.
    std::function<bool(int category, const juce::String& comboText)> onMarker;
    static constexpr int firstMarkerIndex() { return kCount + kPads + kVoices; }
    static constexpr int firstEffectIndex() { return firstMarkerIndex() + kMarkers; }
    static juce::String effectName(int effectId); // nome do efeito na cadeia (o mesmo do Editor)

private:
    void timerCallback() override;
    void fire(int index, bool pressed);
    void beep(int hz) const;
    void load();
    void save() const;

    AppState& s_;
    std::array<Combo, kTotal> combos_{};
    std::array<bool, kTotal> wasDown_{};
    bool enabled_ = true, sound_ = true, startOriginal_ = false;
    bool holdActive_ = false, holdBase_ = true;

    bool capturing_ = false;
    int captureFor_ = 0;
    std::function<void(const juce::String&)> captureDone_;
    int captureWait_ = 0; // ignora as teclas já apertadas ao começar a captura
};
