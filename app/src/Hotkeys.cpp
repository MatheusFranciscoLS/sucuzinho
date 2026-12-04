#include "Hotkeys.h"
#include "Text.h"

#include <vc_core/Recording.h>

#include <thread>

#define NOMINMAX
#include <windows.h>

namespace {
constexpr int kCtrl = 1, kShift = 2, kAlt = 4;

bool down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

int modsNow() { return (down(VK_CONTROL) ? kCtrl : 0) | (down(VK_SHIFT) ? kShift : 0) | (down(VK_MENU) ? kAlt : 0); }

bool isModifierKey(int vk) {
    switch (vk) {
    case VK_SHIFT: case VK_CONTROL: case VK_MENU: case VK_LSHIFT: case VK_RSHIFT: case VK_LCONTROL:
    case VK_RCONTROL: case VK_LMENU: case VK_RMENU: case VK_LWIN: case VK_RWIN: case VK_CAPITAL:
    case VK_NUMLOCK: case VK_SCROLL:
        return true;
    default:
        return false;
    }
}

bool isFunctionKey(int vk) { return vk >= VK_F1 && vk <= VK_F24; }

juce::String keyOf(int index) {
    static const char* k[] = {"hk.toggle", "hk.hold", "hk.mute", "hk.next", "hk.prev", "hk.noise", "hk.swap"};
    if (index < Hotkeys::kCount)
        return juce::String(k[index]);
    if (index < Hotkeys::kCount + Hotkeys::kPads)
        return "hk.pad." + juce::String(index - Hotkeys::kCount);
    if (index < Hotkeys::firstMarkerIndex())
        return "hk.voice." + juce::String(index - Hotkeys::kCount - Hotkeys::kPads);
    if (index < Hotkeys::firstEffectIndex())
        return "hk.marker." + juce::String(index - Hotkeys::firstMarkerIndex());
    return "hk.fx." + juce::String(index - Hotkeys::firstEffectIndex());
}
} // namespace

juce::String Hotkeys::actionName(HotAction a) {
    switch (a) {
    case HotAction::ToggleEffects: return txt("Ligar/desligar a voz alterada");
    case HotAction::HoldEffects: return txt("Segurar para alterar a voz");
    case HotAction::ToggleMute: return txt("Silenciar o microfone");
    case HotAction::NextPreset: return txt("Próximo preset");
    case HotAction::PrevPreset: return txt("Preset anterior");
    case HotAction::ToggleNoise: return txt("Ligar/desligar a redução de ruído");
    case HotAction::SwapPreset: return txt("Alternar com o preset anterior");
    default: return {};
    }
}

juce::String Hotkeys::actionHelp(HotAction a) {
    switch (a) {
    case HotAction::ToggleEffects: return txt("Aperta uma vez: muda a voz. Aperta de novo: volta à sua voz normal.");
    case HotAction::HoldEffects: return txt("A voz só muda enquanto você segura a tecla; ao soltar, volta como estava.");
    case HotAction::ToggleMute: return txt("Corta o som que sai para os outros apps (sem mexer no Discord).");
    case HotAction::NextPreset: return txt("Passa para o próximo favorito (ou próximo preset, se não houver favoritos).");
    case HotAction::PrevPreset: return txt("Volta ao favorito anterior.");
    case HotAction::ToggleNoise: return txt("Liga ou desliga o filtro que tira chiado, ventilador e barulho de teclado.");
    case HotAction::SwapPreset: return txt("Troca entre o preset de agora e o usado logo antes. Aperte de novo para voltar.");
    default: return {};
    }
}

Combo Hotkeys::defaultCombo(HotAction a) {
    switch (a) {
    case HotAction::ToggleEffects: return {kCtrl | kShift, VK_F9};
    case HotAction::HoldEffects: return {kCtrl | kShift, VK_F10};
    case HotAction::ToggleMute: return {kCtrl | kShift, VK_F8};
    case HotAction::NextPreset: return {kCtrl | kShift, VK_F12};
    case HotAction::PrevPreset: return {kCtrl | kShift, VK_F11};
    case HotAction::ToggleNoise: return {kCtrl | kShift, VK_F7};
    case HotAction::SwapPreset: return {kCtrl | kShift, VK_F6};
    default: return {};
    }
}

Combo Hotkeys::defaultCombo(int index) {
    if (index < kCount)
        return defaultCombo(static_cast<HotAction>(index));
    if (index >= firstEffectIndex())
        return {}; // atalhos por efeito começam sem tecla: o dono escolhe os que quer
    if (index >= firstMarkerIndex()) { // Alt + Shift + 1 2 3 4 5 6 7 8 9 0 Q W E R T Y (as mesmas teclas do Gravador)
        static constexpr int keys[kMarkers] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '0', 'Q', 'W', 'E', 'R', 'T', 'Y'};
        return {kShift | kAlt, keys[index - firstMarkerIndex()]};
    }
    if (index >= kCount + kPads)
        return {kCtrl | kShift, '1' + (index - kCount - kPads)};
    return {};
}

juce::String Hotkeys::describe(Combo c) {
    if (!c.valid())
        return txt("(nenhum)");
    juce::String s;
    if (c.mods & kCtrl) s << "Ctrl + ";
    if (c.mods & kShift) s << "Shift + ";
    if (c.mods & kAlt) s << "Alt + ";
    UINT sc = MapVirtualKeyW(static_cast<UINT>(c.vk), MAPVK_VK_TO_VSC);
    LONG lparam = static_cast<LONG>(sc << 16);
    switch (c.vk) { // teclas "estendidas" precisam do bit 24 para o nome sair certo
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_INSERT: case VK_DELETE: case VK_HOME:
    case VK_END: case VK_PRIOR: case VK_NEXT: case VK_DIVIDE:
        lparam |= (1 << 24);
        break;
    default: break;
    }
    wchar_t name[64] = {};
    if (GetKeyNameTextW(lparam, name, 64) > 0)
        s << juce::String(name);
    else
        s << "VK " << c.vk;
    return s;
}

juce::String Hotkeys::effectName(int effectId) {
    for (const auto& e : vc::effectCatalog())
        if (e.chainIndex == effectId)
            return AppState::fromUtf8(e.name);
    return {};
}

juce::String Hotkeys::nameOf(int index) const {
    if (index < kCount)
        return actionName(static_cast<HotAction>(index));
    if (index >= firstEffectIndex())
        return txt("Ligar/desligar: ") + effectName(index - firstEffectIndex());
    if (index >= firstMarkerIndex())
        return txt("Marcador ") + juce::String::fromUTF8(vc::markerShortName(index - firstMarkerIndex()));
    if (index >= kCount + kPads)
        return txt("Voz favorita ") + juce::String(index - kCount - kPads + 1);
    const auto& pad = s_.soundboard().pad(index - kCount);
    return txt("Som: ") + (pad.used ? pad.name : txt("(vazio)"));
}

Hotkeys::Hotkeys(AppState& state) : s_(state) {
    for (int i = 0; i < kTotal; ++i)
        combos_[static_cast<std::size_t>(i)] = defaultCombo(i);
    load();
    if (startOriginal_)
        s_.engine().setEffectsEnabled(false);
    startTimerHz(40);
}

Hotkeys::~Hotkeys() { stopTimer(); }

void Hotkeys::load() {
    auto& p = s_.engine().settings();
    enabled_ = p.getBoolValue("hk.enabled", true);
    sound_ = p.getBoolValue("hk.sound", true);
    startOriginal_ = p.getBoolValue("hk.startOriginal", false);
    for (int i = 0; i < kTotal; ++i) {
        const auto v = p.getValue(keyOf(i));
        if (v.isEmpty())
            continue;
        Combo c{v.upToFirstOccurrenceOf(",", false, false).getIntValue(),
                v.fromFirstOccurrenceOf(",", false, false).getIntValue()};
        if (c.mods < 0 || c.mods > 7 || c.vk < 0 || c.vk > 254 || isModifierKey(c.vk))
            continue; // valor estranho no arquivo: mantém o padrão
        combos_[static_cast<std::size_t>(i)] = c;
    }
}

void Hotkeys::save() const {
    auto& p = s_.engine().settings();
    p.setValue("hk.enabled", enabled_);
    p.setValue("hk.sound", sound_);
    p.setValue("hk.startOriginal", startOriginal_);
    for (int i = 0; i < kTotal; ++i) {
        const auto c = combos_[static_cast<std::size_t>(i)];
        p.setValue(keyOf(i), juce::String(c.mods) + "," + juce::String(c.vk));
    }
    p.saveIfNeeded();
}

bool Hotkeys::setCombo(int index, Combo c, juce::String& error) {
    if (c.valid()) {
        if (isModifierKey(c.vk)) {
            error = txt("Escolha uma tecla (não só Ctrl, Shift ou Alt).");
            return false;
        }
        if (c.mods == 0 && !isFunctionKey(c.vk)) {
            error = txt("Use Ctrl, Shift ou Alt junto, senão a tecla dispararia enquanto você digita (teclas F1 a F24 podem ir sozinhas).");
            return false;
        }
        for (int i = 0; i < kTotal; ++i)
            if (i != index && combos_[static_cast<std::size_t>(i)] == c) {
                error = txt("Essa combinação já é usada em \"") + nameOf(i) + "\".";
                return false;
            }
    }
    combos_[static_cast<std::size_t>(index)] = c;
    save();
    return true;
}

void Hotkeys::setEnabled(bool on) {
    enabled_ = on;
    if (!on && holdActive_) { // não deixa a voz presa no estado "segurando"
        s_.engine().setEffectsEnabled(holdBase_);
        holdActive_ = false;
    }
    save();
}
void Hotkeys::setSoundOn(bool on) { sound_ = on; save(); }
void Hotkeys::setStartOriginal(bool on) { startOriginal_ = on; save(); }

void Hotkeys::beginCapture(int index, std::function<void(const juce::String&)> done) {
    capturing_ = true;
    captureFor_ = index;
    captureDone_ = std::move(done);
    captureWait_ = 6; // ~150 ms para soltar o clique/teclas antes de escutar
}

void Hotkeys::beep(int hz) const {
    if (!sound_)
        return;
    std::thread([hz] { ::Beep(static_cast<DWORD>(hz), 60); }).detach();
}

void Hotkeys::fire(int index, bool pressed) {
    auto& eng = s_.engine();
    if (index >= firstEffectIndex()) { // liga/desliga só esse efeito, sem trocar de preset
        if (pressed) {
            const int id = index - firstEffectIndex();
            const bool on = !eng.chain().isEnabled(id);
            s_.setEffectOn(id, on);
            beep(on ? 1050 : 650);
        }
        return;
    }
    if (index >= firstMarkerIndex()) { // marcador do Gravador (só vale gravando; a tela decide e mostra o aviso)
        if (pressed && onMarker && onMarker(index - firstMarkerIndex(), describe(combos_[static_cast<std::size_t>(index)])))
            beep(1000);
        return;
    }
    if (index >= kCount + kPads) { // N-ésimo favorito (na ordem da Biblioteca)
        if (!pressed)
            return;
        int n = index - kCount - kPads;
        for (const auto& e : s_.lib().presets())
            if (e.preset.favorite && n-- == 0) {
                s_.apply(e.preset.id);
                beep(900);
                break;
            }
        return;
    }
    if (index >= kCount) { // som do soundboard
        if (pressed)
            s_.soundboard().play(index - kCount);
        return;
    }
    switch (static_cast<HotAction>(index)) {
    case HotAction::ToggleEffects:
        if (pressed) {
            eng.setEffectsEnabled(!eng.effectsEnabled());
            beep(eng.effectsEnabled() ? 1100 : 700);
        }
        break;
    case HotAction::HoldEffects:
        if (pressed && !holdActive_) {
            holdBase_ = eng.effectsEnabled();
            holdActive_ = true;
            eng.setEffectsEnabled(true);
            if (!holdBase_)
                beep(1100);
        } else if (!pressed && holdActive_) {
            holdActive_ = false;
            eng.setEffectsEnabled(holdBase_);
            if (!holdBase_)
                beep(700);
        }
        break;
    case HotAction::ToggleMute:
        if (pressed) {
            eng.setMuted(!eng.muted());
            beep(eng.muted() ? 500 : 800);
        }
        break;
    case HotAction::NextPreset:
        if (pressed) {
            s_.stepPreset(+1);
            beep(900);
        }
        break;
    case HotAction::PrevPreset:
        if (pressed) {
            s_.stepPreset(-1);
            beep(900);
        }
        break;
    case HotAction::SwapPreset:
        if (pressed && s_.swapPreset())
            beep(900);
        break;
    case HotAction::ToggleNoise:
        if (pressed) {
            eng.setNoiseReduction(!eng.noiseReduction());
            eng.settings().setValue("noise", eng.noiseReduction());
            eng.settings().saveIfNeeded();
            beep(eng.noiseReduction() ? 1000 : 600);
        }
        break;
    default: break;
    }
}

void Hotkeys::timerCallback() {
    if (capturing_) {
        if (captureWait_ > 0) {
            --captureWait_;
            return;
        }
        if (down(VK_ESCAPE)) {
            capturing_ = false;
            if (auto cb = std::move(captureDone_))
                cb(txt("Cancelado."));
            return;
        }
        for (int vk = 8; vk < 255; ++vk) {
            if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2 ||
                vk == VK_CANCEL || isModifierKey(vk) || !down(vk))
                continue;
            Combo c{modsNow(), vk};
            if (vk == VK_DELETE || vk == VK_BACK)
                c = {}; // Delete/Backspace limpam o atalho
            juce::String err;
            const bool ok = setCombo(captureFor_, c, err);
            capturing_ = false;
            if (auto cb = std::move(captureDone_))
                cb(ok ? juce::String() : err);
            wasDown_.fill(true); // não dispara a ação com a tecla que acabou de ser escolhida
            return;
        }
        return;
    }

    if (!enabled_)
        return;
    const int mods = modsNow();
    for (int i = 0; i < kTotal; ++i) {
        const auto c = combos_[static_cast<std::size_t>(i)];
        const bool isDown = c.valid() && mods == c.mods && down(c.vk);
        if (isDown != wasDown_[static_cast<std::size_t>(i)]) {
            wasDown_[static_cast<std::size_t>(i)] = isDown;
            fire(i, isDown);
        }
    }
}
