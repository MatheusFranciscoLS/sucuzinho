#include "SettingsPage.h"
#include "SetupGuide.h"

namespace {
void setupLabel(juce::Label& l, const juce::String& text, juce::Component& parent, float size = 14.0f,
                bool bold = false) {
    l.setText(text, juce::dontSendNotification);
    l.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
    parent.addAndMakeVisible(l);
}
juce::String ms(int samples, double sr) { return sr > 0 ? juce::String(samples * 1000.0 / sr, 1) + " ms" : "-"; }
constexpr const char* kRunKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run\\VoiceChanger";
} // namespace

bool SettingsPage::startWithWindows() { return juce::WindowsRegistry::getValue(kRunKey).isNotEmpty(); }

void SettingsPage::setStartWithWindows(bool on) {
    if (on)
        juce::WindowsRegistry::setValue(
            kRunKey, "\"" + juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName() + "\" --minimizado");
    else
        juce::WindowsRegistry::deleteValue(kRunKey);
}

SettingsPage::SettingsPage(AppState& state) : s_(state) {
    setupLabel(audioTitle_, txt("Áudio (microfone → cabo virtual)"), *this, 16.0f, true);
    setupLabel(modeLabel_, "Modo do Windows", *this);
    setupLabel(inLabel_, "Microfone", *this);
    setupLabel(outLabel_, txt("Saída (cabo virtual)"), *this);
    setupLabel(rateLabel_, "Taxa de amostragem", *this);
    setupLabel(bufLabel_, "Buffer", *this);
    setupLabel(cableHint_, {}, *this, 13.0f);
    cableHint_.setColour(juce::Label::textColourId, ui::kWarn);

    modeBox_.addItem("Normal (WASAPI compartilhado)", 1);
    modeBox_.addItem(txt("Baixa latência (WASAPI, se o driver suportar)"), 2);
    modeBox_.setSelectedId(s_.engine().choice().mode == kModeLowLatency ? 2 : 1, juce::dontSendNotification);
    for (auto* b : {&modeBox_, &inBox_, &outBox_, &rateBox_, &bufBox_}) {
        addAndMakeVisible(*b);
        b->onChange = [this] {
            if (!updating_)
                applyChoice();
        };
    }

    setupLabel(testTitle_, "Teste de voz", *this, 16.0f, true);
    setupLabel(monitorLabel_, "Fone do teste", *this);
    setupLabel(monitorHint_,
               txt("O teste de voz toca neste dispositivo, nunca no cabo virtual."), *this, 13.0f);
    monitorHint_.setColour(juce::Label::textColourId, ui::kMuted);
    addAndMakeVisible(monitorBox_);
    monitorBox_.onChange = [this] {
        if (updating_)
            return;
        s_.player().setChosenName(monitorBox_.getSelectedId() == 1 ? juce::String() : monitorBox_.getText());
        s_.sendChangeMessage();
    };

    setupLabel(appTitle_, "Aplicativo e presets", *this, 16.0f, true);
    addAndMakeVisible(startup_);
    startup_.setToggleState(startWithWindows(), juce::dontSendNotification);
    startup_.onClick = [this] { setStartWithWindows(startup_.getToggleState()); };
    addAndMakeVisible(closeToTray_);
    closeToTray_.setToggleState(s_.engine().settings().getBoolValue("closeToTray", true), juce::dontSendNotification);
    closeToTray_.onClick = [this] {
        s_.engine().settings().setValue("closeToTray", closeToTray_.getToggleState());
        s_.engine().settings().saveIfNeeded();
    };
    setupLabel(pathLabel_, "Presets: " + s_.libraryDir().getFullPathName() + "\nBackups: " +
                               s_.backupsDir().getFullPathName(),
               *this, 12.0f);
    pathLabel_.setColour(juce::Label::textColourId, ui::kMuted);
    for (auto* b : {&openLib_, &backupNow_, &openBackups_, &restoreFactory_, &openLog_, &guide_})
        addAndMakeVisible(*b);
    guide_.onClick = [this] { SetupGuide::show(s_); };
    openLib_.onClick = [this] { s_.libraryDir().revealToUser(); };
    openBackups_.onClick = [this] { s_.backupsDir().revealToUser(); };
    openLog_.onClick = [this] { AppState::dataDir().getChildFile("engine.log").startAsProcess(); };
    backupNow_.onClick = [this] {
        const auto st = s_.backupNow();
        ui::showMessage("Backup", st ? txt("Backup criado na pasta dos backups.") : AppState::fromUtf8(st.message),
                        !st);
    };
    restoreFactory_.onClick = [this] {
        ui::confirm(txt("Restaurar presets de fábrica"),
                    txt("Isso regrava os presets de fábrica com os valores originais (seus presets e favoritos "
                        "ficam como estão). Continuar?"),
                    [this] {
                        const auto st = s_.restoreFactory();
                        ui::showMessage(txt("Presets de fábrica"),
                                        st ? txt("Presets de fábrica restaurados.") : AppState::fromUtf8(st.message),
                                        !st);
                    });
    };
    setupLabel(aboutLabel_,
               txt("VoiceChanger versão " JUCE_APPLICATION_VERSION_STRING " — código aberto (AGPLv3, JUCE). Áudio processado só neste computador; nada é enviado "
                   "pela internet."),
               *this, 12.0f);
    aboutLabel_.setColour(juce::Label::textColourId, ui::kMuted);

    s_.engine().onStateChanged = [this] { refreshFormatLists(); };
    refreshDeviceLists();
    refreshFormatLists();
    refreshMonitorList();
    startTimerHz(2);
}

SettingsPage::~SettingsPage() {
    stopTimer();
    s_.engine().onStateChanged = nullptr;
}

void SettingsPage::refreshDeviceLists() {
    const juce::ScopedValueSetter<bool> guard(updating_, true);
    const auto c = s_.engine().choice();
    const auto fill = [](juce::ComboBox& box, const juce::StringArray& names, const juce::String& selected) {
        box.clear(juce::dontSendNotification);
        box.addItemList(names, 1);
        const int idx = names.indexOf(selected);
        if (idx >= 0)
            box.setSelectedItemIndex(idx, juce::dontSendNotification);
        else
            box.setText(selected.isEmpty() ? juce::String("(nenhum)") : selected + " (desconectado)",
                        juce::dontSendNotification);
    };
    fill(inBox_, s_.engine().inputNames(), c.input);
    fill(outBox_, s_.engine().outputNames(), c.output);
    cableHint_.setText(s_.engine().cableInstalled()
                           ? juce::String()
                           : txt("VB-Cable não encontrado. Instale o VB-Cable (grátis, vb-audio.com/Cable) e reinicie "
                                 "o computador. Depois, nos outros apps, escolha \"CABLE Output\" como microfone."),
                       juce::dontSendNotification);
}

void SettingsPage::refreshFormatLists() {
    const juce::ScopedValueSetter<bool> guard(updating_, true);
    const auto st = s_.engine().status();
    rateBox_.clear(juce::dontSendNotification);
    for (auto r : s_.engine().sampleRates())
        rateBox_.addItem(juce::String(r, 0) + " Hz", juce::roundToInt(r));
    rateBox_.setSelectedId(juce::roundToInt(st.sampleRate), juce::dontSendNotification);
    bufBox_.clear(juce::dontSendNotification);
    for (auto b : s_.engine().bufferSizes())
        bufBox_.addItem(juce::String(b) + " amostras (" + ms(b, st.sampleRate) + ")", b);
    bufBox_.setSelectedId(st.bufferSize, juce::dontSendNotification);
    rateBox_.setEnabled(st.running);
    bufBox_.setEnabled(st.running);
}

void SettingsPage::refreshMonitorList() {
    const juce::ScopedValueSetter<bool> guard(updating_, true);
    monitorBox_.clear(juce::dontSendNotification);
    monitorBox_.addItem(txt("Saída padrão do Windows"), 1);
    const auto names = s_.player().monitorChoices();
    for (int i = 0; i < names.size(); ++i)
        monitorBox_.addItem(names[i], i + 2);
    const auto chosen = s_.player().chosenName();
    const int idx = names.indexOf(chosen);
    monitorBox_.setSelectedId(chosen.isEmpty() ? 1 : (idx >= 0 ? idx + 2 : 1), juce::dontSendNotification);
}

void SettingsPage::applyChoice() {
    DeviceChoice c = s_.engine().choice();
    const juce::String mode = modeBox_.getSelectedId() == 2 ? kModeLowLatency : kModeShared;
    if (mode != c.mode) {
        c.mode = mode;
        c.sampleRate = 0;
        c.bufferSize = 0;
        s_.engine().setChoice(c);
        refreshDeviceLists();
        return;
    }
    if (inBox_.getSelectedItemIndex() >= 0)
        c.input = inBox_.getText();
    if (outBox_.getSelectedItemIndex() >= 0)
        c.output = outBox_.getText();
    if (rateBox_.getSelectedId() > 0)
        c.sampleRate = rateBox_.getSelectedId();
    if (bufBox_.getSelectedId() > 0)
        c.bufferSize = bufBox_.getSelectedId();
    s_.engine().setChoice(c);
    refreshDeviceLists();
}

void SettingsPage::timerCallback() {
    if (!isShowing())
        return;
    // Lista de dispositivos pode ter mudado (plugou/desplugou): atualiza a cada ~4 s, sem mexer se um menu está aberto.
    if (++ticks_ % 8 == 0 && !inBox_.isPopupActive() && !outBox_.isPopupActive() && !monitorBox_.isPopupActive()) {
        refreshDeviceLists();
        refreshMonitorList();
    }
}

void SettingsPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (auto& c : cards_)
        ui::drawCard(g, c.toFloat());
}

void SettingsPage::resized() {
    cards_.clear();
    auto r = getLocalBounds().reduced(14);
    const auto card = [&](int h) {
        auto c = r.removeFromTop(h);
        cards_.push_back(c);
        r.removeFromTop(12);
        return c.reduced(14, 10);
    };
    const auto row = [&](juce::Rectangle<int>& area, juce::Label& l, juce::Component& b) {
        auto line = area.removeFromTop(28);
        l.setBounds(line.removeFromLeft(170));
        b.setBounds(line);
        area.removeFromTop(6);
    };

    auto a = card(28 + 5 * 34 + 52 + 20);
    audioTitle_.setBounds(a.removeFromTop(28));
    row(a, modeLabel_, modeBox_);
    row(a, inLabel_, inBox_);
    row(a, outLabel_, outBox_);
    row(a, rateLabel_, rateBox_);
    row(a, bufLabel_, bufBox_);
    cableHint_.setBounds(a.removeFromTop(48));

    auto t = card(28 + 34 + 26 + 20);
    testTitle_.setBounds(t.removeFromTop(28));
    row(t, monitorLabel_, monitorBox_);
    monitorHint_.setBounds(t.removeFromTop(24));

    auto p = card(28 + 30 + 28 + 44 + 40 + 40 + 20);
    appTitle_.setBounds(p.removeFromTop(28));
    startup_.setBounds(p.removeFromTop(28));
    closeToTray_.setBounds(p.removeFromTop(28));
    p.removeFromTop(4);
    pathLabel_.setBounds(p.removeFromTop(40));
    auto b1 = p.removeFromTop(32);
    openLib_.setBounds(b1.removeFromLeft(200));
    b1.removeFromLeft(8);
    backupNow_.setBounds(b1.removeFromLeft(170));
    b1.removeFromLeft(8);
    openBackups_.setBounds(b1.removeFromLeft(200));
    p.removeFromTop(8);
    auto b2 = p.removeFromTop(32);
    restoreFactory_.setBounds(b2.removeFromLeft(240));
    b2.removeFromLeft(8);
    openLog_.setBounds(b2.removeFromLeft(280));
    b2.removeFromLeft(8);
    guide_.setBounds(b2.removeFromLeft(200));
    aboutLabel_.setBounds(r.removeFromTop(40));
}
