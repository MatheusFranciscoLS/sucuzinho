#include "DashboardPage.h"

namespace {
juce::String ms(int samples, double sr) { return sr > 0 ? juce::String(samples * 1000.0 / sr, 1) + " ms" : "-"; }
constexpr int kTileW = 150, kTileH = 56, kGap = 8;
} // namespace

DashboardPage::DashboardPage(AppState& state) : s_(state) {
    presetName_.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    presetDesc_.setFont(juce::FontOptions(14.0f));
    presetDesc_.setColour(juce::Label::textColourId, ui::kMuted);
    presetDesc_.setJustificationType(juce::Justification::topLeft);
    for (auto* l : {&status_, &latency_, &load_, &channels_})
        l->setFont(juce::FontOptions(14.0f));
    status_.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    favTitle_.setText("Favoritos", juce::dontSendNotification);
    favTitle_.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    recentTitle_.setText(txt("Usados recentemente"), juce::dontSendNotification);
    recentTitle_.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    recentEmpty_.setText(txt("Os presets que você usar aparecem aqui, o último primeiro."), juce::dontSendNotification);
    recentEmpty_.setFont(juce::FontOptions(14.0f));
    recentEmpty_.setColour(juce::Label::textColourId, ui::kMuted);
    outPitchTitle_.setText(txt("Pitch da saída (semitons, depois do preset)"), juce::dontSendNotification);
    outPitchTitle_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    monitorVolLabel_.setText(txt("Volume do retorno"), juce::dontSendNotification);
    monitorVolLabel_.setFont(juce::FontOptions(13.0f));
    monitorVolLabel_.setColour(juce::Label::textColourId, ui::kMuted);
    favEmpty_.setFont(juce::FontOptions(14.0f));
    favEmpty_.setColour(juce::Label::textColourId, ui::kMuted);

    for (auto* c : std::initializer_list<juce::Component*>{&presetName_, &presetDesc_, &status_, &latency_, &load_,
                                                           &channels_, &favTitle_, &favEmpty_, &prev_, &next_,
                                                           &favorite_, &stateModified_, &stateOriginal_, &stateMute_, &details_, &limiter_, &noise_, &noiseAmount_, &inMeter_, &outMeter_, &recentTitle_,
                                                           &recentEmpty_, &outPitchTitle_, &outPitch_, &outPitchZero_, &outPitchWoman_, &outPitchThick_, &monitor_, &monitorVol_, &monitorVolLabel_})
        addAndMakeVisible(*c);
    limiter_.setToggleState(s_.engine().limiterEnabled(), juce::dontSendNotification);
    limiter_.onClick = [this] {
        s_.engine().setLimiterEnabled(limiter_.getToggleState());
        s_.engine().settings().setValue("limiter", limiter_.getToggleState());
        s_.engine().settings().saveIfNeeded();
    };
    noise_.setToggleState(s_.engine().noiseReduction(), juce::dontSendNotification);
    noise_.onClick = [this] {
        s_.engine().setNoiseReduction(noise_.getToggleState());
        s_.engine().settings().setValue("noise", noise_.getToggleState());
        s_.engine().settings().saveIfNeeded();
    };
    noiseAmount_.setRange(0.0, 100.0, 1.0);
    noiseAmount_.setTextValueSuffix(" %");
    noiseAmount_.setValue(s_.engine().noiseAmount() * 100.0, juce::dontSendNotification);
    noiseAmount_.setTooltip(txt("Intensidade da redução de ruído: 100 % tira o máximo; menos mistura um pouco do som original."));
    noiseAmount_.onValueChange = [this] {
        s_.engine().setNoiseAmount(static_cast<float>(noiseAmount_.getValue() / 100.0));
        s_.engine().settings().setValue("noiseAmount", noiseAmount_.getValue() / 100.0);
        s_.engine().settings().saveIfNeeded();
    };
    outPitch_.setRange(AudioEngine::kOutPitchMin, AudioEngine::kOutPitchMax, 0.05);
    outPitch_.setNumDecimalPlacesToDisplay(2);
    outPitch_.setValue(s_.engine().outputPitch(), juce::dontSendNotification);
    outPitch_.setDoubleClickReturnValue(true, 0.0);
    outPitch_.setTooltip(txt("Muda o tom e o timbre da saída, como o \"Custom pitch\" do Clownfish. Ex.: voz de mulher 1,85; voz grossa -4,5. "
                             "0 = desligado. Duplo clique volta a 0."));
    outPitch_.onValueChange = [this] {
        s_.engine().setOutputPitch(static_cast<float>(outPitch_.getValue()));
        s_.engine().settings().setValue("outputPitch", static_cast<double>(s_.engine().outputPitch()));
        s_.engine().settings().saveIfNeeded();
    };
    outPitchZero_.onClick = [this] { outPitch_.setValue(0.0); };
    outPitchWoman_.onClick = [this] { outPitch_.setValue(1.85); };
    outPitchThick_.onClick = [this] { outPitch_.setValue(-4.5); };
    outPitchWoman_.setTooltip(txt("Voz de mulher: pitch +1,85 (o mesmo valor do Custom pitch do Clownfish)."));
    outPitchThick_.setTooltip(txt("Voz grossa: pitch −4,5 (o mesmo valor do Custom pitch do Clownfish)."));
    monitorVol_.setRange(0.0, 100.0, 1.0);
    monitorVol_.setTextValueSuffix(" %");
    monitorVol_.setValue(s_.live().volume() * 100.0, juce::dontSendNotification);
    monitorVol_.onValueChange = [this] {
        s_.live().setVolume(static_cast<float>(monitorVol_.getValue() / 100.0));
        s_.engine().settings().setValue("monitorVolume", monitorVol_.getValue() / 100.0);
        s_.engine().settings().saveIfNeeded();
    };
    monitor_.setTooltip(txt("Toca a sua voz (já com os efeitos) no fone escolhido em Configurações > \"Fone do teste\". Use FONE: "
                            "com caixas de som o microfone capta o retorno e dá microfonia."));
    monitor_.onClick = [this] {
        if (monitor_.getToggleState()) {
            const auto err = s_.live().start();
            if (err.isNotEmpty()) {
                monitor_.setToggleState(false, juce::dontSendNotification);
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, txt("Retorno da voz"), err);
            }
        } else {
            s_.live().stop();
        }
    };
    const juce::String stateTip = txt("O que sai para o Discord/OBS: sua voz com os efeitos, sua voz sem efeitos, ou silêncio.");
    int group = 4711;
    for (auto* b : {&stateModified_, &stateOriginal_, &stateMute_}) {
        b->setClickingTogglesState(true);
        b->setRadioGroupId(group);
        b->setColour(juce::TextButton::buttonOnColourId, ui::kAccent);
        b->setTooltip(stateTip);
    }
    stateMute_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffd9534f));
    stateModified_.onClick = [this] { setVoiceState(0); };
    stateOriginal_.onClick = [this] { setVoiceState(1); };
    stateMute_.onClick = [this] { setVoiceState(2); };
    details_.onClick = [this] {
        showDetails_ = !showDetails_;
        details_.setButtonText(showDetails_ ? txt("Detalhes técnicos ▴") : txt("Detalhes técnicos ▾"));
        resized();
        repaint();
    };
    syncState();
    prev_.onClick = [this] { step(-1); };
    next_.onClick = [this] { step(+1); };
    favorite_.onClick = [this] {
        if (const auto* e = s_.current()) {
            s_.lib().setFavorite(e->preset.id, !e->preset.favorite);
            s_.changed();
        }
    };

    s_.addChangeListener(this);
    refresh();
    startTimerHz(30);
}

DashboardPage::~DashboardPage() {
    stopTimer();
    s_.removeChangeListener(this);
}

void DashboardPage::step(int direction) { s_.stepPreset(direction); }

void DashboardPage::setVoiceState(int state) {
    auto& e = s_.engine();
    e.setMuted(state == 2);
    if (state != 2)
        e.setEffectsEnabled(state == 0);
}

void DashboardPage::syncState() {
    const int state = s_.engine().muted() ? 2 : (s_.engine().effectsEnabled() ? 0 : 1);
    stateModified_.setToggleState(state == 0, juce::dontSendNotification);
    stateOriginal_.setToggleState(state == 1, juce::dontSendNotification);
    stateMute_.setToggleState(state == 2, juce::dontSendNotification);
}

void DashboardPage::refresh() {
    const auto* e = s_.current();
    presetName_.setText(e ? AppState::fromUtf8(e->preset.name) : txt("Nenhum preset escolhido"),
                        juce::dontSendNotification);
    juce::String desc = e ? AppState::fromUtf8(e->preset.description) : txt("Escolha um preset abaixo ou na Biblioteca.");
    if (e && s_.isModified())
        desc = txt("(modificado no Editor, ainda não salvo)  ") + desc;
    presetDesc_.setText(desc, juce::dontSendNotification);
    favorite_.setButtonText(e && e->preset.favorite ? txt("★ Favorito") : txt("☆ Favorito"));
    favorite_.setEnabled(e != nullptr);

    tiles_.clear();
    recentTiles_.clear();
    for (const auto& id : s_.recent())
        if (s_.lib().find(id))
            recentTiles_.push_back({id, {}});
    recentEmpty_.setVisible(recentTiles_.empty());
    for (const auto& p : s_.lib().presets())
        if (p.preset.favorite)
            tiles_.push_back({p.preset.id, {}});
    const bool hasFavorites = !tiles_.empty();
    if (!hasFavorites) {
        // Sem favoritos: mostra uma seleção variada para começar (um clique aplica).
        for (const char* id : {"factory.stream.podcast-claro", "factory.voz.masculina-grave", "factory.voz.feminina",
                               "factory.cinema.trailer-epico", "factory.efeito.radio-comunicador", "factory.voz.robotica",
                               "factory.jogo.orc", "factory.diversao.helio", "factory.ambiente.catedral",
                               "factory.retro.walkie-talkie", "factory.voz.narrador", "factory.efeito.telefone"})
            if (s_.lib().find(id))
                tiles_.push_back({id, {}});
    }
    favTitle_.setText(hasFavorites ? txt("Favoritos") : txt("Sugestões para começar"), juce::dontSendNotification);
    favEmpty_.setText(hasFavorites ? juce::String() : txt("Na Biblioteca, marque a estrela ★ dos presets que você mais usa: eles aparecem aqui."),
                      juce::dontSendNotification);
    favEmpty_.setVisible(!hasFavorites);
    resized();
    repaint();
}

void DashboardPage::timerCallback() {
    if (!isShowing())
        return;
    // Atalhos de teclado podem ter mudado a chave geral.
    syncState();
    if (noise_.getToggleState() != s_.engine().noiseReduction())
        noise_.setToggleState(s_.engine().noiseReduction(), juce::dontSendNotification);
    inMeter_.update(s_.engine().inputMeter().read());
    outMeter_.update(s_.engine().outputMeter().read());
    if (++ticks_ % 8 != 0)
        return;

    const auto st = s_.engine().status();
    if (st.running) {
        status_.setText("Ligado: " + s_.engine().choice().input + "  ->  " + s_.engine().choice().output,
                        juce::dontSendNotification);
        status_.setColour(juce::Label::textColourId, ui::kGood);
    } else {
        status_.setText(st.message.isNotEmpty() ? st.message : "Parado", juce::dontSendNotification);
        status_.setColour(juce::Label::textColourId, ui::kWarn);
    }
    const auto lm = s_.engine().loadMeter().read();
    const float red = s_.engine().limiterReductionDb();
    load_.setText("Processamento: pior bloco " + juce::String(lm.maxProcessMs, 3) + txt(" ms, carga média ") +
                      juce::String(lm.avgLoad * 100.0, 1) + "% (pior " + juce::String(lm.maxLoad * 100.0, 1) + "%)" +
                      (red > 0.1f ? txt("   |   limitador atuando: -") + juce::String(red, 1) + " dB" : juce::String()),
                  juce::dontSendNotification);
    if (st.sampleRate > 0) {
        latency_.setText(txt("Latência: entrada ") + ms(st.inputLatency, st.sampleRate) + txt(" + saída ") +
                             ms(st.outputLatency, st.sampleRate) + " + efeitos " + ms(st.effectsLatency, st.sampleRate) +
                             " = " + ms(st.inputLatency + st.outputLatency + st.effectsLatency, st.sampleRate) +
                             txt(" (o VB-Cable soma mais)"),
                         juce::dontSendNotification);
        channels_.setText(txt("Canais ") + juce::String(st.numInputChannels) + " -> " +
                              juce::String(st.numOutputChannels) + "   |   falhas de buffer: " +
                              (st.xruns >= 0 ? juce::String(st.xruns) : "-"),
                          juce::dontSendNotification);
    } else {
        latency_.setText({}, juce::dontSendNotification);
        channels_.setText({}, juce::dontSendNotification);
    }
    if (ticks_ % 16 == 0 && s_.current()) { // "modificado" pode mudar com os sliders do Editor
        const auto* e = s_.current();
        juce::String desc = AppState::fromUtf8(e->preset.description);
        if (s_.isModified())
            desc = txt("(modificado no Editor, ainda não salvo)  ") + desc;
        presetDesc_.setText(desc, juce::dontSendNotification);
    }
}

void DashboardPage::mouseUp(const juce::MouseEvent& ev) {
    for (const auto* list : {&recentTiles_, &tiles_})
        for (const auto& t : *list)
            if (t.bounds.contains(ev.getPosition())) {
                s_.apply(t.id);
                return;
            }
}

void DashboardPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (const auto& c : {presetCard_, switchCard_, recentCard_, favCard_, signalCard_})
        ui::drawCard(g, c.toFloat());
    if (const auto* e = s_.current())
        ui::drawIcon(g, juce::Rectangle<float>(static_cast<float>(presetCard_.getX() + 14),
                                               static_cast<float>(presetCard_.getY() + 14), 64.0f, 64.0f),
                     e->preset.icon, s_.lib());
    for (const auto* list : {&recentTiles_, &tiles_})
        for (const auto& t : *list)
            drawTile(g, t);
}

void DashboardPage::drawTile(juce::Graphics& g, const Tile& t) {
    const auto* e = s_.lib().find(t.id);
    if (!e || t.bounds.isEmpty())
        return;
    const bool active = t.id == s_.currentId();
    g.setColour(active ? ui::kAccent.withAlpha(0.35f) : juce::Colour(0xff262c32));
    g.fillRoundedRectangle(t.bounds.toFloat(), 8.0f);
    if (active) {
        g.setColour(ui::kAccent);
        g.drawRoundedRectangle(t.bounds.toFloat().reduced(0.5f), 8.0f, 1.5f);
    }
    auto b = t.bounds.reduced(8);
    ui::drawIcon(g, b.removeFromLeft(40).toFloat(), e->preset.icon, s_.lib());
    b.removeFromLeft(8);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(14.0f));
    g.drawFittedText(AppState::fromUtf8(e->preset.name), b, juce::Justification::centredLeft, 2);
}

void DashboardPage::resized() {
    auto r = getLocalBounds().reduced(14);
    presetCard_ = r.removeFromTop(96);
    auto p = presetCard_.reduced(14);
    p.removeFromLeft(78);
    auto btns = p.removeFromRight(150);
    favorite_.setBounds(btns.removeFromTop(30));
    btns.removeFromTop(6);
    auto nav = btns.removeFromTop(30);
    prev_.setBounds(nav.removeFromLeft(72));
    next_.setBounds(nav.removeFromRight(72));
    presetName_.setBounds(p.removeFromTop(32));
    presetDesc_.setBounds(p);
    r.removeFromTop(12);

    switchCard_ = r.removeFromTop(160);
    auto s = switchCard_.reduced(14, 10);
    auto right = s.removeFromRight(std::max(300, s.getWidth() * 42 / 100));
    s.removeFromRight(14);
    {
        auto row = s.removeFromTop(34);
        const int w = (row.getWidth() - 12) / 3;
        stateModified_.setBounds(row.removeFromLeft(w));
        row.removeFromLeft(6);
        stateOriginal_.setBounds(row.removeFromLeft(w));
        row.removeFromLeft(6);
        stateMute_.setBounds(row);
        s.removeFromTop(6);
    }
    limiter_.setBounds(s.removeFromTop(28));
    {
        auto row = s.removeFromTop(28);
        noiseAmount_.setBounds(row.removeFromRight(150));
        noise_.setBounds(row);
    }
    outPitchTitle_.setBounds(right.removeFromTop(24));
    outPitch_.setBounds(right.removeFromTop(28));
    {
        auto row = right.removeFromTop(28);
        const int w = (row.getWidth() - 12) / 3;
        outPitchWoman_.setBounds(row.removeFromLeft(w));
        row.removeFromLeft(6);
        outPitchThick_.setBounds(row.removeFromLeft(w));
        row.removeFromLeft(6);
        outPitchZero_.setBounds(row);
    }
    right.removeFromTop(6);
    monitor_.setBounds(right.removeFromTop(28));
    {
        auto row = right.removeFromTop(26);
        monitorVolLabel_.setBounds(row.removeFromLeft(110));
        monitorVol_.setBounds(row);
    }
    r.removeFromTop(12);
    // Sem recentes: uma linha só (título + frase); com recentes: título e uma fileira de cartões.
    recentCard_ = r.removeFromTop(recentTiles_.empty() ? 40 : 100);
    {
        auto rc = recentCard_.reduced(14, 8);
        if (recentTiles_.empty()) {
            recentTitle_.setBounds(rc.removeFromLeft(180));
            recentEmpty_.setBounds(rc);
        } else {
            recentTitle_.setBounds(rc.removeFromTop(22));
            rc.removeFromTop(4);
            recentEmpty_.setBounds({});
        }
        const int perRow = std::max(1, (rc.getWidth() + kGap) / (kTileW + kGap));
        for (std::size_t i = 0; i < recentTiles_.size(); ++i) {
            const int col = static_cast<int>(i);
            recentTiles_[i].bounds = col < perRow ? juce::Rectangle<int>{rc.getX() + col * (kTileW + kGap), rc.getY(), kTileW, kTileH}
                                                  : juce::Rectangle<int>{};
        }
    }
    r.removeFromTop(12);

    signalCard_ = r.removeFromBottom(showDetails_ ? 176 : 112);
    r.removeFromBottom(12);
    auto sg = signalCard_.reduced(14, 10);
    {
        auto head = sg.removeFromTop(30);
        details_.setBounds(head.removeFromRight(170));
        status_.setBounds(head);
    }
    inMeter_.setBounds(sg.removeFromTop(22));
    sg.removeFromTop(4);
    outMeter_.setBounds(sg.removeFromTop(22));
    sg.removeFromTop(6);
    for (auto* l : {&load_, &latency_, &channels_}) {
        l->setVisible(showDetails_);
        l->setBounds(showDetails_ ? sg.removeFromTop(20) : juce::Rectangle<int>());
    }

    favCard_ = r;
    auto f = favCard_.reduced(14, 10);
    favTitle_.setBounds(f.removeFromTop(26));
    favEmpty_.setBounds(f.removeFromTop(favEmpty_.isVisible() ? 24 : 0));
    f.removeFromTop(6);
    const int perRow = std::max(1, (f.getWidth() + kGap) / (kTileW + kGap));
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        const int col = static_cast<int>(i) % perRow, row = static_cast<int>(i) / perRow;
        tiles_[i].bounds = {f.getX() + col * (kTileW + kGap), f.getY() + row * (kTileH + kGap), kTileW, kTileH};
        if (tiles_[i].bounds.getBottom() > favCard_.getBottom() - 6)
            tiles_[i].bounds = {};
    }
}
