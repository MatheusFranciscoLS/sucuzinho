#pragma once
// Atalhos de teclado globais (funcionam com outro programa em primeiro plano, como um jogo ou o Discord).
// Em vez de registrar a tecla no Windows (o que "roubaria" a tecla dos outros apps), o estado das teclas é lido
// ~40 vezes por segundo; assim também dá para ter o modo "segurar para mudar a voz".
#include "AppState.h"

#include <array>
#include <functional>

enum class HotAction { ToggleEffects, HoldEffects, ToggleMute, NextPreset, PrevPreset, Count };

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
    static juce::String actionName(HotAction);
    static juce::String actionHelp(HotAction);
    static Combo defaultCombo(HotAction);
    static juce::String describe(Combo);

    Combo combo(HotAction a) const { return combos_[static_cast<std::size_t>(a)]; }
    // false (com mensagem) se a combinação é inválida ou já usada por outra ação.
    bool setCombo(HotAction a, Combo c, juce::String& error);

    bool enabled() const noexcept { return enabled_; }
    void setEnabled(bool on);
    bool soundOn() const noexcept { return sound_; }
    void setSoundOn(bool on);
    bool startOriginal() const noexcept { return startOriginal_; }
    void setStartOriginal(bool on);

    // Aguarda o usuário apertar uma combinação. `done(error)` roda ao terminar (error vazio = deu certo; Esc cancela).
    void beginCapture(HotAction a, std::function<void(const juce::String& error)> done);
    bool capturing() const noexcept { return capturing_; }

private:
    void timerCallback() override;
    void fire(HotAction a, bool pressed);
    void beep(int hz) const;
    void load();
    void save() const;

    AppState& s_;
    std::array<Combo, kCount> combos_{};
    std::array<bool, kCount> wasDown_{};
    bool enabled_ = true, sound_ = true, startOriginal_ = false;
    bool holdActive_ = false, holdBase_ = true;

    bool capturing_ = false;
    HotAction captureFor_ = HotAction::ToggleEffects;
    std::function<void(const juce::String&)> captureDone_;
    int captureWait_ = 0; // ignora as teclas já apertadas ao começar a captura
};
