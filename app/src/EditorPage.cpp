#include "EditorPage.h"

EditorPage::EditorPage(AppState& state) : s_(state) {
    name_.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    hint_.setFont(juce::FontOptions(13.0f));
    hint_.setColour(juce::Label::textColourId, ui::kMuted);
    testTitle_.setText("Teste de voz", juce::dontSendNotification);
    testTitle_.setFont(juce::FontOptions(16.0f, juce::Font::bold));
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

    for (auto* c : std::initializer_list<juce::Component*>{&name_, &hint_, &testTitle_, &testHelp_, &testStatus_,
                                                           &device_, &secondsLabel_, &saveNew_, &overwrite_, &revert_,
                                                           &record_, &playOrig_, &playFx_, &stop_, &seconds_, &bar_,
                                                           &view_})
        addAndMakeVisible(*c);
    view_.setViewedComponent(&panel_, false);
    view_.setScrollBarsShown(true, false);

    saveNew_.onClick = [this] { saveAsNew(); };
    overwrite_.onClick = [this] {
        const auto st = s_.overwriteCurrent();
        if (!st)
            ui::showMessage("Sobrescrever", AppState::fromUtf8(st.message), true);
        else
            hint_.setText(txt("Preset atualizado (a versão anterior ficou em backup)."), juce::dontSendNotification);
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
}

void EditorPage::refresh() {
    if (seenApplied_ != s_.appliedCounter()) {
        seenApplied_ = s_.appliedCounter();
        panel_.syncFromChain();
    }
    const auto* e = s_.current();
    const bool modified = e != nullptr && s_.isModified();
    juce::String text = e ? AppState::fromUtf8(e->preset.name) : txt("(sem preset: ajuste livre)");
    if (e && e->preset.factory)
        text += txt("  · de fábrica");
    if (modified)
        text += txt("  · modificado");
    name_.setText(text, juce::dontSendNotification);
    name_.setColour(juce::Label::textColourId, modified ? ui::kWarn : juce::Colours::white);
    overwrite_.setEnabled(e != nullptr && !e->preset.factory && modified);
    revert_.setEnabled(modified);
    const auto dev = s_.player().chosenName();
    device_.setText("Fone do teste: " + (dev.isEmpty() ? txt("saída padrão do Windows") : dev) +
                        "  (troque em Configurações)",
                    juce::dontSendNotification);
}

void EditorPage::saveAsNew() {
    ui::askText(this, "Salvar como novo preset", "Nome do novo preset (vai para \"Meus presets\"):", {},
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

void EditorPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    ui::drawCard(g, testCard_.toFloat());
}

void EditorPage::resized() {
    auto r = getLocalBounds().reduced(14);
    auto top = r.removeFromTop(34);
    auto buttons = top.removeFromRight(420);
    revert_.setBounds(buttons.removeFromRight(130));
    buttons.removeFromRight(6);
    overwrite_.setBounds(buttons.removeFromRight(110));
    buttons.removeFromRight(6);
    saveNew_.setBounds(buttons.removeFromRight(130));
    name_.setBounds(top);
    hint_.setBounds(r.removeFromTop(22));
    r.removeFromTop(6);

    testCard_ = r.removeFromRight(330);
    r.removeFromRight(12);
    view_.setBounds(r);
    panel_.setSize(r.getWidth() - view_.getScrollBarThickness(), panel_.contentHeight());

    auto c = testCard_.reduced(14);
    testTitle_.setBounds(c.removeFromTop(26));
    testHelp_.setBounds(c.removeFromTop(86));
    auto row = c.removeFromTop(28);
    secondsLabel_.setBounds(row.removeFromLeft(70));
    seconds_.setBounds(row);
    c.removeFromTop(8);
    record_.setBounds(c.removeFromTop(32));
    c.removeFromTop(8);
    bar_.setBounds(c.removeFromTop(12));
    c.removeFromTop(8);
    playOrig_.setBounds(c.removeFromTop(32));
    c.removeFromTop(6);
    playFx_.setBounds(c.removeFromTop(32));
    c.removeFromTop(6);
    stop_.setBounds(c.removeFromTop(28));
    c.removeFromTop(8);
    testStatus_.setBounds(c.removeFromTop(48));
    device_.setBounds(c.removeFromTop(40));
}
