#include "HotkeysPage.h"

HotkeysPage::HotkeysPage(AppState& state, Hotkeys& hotkeys) : s_(state), hk_(hotkeys) {
    const auto setup = [this](juce::Label& l, const juce::String& t, float size, bool bold, juce::Colour c) {
        l.setText(t, juce::dontSendNotification);
        l.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
        l.setColour(juce::Label::textColourId, c);
        addAndMakeVisible(l);
    };
    setup(title_, txt("Trocar a voz com uma tecla (sem mexer no microfone)"), 16.0f, true, juce::Colours::white);
    setup(intro_,
          txt("Deixe o Discord, o OBS ou o jogo sempre com o microfone \"CABLE Output\". Fale normalmente: o "
              "Sucuzinho decide se a sua voz sai original ou alterada. Para mudar, use os atalhos abaixo (funcionam "
              "com qualquer programa na frente) ou a chave \"Efeitos ligados\" do Painel."),
          13.0f, false, ui::kMuted);
    intro_.setJustificationType(juce::Justification::topLeft);
    setup(state_, {}, 15.0f, true, ui::kGood);
    setup(voices_, {}, 12.0f, false, ui::kMuted);
    voices_.setJustificationType(juce::Justification::topLeft);
    setup(listTitle_, txt("Atalhos"), 16.0f, true, juce::Colours::white);
    setup(status_, txt("Clique num atalho e aperte a nova combinação. Esc cancela; Delete remove o atalho."), 12.0f,
          false, ui::kMuted);
    setup(optTitle_, txt("Opções"), 16.0f, true, juce::Colours::white);

    for (int i = 0; i < Hotkeys::kCount; ++i) {
        auto& r = rows_[static_cast<std::size_t>(i)];
        const auto a = static_cast<HotAction>(i);
        setup(r.name, Hotkeys::actionName(a), 14.0f, false, juce::Colours::white);
        setup(r.help, Hotkeys::actionHelp(a), 12.0f, false, ui::kMuted);
        addAndMakeVisible(r.key);
        addAndMakeVisible(r.reset);
        r.key.onClick = [this, i] { capture(i); };
        r.reset.onClick = [this, i] {
            juce::String err;
            if (!hk_.setCombo(static_cast<HotAction>(i), Hotkeys::defaultCombo(static_cast<HotAction>(i)), err))
                status_.setText(err, juce::dontSendNotification);
            refreshButtons();
        };
    }
    for (auto* t : {&enabled_, &sound_, &startOriginal_})
        addAndMakeVisible(*t);
    enabled_.setToggleState(hk_.enabled(), juce::dontSendNotification);
    sound_.setToggleState(hk_.soundOn(), juce::dontSendNotification);
    startOriginal_.setToggleState(hk_.startOriginal(), juce::dontSendNotification);
    enabled_.onClick = [this] { hk_.setEnabled(enabled_.getToggleState()); };
    sound_.onClick = [this] { hk_.setSoundOn(sound_.getToggleState()); };
    startOriginal_.onClick = [this] { hk_.setStartOriginal(startOriginal_.getToggleState()); };
    refreshButtons();
    startTimerHz(5);
}

HotkeysPage::~HotkeysPage() { stopTimer(); }

void HotkeysPage::refreshButtons() {
    for (int i = 0; i < Hotkeys::kCount; ++i)
        rows_[static_cast<std::size_t>(i)].key.setButtonText(Hotkeys::describe(hk_.combo(static_cast<HotAction>(i))));
}

void HotkeysPage::capture(int index) {
    if (hk_.capturing())
        return;
    auto& btn = rows_[static_cast<std::size_t>(index)].key;
    btn.setButtonText(txt("Aperte a combinação..."));
    status_.setText(txt("Aguardando você apertar as teclas (Esc cancela)..."), juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, ui::kWarn);
    juce::Component::SafePointer<HotkeysPage> self(this);
    hk_.beginCapture(static_cast<HotAction>(index), [self](const juce::String& error) {
        if (self == nullptr)
            return;
        self->refreshButtons();
        self->status_.setText(error.isEmpty() ? txt("Atalho salvo.") : error, juce::dontSendNotification);
        self->status_.setColour(juce::Label::textColourId, error.isEmpty() ? ui::kGood : ui::kWarn);
    });
}

void HotkeysPage::timerCallback() {
    if (!isShowing())
        return;
    auto& e = s_.engine();
    juce::String t;
    juce::Colour c = ui::kGood;
    if (e.muted()) {
        t = txt("Agora: microfone MUDO");
        c = ui::kWarn;
    } else if (e.effectsEnabled()) {
        const auto* p = s_.current();
        t = txt("Agora: VOZ ALTERADA") + (p ? " (" + AppState::fromUtf8(p->preset.name) + ")" : juce::String());
        c = ui::kAccent;
    } else {
        t = txt("Agora: sua VOZ ORIGINAL");
    }
    state_.setText(t, juce::dontSendNotification);
    state_.setColour(juce::Label::textColourId, c);
    {   // quais vozes cada Ctrl+Shift+número chama agora (os favoritos, na ordem da Biblioteca)
        juce::String v = txt("Vozes favoritas por tecla: ");
        int n = 0;
        for (const auto& e : s_.lib().presets())
            if (e.preset.favorite && n < Hotkeys::kVoices)
                v << (n++ ? "  ·  " : "") << Hotkeys::describe(hk_.combo(Hotkeys::kCount + Hotkeys::kPads + n - 1))
                  << " = " << AppState::fromUtf8(e.preset.name);
        if (n == 0)
            v << txt("marque favoritos (★) na Biblioteca: o 1º vira Ctrl + Shift + 1, o 2º Ctrl + Shift + 2... (até 9).");
        v << txt("  ·  Atalhos de marcador (valem gravando): aba Gravador, Marcadores, Atalhos de marcador.");
        voices_.setText(v, juce::dontSendNotification);
    }
    if (enabled_.getToggleState() != hk_.enabled())
        enabled_.setToggleState(hk_.enabled(), juce::dontSendNotification);
}

void HotkeysPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (auto& c : cards_)
        ui::drawCard(g, c.toFloat());
}

void HotkeysPage::resized() {
    cards_.clear();
    auto r = getLocalBounds().reduced(14);
    const auto card = [&](int h) {
        auto c = r.removeFromTop(h);
        cards_.push_back(c);
        r.removeFromTop(12);
        return c.reduced(14, 10);
    };
    auto a = card(28 + 62 + 32 + 44 + 20);
    title_.setBounds(a.removeFromTop(28));
    intro_.setBounds(a.removeFromTop(62));
    state_.setBounds(a.removeFromTop(32));
    voices_.setBounds(a.removeFromTop(44));

    auto l = card(28 + Hotkeys::kCount * 48 + 26 + 20);
    listTitle_.setBounds(l.removeFromTop(28));
    for (auto& row : rows_) {
        auto line = l.removeFromTop(44);
        auto top = line.removeFromTop(26);
        row.name.setBounds(top.removeFromLeft(280));
        row.reset.setBounds(top.removeFromRight(80).reduced(0, 1));
        top.removeFromRight(6);
        row.key.setBounds(top.removeFromRight(220).reduced(0, 1));
        row.help.setBounds(line);
        l.removeFromTop(4);
    }
    status_.setBounds(l.removeFromTop(24));

    auto o = card(28 + 3 * 30 + 20);
    optTitle_.setBounds(o.removeFromTop(28));
    enabled_.setBounds(o.removeFromTop(30));
    sound_.setBounds(o.removeFromTop(30));
    startOriginal_.setBounds(o.removeFromTop(30));
}
