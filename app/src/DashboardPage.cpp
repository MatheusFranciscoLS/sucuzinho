#include "DashboardPage.h"

namespace {
juce::String ms(int samples, double sr) { return sr > 0 ? juce::String(samples * 1000.0 / sr, 1) + " ms" : "-"; }
constexpr int kTileW = 150, kTileH = 56, kGap = 8;
} // namespace

DashboardPage::DashboardPage(AppState& state) : s_(state) {
    presetName_.setFont(juce::FontOptions(28.0f, juce::Font::bold));
    presetName_.setMinimumHorizontalScale(0.8f);
    presetDesc_.setFont(juce::FontOptions(14.0f));
    presetDesc_.setColour(juce::Label::textColourId, ui::kMuted);
    presetDesc_.setJustificationType(juce::Justification::topLeft);
    for (auto* l : {&status_, &latency_, &load_, &channels_})
        l->setFont(juce::FontOptions(14.0f));
    for (auto* l : {&latency_, &load_, &channels_, &peaks_, &clipInfo_}) {
        l->setFont(juce::FontOptions(13.0f));
        l->setColour(juce::Label::textColourId, ui::kMuted);
    }
    clipInfo_.setBorderSize({});
    clipInfo_.setTooltip(txt("Estouro é uma sequência de amostras no teto (acima de -0,1 dB). Um pico alto isolado não conta."));
    clipClear_.setTooltip(txt("Zera a contagem de estouros e o pico da sessão."));
    clipClear_.onClick = [this] {
        s_.engine().inputClips().reset();
        s_.engine().outputClips().reset();
        updateClipInfo();
    };
    status_.setFont(juce::FontOptions(13.5f, juce::Font::bold));
    status_.setJustificationType(juce::Justification::topLeft);
    status_.setMinimumHorizontalScale(1.0f);
    favTitle_.setText("Favoritos", juce::dontSendNotification);
    favTitle_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    favTitle_.setColour(juce::Label::textColourId, ui::kMuted);
    favTitle_.setBorderSize({});
    recentTitle_.setText(txt("Usados recentemente"), juce::dontSendNotification);
    recentTitle_.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    recentEmpty_.setText(txt("Os presets que você usar aparecem aqui, o último primeiro."), juce::dontSendNotification);
    recentEmpty_.setFont(juce::FontOptions(14.0f));
    recentEmpty_.setColour(juce::Label::textColourId, ui::kMuted);
    outPitchTitle_.setText(txt("Tom da saída em semitons"), juce::dontSendNotification);
    outPitchTitle_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    monitorVolLabel_.setText(txt("Volume do retorno"), juce::dontSendNotification);
    monitorVolLabel_.setFont(juce::FontOptions(13.0f));
    monitorVolLabel_.setColour(juce::Label::textColourId, ui::kMuted);
    favEmpty_.setFont(juce::FontOptions(14.0f));
    favEmpty_.setColour(juce::Label::textColourId, ui::kMuted);

    for (auto* c : std::initializer_list<juce::Component*>{&presetName_, &presetDesc_, &status_, &latency_, &load_,
                                                           &channels_, &favTitle_, &favEmpty_, &prev_, &next_,
                                                           &favorite_, &stateModified_, &stateOriginal_, &stateMute_, &details_, &limiter_, &noise_, &noiseAmount_, &inMeter_, &outMeter_, &clipInfo_, &clipClear_, &peaks_, &recentTitle_,
                                                           &recentEmpty_, &outPitchTitle_, &outPitch_, &outPitchZero_, &outPitchWoman_, &outPitchThick_, &monitor_, &monitorVol_, &monitorVolLabel_})
        addAndMakeVisible(*c);
    limiter_.setTooltip(txt("Limitador de pico em -1 dBFS: segura gritos e batidas antes de distorcer."));
    noise_.setTooltip(txt("Tira chiado e ruído de fundo do microfone. Soma cerca de 30 ms de atraso."));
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
    outPitch_.setTooltip(txt("Muda o tom e o timbre da saída, somado ao preset. Ex.: voz de mulher 1,85; voz grossa -4,5. "
                             "0 = desligado. Duplo clique volta a 0."));
    outPitch_.onValueChange = [this] {
        s_.engine().setOutputPitch(static_cast<float>(outPitch_.getValue()));
        s_.engine().settings().setValue("outputPitch", static_cast<double>(s_.engine().outputPitch()));
        s_.engine().settings().saveIfNeeded();
    };
    outPitchZero_.onClick = [this] { outPitch_.setValue(0.0); };
    outPitchWoman_.onClick = [this] { outPitch_.setValue(1.85); };
    outPitchThick_.onClick = [this] { outPitch_.setValue(-4.5); };
    outPitchWoman_.setTooltip(txt("Voz de mulher: tom +1,85 semitons."));
    outPitchThick_.setTooltip(txt("Voz grossa: tom −4,5 semitons."));
    monitorVol_.setRange(0.0, 100.0, 1.0);
    monitorVol_.setTextValueSuffix(" %");
    monitorVol_.setValue(s_.live().volume() * 100.0, juce::dontSendNotification);
    monitorVol_.onValueChange = [this] {
        s_.live().setVolume(static_cast<float>(monitorVol_.getValue() / 100.0));
        s_.engine().settings().setValue("monitorVolume", monitorVol_.getValue() / 100.0);
        s_.engine().settings().saveIfNeeded();
    };
    monitor_.setTooltip(txt("Toca a sua voz (já com os efeitos) no fone escolhido em Configurações > Teste de voz. Use FONE: "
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
    stateMute_.setColour(juce::TextButton::buttonOnColourId, ui::kDanger);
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
    favTitle_.setText(hasFavorites ? txt("FAVORITOS") : txt("SUGESTÕES PARA COMEÇAR"), juce::dontSendNotification);
    favEmpty_.setText(hasFavorites ? juce::String() : txt("Na Biblioteca, marque a estrela ★ dos presets que você mais usa: eles aparecem aqui."),
                      juce::dontSendNotification);
    favEmpty_.setVisible(!hasFavorites);
    resized();
    repaint();
}

// Estouros reais (sequência no teto) desde a última limpeza, contados no motor mesmo com outra tela aberta.
void DashboardPage::updateClipInfo() {
    auto& eng = s_.engine();
    const auto in = eng.inputClips().events(), out = eng.outputClips().events();
    const auto db = [](float g) { return g <= 0.0f ? juce::String("-inf") : juce::String(vc::gainToDecibels(g), 1); };
    juce::String t = txt("Estouros: entrada ") + juce::String(in) + txt(", saída ") + juce::String(out);
    clipInfo_.setText(t, juce::dontSendNotification);
    clipInfo_.setColour(juce::Label::textColourId, (in || out) ? ui::kDanger : ui::kGood);
    peaks_.setText(txt("Pico da sessão: entrada ") + db(eng.inputClips().sessionPeak()) + txt(" dB, saída ") +
                       db(eng.outputClips().sessionPeak()) + " dB",
                   juce::dontSendNotification);
    clipClear_.setEnabled(in || out || eng.inputClips().sessionPeak() > 0.0f);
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
    updateClipInfo();

    const auto st = s_.engine().status();
    if (st.running && st.warning.isNotEmpty()) {
        status_.setText(txt("Microfone sem sinal há ") + juce::String(st.silentSeconds) + txt(" s. Veja o mudo do headset e a permissão do Windows."),
                        juce::dontSendNotification);
        status_.setTooltip(st.warning);
        status_.setColour(juce::Label::textColourId, ui::kWarn);
    } else if (st.running) {
        status_.setTooltip({});
        status_.setText(txt("Ligado  ·  ") + s_.engine().choice().input + txt("  →  ") + s_.engine().choice().output,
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

void DashboardPage::mouseMove(const juce::MouseEvent& ev) {
    std::string over;
    for (const auto* list : {&recentTiles_, &tiles_})
        for (const auto& t : *list)
            if (t.bounds.contains(ev.getPosition()))
                over = t.id;
    if (over != hovered_) {
        hovered_ = over;
        setMouseCursor(over.empty() ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
        repaint();
    }
}

void DashboardPage::mouseExit(const juce::MouseEvent&) {
    if (!hovered_.empty()) {
        hovered_.clear();
        repaint();
    }
}

void DashboardPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (const auto& c : {presetCard_, signalCard_, quickCard_, recentCard_, favCard_})
        if (!c.isEmpty())
            ui::drawCard(g, c.toFloat());
    // preset ativo: ícone grande com halo menta
    if (const auto* e = s_.current()) {
        const auto ic = juce::Rectangle<float>(static_cast<float>(presetCard_.getX() + 24), static_cast<float>(presetCard_.getY() + 42), 72.0f, 72.0f);
        g.setColour(ui::kAccent.withAlpha(0.10f));
        g.fillRoundedRectangle(ic.expanded(6.0f), 18.0f);
        ui::drawIcon(g, ic, e->preset.icon, s_.lib());
    }
    // títulos das seções
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold).withKerningFactor(0.08f));
    g.setColour(ui::kMuted);
    const auto caption = [&g](const juce::Rectangle<int>& card, const juce::String& text) {
        if (!card.isEmpty())
            g.drawText(text, card.getX() + 18, card.getY() + 12, card.getWidth() - 36, 16, juce::Justification::centredLeft, false);
    };
    caption(presetCard_, txt("VOZ ATIVA"));
    caption(signalCard_, txt("SINAL"));
    caption(quickCard_, txt("AJUSTES RÁPIDOS"));
    caption(recentCard_, txt("USADOS RECENTEMENTE"));
    if (!quickCard_.isEmpty()) { // divisória entre as duas colunas de ajustes
        g.setColour(ui::kLine);
        g.fillRect(quickSplitX_, quickCard_.getY() + 40, 1, quickCard_.getHeight() - 56);
    }
    for (const auto* list : {&recentTiles_, &tiles_})
        for (const auto& t : *list)
            drawTile(g, t);
}

void DashboardPage::drawTile(juce::Graphics& g, const Tile& t) {
    const auto* e = s_.lib().find(t.id);
    if (!e || t.bounds.isEmpty())
        return;
    const bool active = t.id == s_.currentId();
    const bool over = t.id == hovered_;
    const auto r = t.bounds.toFloat();
    g.setColour(active ? ui::kAccent.withAlpha(0.14f) : (over ? ui::kButton.brighter(0.12f) : ui::kButton));
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(active ? ui::kAccent : (over ? ui::kMuted.withAlpha(0.5f) : ui::kLine));
    g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, active ? 1.5f : 1.0f);
    auto b = t.bounds.reduced(10, 8);
    ui::drawIcon(g, b.removeFromLeft(38).withSizeKeepingCentre(38, 38).toFloat(), e->preset.icon, s_.lib());
    b.removeFromLeft(10);
    const auto folder = AppState::fromUtf8(e->folder);
    const auto cat = folder.containsChar('/') ? folder.fromLastOccurrenceOf("/", false, false) : folder;
    g.setColour(ui::kText);
    g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
    g.drawText(AppState::fromUtf8(e->preset.name), b.removeFromTop(b.getHeight() / 2 + 2), juce::Justification::bottomLeft, true);
    g.setColour(active ? ui::kAccent : ui::kMuted);
    g.setFont(juce::FontOptions(12.5f));
    g.drawText(active ? txt("em uso") : cat, b.withTrimmedTop(1), juce::Justification::topLeft, true);
}

void DashboardPage::resized() {
    auto r = getLocalBounds().reduced(16, 14);
    constexpr int gap = 12;

    // ---- linha 1: voz ativa (com a chave Modificada / Original / Mudo) e sinal
    auto top = r.removeFromTop(showDetails_ ? 277 : 208);
    presetCard_ = top.removeFromLeft(top.getWidth() * 60 / 100);
    top.removeFromLeft(gap);
    signalCard_ = top;
    {
        auto p = presetCard_.reduced(20, 16);
        auto states = p.removeFromBottom(42);
        const int w = (states.getWidth() - 12) / 3;
        stateModified_.setBounds(states.removeFromLeft(w));
        states.removeFromLeft(6);
        stateOriginal_.setBounds(states.removeFromLeft(w));
        states.removeFromLeft(6);
        stateMute_.setBounds(states);
        p.removeFromBottom(12);
        p.removeFromTop(24);  // legenda "VOZ ATIVA"
        p.removeFromLeft(98); // ícone
        auto head = p.removeFromTop(36); // nome à esquerda, favorito e anterior/próximo à direita
        next_.setBounds(head.removeFromRight(36).withSizeKeepingCentre(36, 30));
        head.removeFromRight(6);
        prev_.setBounds(head.removeFromRight(36).withSizeKeepingCentre(36, 30));
        head.removeFromRight(6);
        favorite_.setBounds(head.removeFromRight(118).withSizeKeepingCentre(118, 30));
        head.removeFromRight(10);
        presetName_.setBounds(head);
        p.removeFromTop(2);
        presetDesc_.setBounds(p);
    }
    {
        auto sg = signalCard_.reduced(18, 14);
        sg.removeFromTop(18); // legenda "SINAL"
        status_.setBounds(sg.removeFromTop(36));
        sg.removeFromTop(6);
        inMeter_.setBounds(sg.removeFromTop(22));
        sg.removeFromTop(6);
        outMeter_.setBounds(sg.removeFromTop(22));
        sg.removeFromTop(6);
        {
            auto row = sg.removeFromTop(24);
            clipClear_.setBounds(row.removeFromRight(70).withSizeKeepingCentre(70, 24));
            row.removeFromRight(8);
            clipInfo_.setBounds(row);
        }
        sg.removeFromTop(4);
        for (auto* l : {&load_, &latency_, &channels_, &peaks_}) {
            l->setVisible(showDetails_);
            l->setBounds(showDetails_ ? sg.removeFromTop(17) : juce::Rectangle<int>());
        }
        details_.setBounds(sg.removeFromBottom(26).removeFromRight(160));
    }
    r.removeFromTop(gap);

    // ---- linha 2: ajustes rápidos em duas colunas (tom da saída | proteção, ruído e retorno)
    quickCard_ = r.removeFromTop(150);
    {
        auto q = quickCard_.reduced(18, 14);
        q.removeFromTop(22); // legenda
        auto left = q.removeFromLeft(q.getWidth() / 2 - 14);
        quickSplitX_ = left.getRight() + 14;
        q.removeFromLeft(28);
        outPitchTitle_.setBounds(left.removeFromTop(22));
        left.removeFromTop(4);
        outPitch_.setBounds(left.removeFromTop(28));
        left.removeFromTop(8);
        auto row = left.removeFromTop(30);
        const int w = (row.getWidth() - 12) / 3;
        outPitchWoman_.setBounds(row.removeFromLeft(w));
        row.removeFromLeft(6);
        outPitchThick_.setBounds(row.removeFromLeft(w));
        row.removeFromLeft(6);
        outPitchZero_.setBounds(row);

        limiter_.setBounds(q.removeFromTop(26));
        {
            auto nr = q.removeFromTop(26);
            noiseAmount_.setBounds(nr.removeFromRight(170));
            noise_.setBounds(nr);
        }
        monitor_.setBounds(q.removeFromTop(26));
        auto mv = q.removeFromTop(26);
        monitorVolLabel_.setBounds(mv.removeFromLeft(120).withTrimmedLeft(44));
        monitorVol_.setBounds(mv);
    }
    r.removeFromTop(gap);

    // ---- linha 3: recentes (só se houver) e favoritos ou sugestões
    const auto layoutTiles = [](std::vector<Tile>& tiles, juce::Rectangle<int> area, int maxRows) {
        constexpr int minW = 170, h = 58, tg = 8;
        const int cols = std::max(1, (area.getWidth() + tg) / (minW + tg));
        const int w = (area.getWidth() - tg * (cols - 1)) / cols;
        for (std::size_t i = 0; i < tiles.size(); ++i) {
            const int col = static_cast<int>(i) % cols, row = static_cast<int>(i) / cols;
            juce::Rectangle<int> b{area.getX() + col * (w + tg), area.getY() + row * (h + tg), w, h};
            tiles[i].bounds = (row < maxRows && b.getBottom() <= area.getBottom()) ? b : juce::Rectangle<int>();
        }
    };
    recentTitle_.setVisible(false);
    recentEmpty_.setVisible(false);
    if (recentTiles_.empty()) {
        recentCard_ = {};
    } else {
        recentCard_ = r.removeFromTop(114);
        auto rc = recentCard_.reduced(18, 14);
        rc.removeFromTop(22);
        layoutTiles(recentTiles_, rc, 1);
        r.removeFromTop(gap);
    }
    {   // o cartão de sugestões tem só a altura do que mostra, sem esticar até o fim da janela
        const int maxRows = recentTiles_.empty() ? 2 : 1;
        const int cols = std::max(1, (r.getWidth() - 36 + 8) / (170 + 8));
        const int rowsNeeded = std::min(maxRows, std::max(1, (static_cast<int>(tiles_.size()) + cols - 1) / cols));
        const int needed = 14 + 16 + 6 + (favEmpty_.isVisible() ? 22 : 0) + 8 + rowsNeeded * 66 + 6;
        favCard_ = r.removeFromTop(std::min(r.getHeight(), needed));
    }
    auto f = favCard_.reduced(18, 14);
    favTitle_.setBounds(f.removeFromTop(16).translated(0, -2));
    f.removeFromTop(6);
    favEmpty_.setBounds(f.removeFromTop(favEmpty_.isVisible() ? 22 : 0));
    f.removeFromTop(8);
    layoutTiles(tiles_, f, recentTiles_.empty() ? 2 : 1);
}
