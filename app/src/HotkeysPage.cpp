#include "HotkeysPage.h"

HotkeysPage::HotkeysPage(AppState& state, Hotkeys& hotkeys) : s_(state), hk_(hotkeys) {
    const auto setup = [this](juce::Label& l, const juce::String& t, float size, bool bold, juce::Colour c) {
        l.setText(t, juce::dontSendNotification);
        l.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
        l.setColour(juce::Label::textColourId, c);
        l.setBorderSize({});
        addAndMakeVisible(l);
    };
    setup(state_, {}, 20.0f, true, ui::kGood);
    setup(intro_,
          txt("Deixe o Discord, o OBS ou o jogo sempre com o microfone \"CABLE Output\" e fale normalmente: o Sucuzinho "
              "decide se a voz sai original ou alterada. Os atalhos funcionam com qualquer programa na frente."),
          13.0f, false, ui::kMuted);
    intro_.setJustificationType(juce::Justification::topLeft);
    intro_.setMinimumHorizontalScale(1.0f);
    setup(status_, txt("Clique num atalho e aperte a nova combinação. Esc cancela; Delete remove o atalho."), 12.5f,
          false, ui::kMuted);
    setup(markersHint_, txt("Atalhos de marcador, que valem gravando, ficam no Gravador, em Marcadores."), 13.0f, false,
          ui::kMuted);
    setup(favEmpty_,
          txt("Marque ★ nos presets da Biblioteca: o 1º favorito vira Ctrl + Shift + 1, o 2º Ctrl + Shift + 2, até o 9º."),
          13.0f, false, ui::kMuted);
    favEmpty_.setJustificationType(juce::Justification::topLeft);
    favEmpty_.setMinimumHorizontalScale(1.0f); // quebra linha em vez de espremer
    for (auto& l : voiceNames_)
        setup(l, {}, 13.5f, false, ui::kText);

    for (int i = 0; i < Hotkeys::kCount; ++i) {
        auto& r = rows_[static_cast<std::size_t>(i)];
        const auto a = static_cast<HotAction>(i);
        setup(r.name, Hotkeys::actionName(a), 14.0f, true, ui::kText);
        setup(r.help, Hotkeys::actionHelp(a), 12.5f, false, ui::kMuted);
        r.key.setTooltip(txt("Clique e aperte a nova combinação"));
        r.key.setTitle(Hotkeys::actionName(a));
        addAndMakeVisible(r.key);
        addAndMakeVisible(r.reset);
        r.reset.setTooltip(txt("Volta para o atalho original"));
        r.key.onClick = [this, i] { capture(i); };
        r.reset.onClick = [this, i] {
            juce::String err;
            if (!hk_.setCombo(static_cast<HotAction>(i), Hotkeys::defaultCombo(static_cast<HotAction>(i)), err))
                status_.setText(err, juce::dontSendNotification);
            refreshButtons();
        };
    }

    // aba "Por efeito": um atalho opcional para ligar/desligar cada efeito sem trocar de preset
    setup(fxHint_, txt("Liga ou desliga só esse efeito no preset de agora, sem trocar de preset. Cada atalho começa vazio."),
          13.0f, false, ui::kMuted);
    fxHint_.setJustificationType(juce::Justification::topLeft);
    fxHint_.setMinimumHorizontalScale(1.0f);
    addAndMakeVisible(fxView_);
    fxView_.setViewedComponent(&fxBox_, false);
    fxView_.setScrollBarsShown(true, false);
    for (int i = 0; i < Hotkeys::kEffects; ++i) {
        auto& r = fxRows_[static_cast<std::size_t>(i)];
        const int index = Hotkeys::firstEffectIndex() + i;
        const auto name = Hotkeys::effectName(i);
        r.name.setText(name, juce::dontSendNotification);
        r.name.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        r.name.setColour(juce::Label::textColourId, ui::kText);
        r.name.setBorderSize({});
        fxBox_.addAndMakeVisible(r.name);
        r.state.setFont(juce::FontOptions(13.0f));
        r.state.setBorderSize({});
        fxBox_.addAndMakeVisible(r.state);
        r.key.setTooltip(txt("Clique e aperte a nova combinação"));
        r.key.setTitle(txt("Ligar/desligar: ") + name);
        fxBox_.addAndMakeVisible(r.key);
        fxBox_.addAndMakeVisible(r.clear);
        r.clear.setTooltip(txt("Tira o atalho deste efeito"));
        r.key.onClick = [this, index] { capture(index); };
        r.clear.onClick = [this, index] {
            juce::String err;
            hk_.setCombo(index, {}, err);
            status_.setText(txt("Atalho removido."), juce::dontSendNotification);
            status_.setColour(juce::Label::textColourId, ui::kGood);
            refreshButtons();
        };
    }
    for (auto* b : {&tabMain_, &tabFx_}) {
        b->setClickingTogglesState(true);
        b->setRadioGroupId(4712);
        b->setColour(juce::TextButton::buttonOnColourId, ui::kAccent);
        b->setColour(juce::TextButton::textColourOnId, ui::kOnAccent);
        addAndMakeVisible(b);
    }
    tabMain_.setToggleState(true, juce::dontSendNotification);
    tabMain_.onClick = [this] { showTab(false); };
    tabFx_.onClick = [this] { showTab(true); };
    tabFx_.setTooltip(txt("Atalhos para ligar e desligar um efeito de cada vez"));
    showTab(false);

    const std::array<std::pair<const char*, const char*>, 3> opts{{
        {"Atalhos ligados", "Valem mesmo com outro programa na frente."},
        {"Bipe ao trocar", "Toca só no fone: agudo ao ligar, grave ao desligar."},
        {"Começar com a voz original", "Ao abrir o app, a voz começa sem efeitos."},
    }};
    for (std::size_t i = 0; i < options_.size(); ++i) {
        auto& o = options_[i];
        o.toggle.setButtonText(txt(opts[i].first));
        o.toggle.getProperties().set("vcBold", true);
        addAndMakeVisible(o.toggle);
        setup(o.help, txt(opts[i].second), 12.5f, false, ui::kMuted);
    }
    options_[0].toggle.setToggleState(hk_.enabled(), juce::dontSendNotification);
    options_[1].toggle.setToggleState(hk_.soundOn(), juce::dontSendNotification);
    options_[2].toggle.setToggleState(hk_.startOriginal(), juce::dontSendNotification);
    options_[0].toggle.onClick = [this] { hk_.setEnabled(options_[0].toggle.getToggleState()); };
    options_[1].toggle.onClick = [this] { hk_.setSoundOn(options_[1].toggle.getToggleState()); };
    options_[2].toggle.onClick = [this] { hk_.setStartOriginal(options_[2].toggle.getToggleState()); };
    refreshButtons();
    refreshVoices();
    startTimerHz(5);
}

HotkeysPage::~HotkeysPage() { stopTimer(); }

void HotkeysPage::refreshButtons() {
    for (int i = 0; i < Hotkeys::kCount; ++i) {
        auto& key = rows_[static_cast<std::size_t>(i)].key;
        key.setWaiting(false);
        key.setButtonText(Hotkeys::describe(hk_.combo(static_cast<HotAction>(i))));
    }
    for (int i = 0; i < Hotkeys::kEffects; ++i) {
        auto& key = fxRows_[static_cast<std::size_t>(i)].key;
        const auto c = hk_.combo(Hotkeys::firstEffectIndex() + i);
        key.setWaiting(false);
        key.setButtonText(c.valid() ? Hotkeys::describe(c) : txt("Sem atalho"));
        fxRows_[static_cast<std::size_t>(i)].clear.setEnabled(c.valid());
    }
}

// Mostra se cada efeito está ligado agora, para o dono saber o que a tecla vai fazer.
void HotkeysPage::refreshEffectStates() {
    for (int i = 0; i < Hotkeys::kEffects; ++i) {
        auto& st = fxRows_[static_cast<std::size_t>(i)].state;
        const bool on = s_.engine().chain().isEnabled(i);
        const auto text = on ? txt("Ligado agora") : txt("Desligado agora");
        if (st.getText() != text) {
            st.setText(text, juce::dontSendNotification);
            st.setColour(juce::Label::textColourId, on ? ui::kGood : ui::kMuted);
        }
    }
}

void HotkeysPage::showTab(bool effects) {
    showEffects_ = effects;
    for (auto& r : rows_) {
        r.name.setVisible(!effects);
        r.help.setVisible(!effects);
        r.key.setVisible(!effects);
        r.reset.setVisible(!effects);
    }
    fxHint_.setVisible(effects);
    fxView_.setVisible(effects);
    if (effects)
        refreshEffectStates();
    resized();
    repaint();
}

// Quais vozes cada Ctrl+Shift+número chama agora (os favoritos, na ordem da Biblioteca).
void HotkeysPage::refreshVoices() {
    std::size_t n = 0;
    juce::String sig;
    for (const auto& e : s_.lib().presets()) {
        if (!e.preset.favorite || n >= voiceNames_.size())
            continue;
        const auto combo = Hotkeys::describe(hk_.combo(Hotkeys::kCount + Hotkeys::kPads + static_cast<int>(n)));
        const auto name = AppState::fromUtf8(e.preset.name);
        voiceCombos_[n] = combo;
        voiceNames_[n].setText(name, juce::dontSendNotification);
        voiceNames_[n].setTitle(combo + ": " + name);
        sig << combo << name << ';';
        ++n;
    }
    for (std::size_t i = 0; i < voiceNames_.size(); ++i)
        voiceNames_[i].setVisible(i < n);
    favEmpty_.setVisible(n == 0);
    if (sig != voicesSig_) {
        voicesSig_ = sig;
        resized();
        repaint();
    }
}

void HotkeysPage::capture(int index) {
    if (hk_.capturing())
        return;
    auto& btn = index >= Hotkeys::firstEffectIndex() ? fxRows_[static_cast<std::size_t>(index - Hotkeys::firstEffectIndex())].key
                                                     : rows_[static_cast<std::size_t>(index)].key;
    btn.setButtonText(txt("Aperte a combinação..."));
    btn.setWaiting(true);
    status_.setText(txt("Aguardando você apertar as teclas (Esc cancela)..."), juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, ui::kWarn);
    juce::Component::SafePointer<HotkeysPage> self(this);
    hk_.beginCapture(index, [self](const juce::String& error) {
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
    auto& engine = s_.engine();
    juce::String t;
    juce::Colour c = ui::kGood;
    if (engine.muted()) {
        t = txt("Microfone mudo");
        c = ui::kDanger;
    } else if (engine.effectsEnabled()) {
        const auto* p = s_.current();
        t = txt("Voz alterada") + (p ? txt(" · ") + AppState::fromUtf8(p->preset.name) : juce::String());
        c = ui::kAccent;
    } else {
        t = txt("Voz original, sem efeitos");
    }
    if (t != state_.getText() || c != stateColour_) {
        state_.setText(t, juce::dontSendNotification);
        state_.setColour(juce::Label::textColourId, c);
        stateColour_ = c;
        repaint(nowCard_);
    }
    refreshVoices();
    if (showEffects_)
        refreshEffectStates();
    if (options_[0].toggle.getToggleState() != hk_.enabled())
        options_[0].toggle.setToggleState(hk_.enabled(), juce::dontSendNotification);
}

void HotkeysPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (const auto& c : {nowCard_, listCard_, favCard_, optCard_})
        ui::drawCard(g, c.toFloat());
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold).withKerningFactor(0.08f));
    g.setColour(ui::kMuted);
    const auto caption = [&g](const juce::Rectangle<int>& card, const juce::String& text) {
        g.drawText(text, card.getX() + 18, card.getY() + 14, card.getWidth() - 36, 16, juce::Justification::centredLeft, false);
    };
    caption(nowCard_, txt("AGORA"));
    caption(listCard_, txt("ATALHOS"));

    caption(favCard_, txt("VOZES FAVORITAS POR TECLA"));
    caption(optCard_, txt("OPÇÕES"));

    // ponto de estado ao lado do texto
    const auto sb = state_.getBounds().toFloat();
    g.setColour(stateColour_);
    g.fillEllipse(sb.getX() - 18.0f, sb.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour(stateColour_.withAlpha(0.25f));
    g.drawEllipse(sb.getX() - 21.0f, sb.getCentreY() - 8.0f, 16.0f, 16.0f, 1.5f);

    // divisórias entre os atalhos
    g.setColour(ui::kLine.withAlpha(0.7f));
    for (std::size_t i = 1; i < rows_.size() && !showEffects_; ++i) {
        const int y = rows_[i].name.getY() - 9;
        g.fillRect(listCard_.getX() + 18, y, listCard_.getWidth() - 36, 1);
    }
    // teclas das vozes favoritas
    for (std::size_t i = 0; i < voiceNames_.size(); ++i)
        if (voiceNames_[i].isVisible()) {
            const auto b = voiceNames_[i].getBounds();
            ui::drawKeycaps(g, static_cast<float>(favCard_.getX() + 18), static_cast<float>(b.getCentreY()), voiceCombos_[i], 20.0f);
        }
}

void HotkeysPage::resized() {
    auto r = getLocalBounds().reduced(16);
    nowCard_ = r.removeFromTop(112);
    r.removeFromTop(12);
    {
        auto in = nowCard_.reduced(18, 14);
        in.removeFromTop(22);
        state_.setBounds(in.removeFromTop(30).withTrimmedLeft(26));
        in.removeFromTop(6);
        intro_.setBounds(in);
    }

    const int sideW = r.getWidth() >= 1040 ? 360 : 320;
    auto side = r.removeFromRight(sideW);
    r.removeFromRight(12);
    listCard_ = r;
    optCard_ = side.removeFromBottom(3 * 54 + 44);
    side.removeFromBottom(12);
    favCard_ = side;

    {
        auto in = listCard_.reduced(18, 14);
        {
            auto head = in.removeFromTop(26); // abas à direita da legenda
            tabFx_.setBounds(head.removeFromRight(104).withSizeKeepingCentre(104, 26));
            head.removeFromRight(6);
            tabMain_.setBounds(head.removeFromRight(104).withSizeKeepingCentre(104, 26));
        }
        markersHint_.setBounds(in.removeFromBottom(20));
        status_.setBounds(in.removeFromBottom(22));
        in.removeFromBottom(6);
        if (showEffects_) {
            fxHint_.setBounds(in.removeFromTop(38));
            fxView_.setBounds(in);
            const int w = fxView_.getMaximumVisibleWidth();
            fxBox_.setSize(w, FxBox::kRowH * Hotkeys::kEffects);
            const int keyW = w >= 520 ? 230 : 190;
            for (int i = 0; i < Hotkeys::kEffects; ++i) {
                auto line = juce::Rectangle<int>(0, i * FxBox::kRowH, w, FxBox::kRowH).reduced(0, 3);
                auto& fr = fxRows_[static_cast<std::size_t>(i)];
                fr.clear.setBounds(line.removeFromRight(80).withSizeKeepingCentre(80, 30));
                line.removeFromRight(8);
                fr.key.setBounds(line.removeFromRight(keyW).withSizeKeepingCentre(keyW, 32));
                line.removeFromRight(12);
                const int nameW = std::min(150, line.getWidth() / 2);
                fr.name.setBounds(line.removeFromLeft(nameW));
                fr.state.setBounds(line);
            }
            in = {};
        }
        const int rowH = std::min(66, in.getHeight() / Hotkeys::kCount);
        const int keyW = in.getWidth() >= 560 ? 230 : 190;
        for (auto& row : rows_) {
            auto line = in.removeFromTop(rowH).withSizeKeepingCentre(in.getWidth(), 44);
            row.reset.setBounds(line.removeFromRight(80).withSizeKeepingCentre(80, 32));
            line.removeFromRight(8);
            row.key.setBounds(line.removeFromRight(keyW).withSizeKeepingCentre(keyW, 34));
            line.removeFromRight(16);
            row.name.setBounds(line.removeFromTop(22));
            row.help.setBounds(line);
        }
    }
    {
        auto in = favCard_.reduced(18, 14);
        in.removeFromTop(28);
        if (favEmpty_.isVisible())
            favEmpty_.setBounds(in.removeFromTop(60));
        const float capsW = ui::keycapsWidth("Ctrl + Shift + 9", 20.0f) + 12.0f;
        for (auto& l : voiceNames_)
            l.setBounds(in.removeFromTop(28).withTrimmedLeft(static_cast<int>(capsW)));
    }
    {
        auto in = optCard_.reduced(18, 14);
        in.removeFromTop(28);
        for (auto& o : options_) {
            o.toggle.setBounds(in.removeFromTop(26));
            o.help.setBounds(in.removeFromTop(20).withTrimmedLeft(46));
            in.removeFromTop(8);
        }
    }
}
