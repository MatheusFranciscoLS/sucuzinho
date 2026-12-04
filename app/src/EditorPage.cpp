#include "EditorPage.h"

EditorPage::EditorPage(AppState& state) : s_(state) {
    name_.setFont(juce::FontOptions(21.0f, juce::Font::bold));
    name_.setMinimumHorizontalScale(0.8f);
    hint_.setFont(juce::FontOptions(13.0f));
    hint_.setColour(juce::Label::textColourId, ui::kMuted);
    testHelp_.setText(txt("Grave sua voz passando pelos efeitos atuais e ouça no fone, sem ninguém do Discord/OBS ouvir. "
                          "Ouça também o original para comparar. Mude um efeito e grave de novo."),
                      juce::dontSendNotification);
    testHelp_.setFont(juce::FontOptions(13.0f));
    testHelp_.setColour(juce::Label::textColourId, ui::kMuted);
    testHelp_.setMinimumHorizontalScale(1.0f);
    testStatus_.setFont(juce::FontOptions(13.0f));
    device_.setFont(juce::FontOptions(12.0f));
    device_.setColour(juce::Label::textColourId, ui::kMuted);
    secondsLabel_.setText(txt("Duração"), juce::dontSendNotification);
    secondsLabel_.setFont(juce::FontOptions(13.0f));
    for (int s : {3, 5, 8, 10})
        seconds_.addItem(juce::String(s) + " segundos", s);
    seconds_.setSelectedId(5, juce::dontSendNotification);

    for (auto* c : std::initializer_list<juce::Component*>{&name_, &hint_, &testHelp_, &testStatus_,
                                                           &device_, &secondsLabel_, &saveNew_, &overwrite_, &revert_,
                                                           &record_, &playOrig_, &playFx_, &stop_, &seconds_, &bar_,
                                                           &view_})
        addAndMakeVisible(*c);
    view_.setViewedComponent(&panel_, false);
    view_.setScrollBarsShown(true, false);
    panel_.onLayoutChanged = [this] { repaint(); };
    saveNew_.setColour(juce::TextButton::buttonColourId, ui::kAccent);
    saveNew_.setColour(juce::TextButton::textColourOffId, ui::kOnAccent);
    record_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xffa8233a));
    record_.setColour(juce::TextButton::textColourOffId, ui::kText);
    stop_.setButtonText(txt("■ Parar"));
    playOrig_.setButtonText(txt("▶ Original"));
    playFx_.setButtonText(txt("▶ Com efeito"));
    playOrig_.setTooltip(txt("Ouve a gravação sem efeito"));
    playFx_.setTooltip(txt("Ouve a gravação com os efeitos atuais"));

    saveNew_.onClick = [this] { saveAsNew(); };
    overwrite_.onClick = [this] {
        const auto st = s_.overwriteCurrent();
        if (!st)
            ui::showMessage("Sobrescrever", AppState::fromUtf8(st.message), true);
        else
            hint_.setText(txt("Preset atualizado. A versão anterior ficou no backup."), juce::dontSendNotification);
        refresh();
    };
    revert_.onClick = [this] {
        if (!s_.currentId().empty())
            s_.apply(s_.currentId());
    };
    record_.onClick = [this] { startRecording(); };
    playOrig_.onClick = [this] { play(false); };
    playFx_.onClick = [this] { play(true); };
    stop_.onClick = [this] { s_.player().stop(); };
    s_.player().onFinished = [this] { testStatus_.setText("Fim da reprodução.", juce::dontSendNotification); };

    s_.addChangeListener(this);
    refresh();
    startTimerHz(10);
}

EditorPage::~EditorPage() {
    stopTimer();
    s_.removeChangeListener(this);
    s_.player().onFinished = nullptr;
    panel_.onLayoutChanged = nullptr;
}

void EditorPage::refresh() {
    if (seenApplied_ != s_.appliedCounter()) {
        seenApplied_ = s_.appliedCounter();
        panel_.syncFromChain();
    }
    const auto* e = s_.current();
    const bool modified = e != nullptr && s_.isModified();
    const juce::String text = e ? AppState::fromUtf8(e->preset.name) : txt("Sem preset: ajuste livre");
    juce::String title = text;
    if (e && e->preset.factory)
        title += txt(", de fábrica");
    if (modified)
        title += txt(", modificado");
    if (name_.getText() != text || name_.getTitle() != title) {
        name_.setText(text, juce::dontSendNotification);
        name_.setTitle(title); // leitor de tela ouve também as etiquetas desenhadas ao lado
        resized();
        repaint();
    }
    name_.setColour(juce::Label::textColourId, ui::kText);
    if (const auto sig = chainSignature() + (modified ? "*" : ""); sig != chainSig_) {
        chainSig_ = sig;
        repaint();
    }
    overwrite_.setEnabled(e != nullptr && !e->preset.factory && modified);
    revert_.setEnabled(modified);
    const auto dev = s_.player().chosenName();
    device_.setText(txt("Fone do teste: ") + (dev.isEmpty() ? txt("saída padrão do Windows") : dev) +
                        txt(". Troque em Configurações > Teste de voz."),
                    juce::dontSendNotification);
}

void EditorPage::saveAsNew() {
    ui::askText(this, "Salvar como novo preset", "Nome do novo preset. Ele fica na pasta \"Meus presets\".", {},
                [this](juce::String name) {
                    const auto st = s_.saveAsNew(name, {});
                    if (!st)
                        ui::showMessage("Salvar como novo", AppState::fromUtf8(st.message), true);
                    else
                        hint_.setText("Preset salvo: " + name, juce::dontSendNotification);
                });
}

void EditorPage::startRecording() {
    s_.player().stop();
    if (!s_.engine().startTestRecording(seconds_.getSelectedId())) {
        testStatus_.setText(txt("O áudio não está passando. Confira microfone e saída em Configurações."),
                            juce::dontSendNotification);
        testStatus_.setColour(juce::Label::textColourId, ui::kWarn);
        return;
    }
    recording_ = true;
    testStatus_.setText(txt("Gravando... fale agora!"), juce::dontSendNotification);
    testStatus_.setColour(juce::Label::textColourId, ui::kGood);
}

void EditorPage::play(bool processed) {
    const auto err = s_.player().play(processed);
    testStatus_.setText(err.isEmpty() ? (processed ? txt("Tocando: com efeito") : txt("Tocando: original")) : err,
                        juce::dontSendNotification);
    testStatus_.setColour(juce::Label::textColourId, err.isEmpty() ? ui::kGood : ui::kWarn);
}

void EditorPage::timerCallback() {
    if (!isShowing())
        return;
    if (recording_ && !s_.engine().testRecording()) {
        AudioEngine::TestClip clip;
        if (s_.engine().takeTestClip(clip)) {
            s_.player().setClip(std::move(clip));
            testStatus_.setText(txt("Gravado. Agora ouça o original e o com efeito."), juce::dontSendNotification);
            testStatus_.setColour(juce::Label::textColourId, ui::kGood);
        }
        recording_ = false;
    }
    progress_ = recording_ ? s_.engine().testRecordingProgress() : s_.player().progress();
    const bool busy = recording_;
    record_.setEnabled(!busy);
    playOrig_.setEnabled(!busy && s_.player().hasClip());
    playFx_.setEnabled(!busy && s_.player().hasClip());
    stop_.setEnabled(s_.player().playing());
    static int tick = 0;
    if (++tick % 3 == 0)
        refresh(); // atualiza "modificado" enquanto mexe nos sliders
}

juce::String EditorPage::chainSignature() const {
    auto& chain = s_.engine().chain();
    juce::String sig;
    for (int id : chain.order())
        if (chain.isEnabled(id))
            sig << id << ',';
    return sig;
}

void EditorPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    ui::drawCard(g, headCard_.toFloat());
    ui::drawCard(g, testCard_.toFloat());
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold).withKerningFactor(0.08f));
    g.setColour(ui::kMuted);
    g.drawText(txt("TESTE DE VOZ"), testCard_.getX() + 16, testCard_.getY() + 14, testCard_.getWidth() - 32, 16,
               juce::Justification::centredLeft, false);

    // etiquetas ao lado do nome
    const auto* e = s_.current();
    const float cy = static_cast<float>(name_.getBounds().getCentreY()) - 10.0f;
    float x = chipsX_;
    if (e && e->preset.factory)
        x += ui::drawChip(g, x, cy, txt("de fábrica"), ui::kMuted) + 6.0f;
    if (e && s_.isModified())
        ui::drawChip(g, x, cy, txt("modificado"), ui::kWarn);
    paintChain(g);
}

// Faixa "CADEIA": Microfone → efeitos ligados, na ordem de processamento → Saída. Clicar num efeito rola até ele.
void EditorPage::paintChain(juce::Graphics& g) {
    chainHits_.clear();
    if (chainArea_.isEmpty())
        return;
    auto& chain = s_.engine().chain();
    const auto area = chainArea_.toFloat();
    const float h = 22.0f, y = area.getCentreY() - h / 2.0f;
    float x = area.getX();
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold).withKerningFactor(0.08f));
    g.setColour(ui::kMuted);
    g.drawText(txt("CADEIA"), juce::Rectangle<float>(x, area.getY(), 64.0f, area.getHeight()), juce::Justification::centredLeft, false);
    x += 64.0f;

    const auto arrow = [&g, y, h](float ax) {
        juce::Path p;
        const float cy = y + h / 2.0f;
        p.startNewSubPath(ax + 3.0f, cy);
        p.lineTo(ax + 13.0f, cy);
        p.startNewSubPath(ax + 9.0f, cy - 4.0f);
        p.lineTo(ax + 13.0f, cy);
        p.lineTo(ax + 9.0f, cy + 4.0f);
        g.setColour(ui::kMuted);
        g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return 18.0f;
    };
    const auto out = txt("Saída");
    const float reserve = 18.0f + ui::chipWidth(out) + 4.0f;

    x += ui::drawChip(g, x, y, txt("Microfone"), ui::kMuted, h);
    std::vector<int> on;
    for (int id : chain.order())
        if (chain.isEnabled(id))
            on.push_back(id);
    if (on.empty()) {
        x += arrow(x);
        const auto note = txt("nenhum efeito ligado: a voz passa limpa");
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(12.5f));
        const float w = juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(12.5f)), note) + 4.0f;
        g.drawText(note, juce::Rectangle<float>(x + 2.0f, y, w, h), juce::Justification::centredLeft, false);
        x += w + 4.0f;
    }
    for (std::size_t i = 0; i < on.size(); ++i) {
        const auto name = txt(chain.effect(on[i]).name());
        const float w = ui::chipWidth(name);
        const int left = static_cast<int>(on.size() - i);
        if (x + 18.0f + w + reserve > area.getRight() && left > 0) { // não cabe: resume o resto em "+N"
            x += arrow(x);
            x += ui::drawChip(g, x, y, "+" + juce::String(left), ui::kAccent, h);
            break;
        }
        x += arrow(x);
        chainHits_.push_back({juce::Rectangle<float>(x, y, w, h).toNearestInt(), on[i]});
        x += ui::drawChip(g, x, y, name, ui::kAccent, h);
    }
    x += arrow(x);
    ui::drawChip(g, x, y, out, ui::kMuted, h);
}

void EditorPage::mouseUp(const juce::MouseEvent& ev) {
    for (const auto& [r, id] : chainHits_)
        if (r.contains(ev.getPosition())) {
            const int top = panel_.moduleTop(id);
            if (top >= 0)
                view_.setViewPosition(0, std::max(0, top - 4));
            return;
        }
}

void EditorPage::mouseMove(const juce::MouseEvent& ev) {
    bool over = false;
    for (const auto& hit : chainHits_)
        over = over || hit.first.contains(ev.getPosition());
    setMouseCursor(over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void EditorPage::resized() {
    auto r = getLocalBounds().reduced(16);
    headCard_ = r.removeFromTop(100);
    r.removeFromTop(12);

    auto in = headCard_.reduced(18, 14);
    auto row1 = in.removeFromTop(36);
    revert_.setBounds(row1.removeFromRight(150));
    row1.removeFromRight(8);
    overwrite_.setBounds(row1.removeFromRight(120));
    row1.removeFromRight(8);
    saveNew_.setBounds(row1.removeFromRight(150));
    row1.removeFromRight(16);
    const auto* e = s_.current();
    float chips = 0.0f;
    if (e && e->preset.factory)
        chips += ui::chipWidth(txt("de fábrica")) + 6.0f;
    chips += ui::chipWidth(txt("modificado")) + 6.0f; // reserva sempre: o nome não pula quando aparece
    const float nameW = juce::GlyphArrangement::getStringWidth(name_.getFont(), name_.getText()) + 8.0f;
    const int nameMax = std::max(80, row1.getWidth() - static_cast<int>(chips) - 8);
    name_.setBounds(row1.removeFromLeft(std::min(nameMax, static_cast<int>(nameW))));
    name_.setBorderSize({});
    chipsX_ = static_cast<float>(name_.getRight() + 10);
    row1.removeFromLeft(static_cast<int>(chips) + 14);
    hint_.setBounds(row1);
    hint_.setJustificationType(juce::Justification::centredRight);
    in.removeFromTop(10);
    chainArea_ = in.removeFromTop(26);

    const bool roomy = r.getWidth() >= 1040;
    testCard_ = r.removeFromRight(roomy ? 320 : 290);
    r.removeFromRight(12);
    view_.setBounds(r);
    panel_.setSize(r.getWidth() - view_.getScrollBarThickness() - 6, panel_.contentHeight());

    auto c = testCard_.reduced(16);
    c.removeFromTop(26);
    testHelp_.setBounds(c.removeFromTop(76));
    c.removeFromTop(6);
    auto row = c.removeFromTop(30);
    secondsLabel_.setBounds(row.removeFromLeft(70));
    seconds_.setBounds(row);
    c.removeFromTop(12);
    record_.setBounds(c.removeFromTop(38));
    c.removeFromTop(10);
    bar_.setBounds(c.removeFromTop(10));
    c.removeFromTop(10);
    auto plays = c.removeFromTop(34);
    const int half = (plays.getWidth() - 8) / 2;
    playOrig_.setBounds(plays.removeFromLeft(half));
    playFx_.setBounds(plays.withTrimmedLeft(8));
    c.removeFromTop(8);
    stop_.setBounds(c.removeFromTop(30));
    c.removeFromTop(10);
    testStatus_.setBounds(c.removeFromTop(48));
    device_.setBounds(c.removeFromBottom(40));
}
