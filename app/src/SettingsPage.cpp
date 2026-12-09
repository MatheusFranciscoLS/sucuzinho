#include "SettingsPage.h"
#include "DiagnosticReport.h"
#include "SetupGuide.h"

namespace {
void setupLabel(juce::Label& l, const juce::String& text, juce::Component& parent, float size = 14.0f,
                bool bold = false) {
    l.setText(text, juce::dontSendNotification);
    l.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
    parent.addAndMakeVisible(l);
}
juce::String ms(int samples, double sr) { return sr > 0 ? juce::String(samples * 1000.0 / sr, 1) + " ms" : "-"; }
struct CategoryInfo {
    const char* title;
    const char* sub;
};
constexpr std::array<CategoryInfo, 5> kCategoryInfo{{
    {"Áudio", "Microfone, saída e latência"},
    {"Teste de voz", "Onde o teste toca"},
    {"Aplicativo", "Bandeja e inicialização"},
    {"Presets e backup", "Pastas, cópias e fábrica"},
    {"Sobre e ajuda", "Versão, guia e registro"},
}};
constexpr const char* kRunKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run\\Sucuzinho";
} // namespace

bool SettingsPage::startWithWindows() { return juce::WindowsRegistry::getValue(kRunKey).isNotEmpty(); }

void SettingsPage::setStartWithWindows(bool on) {
    if (on)
        juce::WindowsRegistry::setValue(
            kRunKey, "\"" + juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName() + "\" --minimizado");
    else
        juce::WindowsRegistry::deleteValue(kRunKey);
}

// Item do menu de categorias: título e uma linha de explicação; o escolhido fica com fundo menta.
class SettingsPage::CategoryButton final : public juce::Button {
public:
    CategoryButton(const juce::String& title, const juce::String& sub) : juce::Button(title), sub_(sub) {
        setClickingTogglesState(false);
        setTriggeredOnMouseDown(true);
        setMouseClickGrabsKeyboardFocus(false);
    }
    void paintButton(juce::Graphics& g, bool highlighted, bool) override {
        auto r = getLocalBounds().toFloat().reduced(2.0f, 1.0f);
        const bool on = getToggleState();
        if (on || highlighted) {
            g.setColour(on ? ui::kAccent.withAlpha(0.13f) : ui::kButton.withAlpha(0.6f));
            g.fillRoundedRectangle(r, 8.0f);
        }
        if (on) {
            g.setColour(ui::kAccent);
            g.fillRoundedRectangle(r.getX(), r.getY() + 10.0f, 3.0f, r.getHeight() - 20.0f, 1.5f);
        }
        if (hasKeyboardFocus(true)) {
            g.setColour(ui::kAccent.withAlpha(0.8f));
            g.drawRoundedRectangle(r, 8.0f, 1.5f);
        }
        auto t = r.reduced(14.0f, 8.0f);
        g.setColour(on ? ui::kAccent : ui::kText);
        g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.drawText(getButtonText(), t.removeFromTop(t.getHeight() / 2.0f), juce::Justification::bottomLeft, true);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(sub_, t, juce::Justification::topLeft, true);
    }

private:
    juce::String sub_;
};

SettingsPage::SettingsPage(AppState& state) : s_(state), probe_(state.engine()) {
    for (int i = 0; i < kCategories; ++i) {
        const auto& info = kCategoryInfo[static_cast<std::size_t>(i)];
        auto& c = cats_[static_cast<std::size_t>(i)];
        c = std::make_unique<CategoryButton>(txt(info.title), txt(info.sub));
        c->setTooltip(txt(info.sub));
        c->onClick = [this, i] { showCategory(i); };
        addAndMakeVisible(*c);
    }
    setupLabel(pageTitle_, {}, *this, 21.0f, true);
    setupLabel(pageSub_, {}, *this, 13.0f);
    pageSub_.setColour(juce::Label::textColourId, ui::kMuted);
    setupLabel(audioInfo_, {}, *this, 13.0f);
    audioInfo_.setColour(juce::Label::textColourId, ui::kMuted);
    audioInfo_.setJustificationType(juce::Justification::topLeft);
    audioInfo_.setMinimumHorizontalScale(1.0f);
    setupLabel(modeLabel_, "Modo do Windows", *this);
    setupLabel(inLabel_, "Microfone", *this);
    setupLabel(outLabel_, txt("Saída"), *this);
    setupLabel(rateLabel_, "Taxa de amostragem", *this);
    setupLabel(bufLabel_, "Buffer", *this);
    setupLabel(cableHint_, {}, *this, 13.0f);
    cableHint_.setColour(juce::Label::textColourId, ui::kWarn);

    modeBox_.addItem(txt("Normal, WASAPI compartilhado"), 1);
    modeBox_.addItem(txt("Baixa latência, se o driver suportar"), 2);
    modeBox_.setSelectedId(s_.engine().choice().mode == kModeLowLatency ? 2 : 1, juce::dontSendNotification);
    for (auto* b : {&modeBox_, &inBox_, &outBox_, &rateBox_, &bufBox_}) {
        addAndMakeVisible(*b);
        b->onChange = [this] {
            if (!updating_)
                applyChoice();
        };
    }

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

    addAndMakeVisible(systemMic_);
    systemMic_.setToggleState(s_.systemMic().enabled(), juce::dontSendNotification);
    systemMic_.onClick = [this] {
        s_.systemMic().setEnabled(systemMic_.getToggleState());
        systemMicHelp_.setText(s_.systemMic().statusText(), juce::dontSendNotification);
    };
    systemMic_.getProperties().set("vcBold", true);
    setupLabel(systemMicHelp_, s_.systemMic().statusText(), *this, 12.5f);
    systemMicHelp_.setColour(juce::Label::textColourId, ui::kMuted);
    systemMicHelp_.setJustificationType(juce::Justification::topLeft);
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
    for (auto* b : {&openLib_, &backupNow_, &openBackups_, &restoreFactory_, &openLog_, &guide_, &copyReport_})
        addAndMakeVisible(*b);
    setupLabel(startupHelp_, txt("Ao ligar o computador, o app abre minimizado na bandeja."), *this, 12.5f);
    setupLabel(trayHelp_, txt("Fechar a janela só esconde o app: a voz continua funcionando."), *this, 12.5f);
    setupLabel(factoryHelp_, txt("Regrava os presets de fábrica com os valores originais. Seus presets e favoritos ficam como estão."),
               *this, 12.5f);
    for (auto* l : {&startupHelp_, &trayHelp_, &factoryHelp_})
        l->setColour(juce::Label::textColourId, ui::kMuted);
    startup_.getProperties().set("vcBold", true);
    closeToTray_.getProperties().set("vcBold", true);
    guide_.setColour(juce::TextButton::buttonColourId, ui::kAccent);
    guide_.setColour(juce::TextButton::textColourOffId, ui::kOnAccent);
    pathLabel_.setJustificationType(juce::Justification::topLeft);
    guide_.onClick = [this] { SetupGuide::show(s_); };
    setupLabel(measureInfo_, {}, *this, 13.0f);
    measureInfo_.setColour(juce::Label::textColourId, ui::kMuted);
    measureInfo_.setJustificationType(juce::Justification::topLeft);
    measureInfo_.setMinimumHorizontalScale(1.0f);
    addAndMakeVisible(measure_);
    measure_.setTooltip(txt("Toca 5 cliques curtos na saída e procura cada um no CABLE Output. Mede só o trecho saída até o cabo."));
    measure_.onClick = [this] { measureLatency(); };
    openLib_.onClick = [this] { s_.libraryDir().revealToUser(); };
    openBackups_.onClick = [this] { s_.backupsDir().revealToUser(); };
    copyReport_.setTooltip(txt("Copia um texto com versão, dispositivos, contadores e últimos eventos do áudio. Não inclui gravações nem áudio."));
    copyReport_.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard(buildDiagnosticReport(s_));
        ui::showMessage(txt("Relatório"), txt("Copiado. Cole no pedido de ajuda. O texto não tem áudio nem gravações."));
    };
    openLog_.onClick = [this] { AppState::dataDir().getChildFile("engine.log").startAsProcess(); };
    backupNow_.onClick = [this] {
        const auto st = s_.backupNow();
        ui::showMessage("Backup", st ? txt("Backup criado na pasta dos backups.") : AppState::fromUtf8(st.message),
                        !st);
    };
    restoreFactory_.onClick = [this] {
        ui::confirm(txt("Restaurar presets de fábrica"),
                    txt("Isso regrava os presets de fábrica com os valores originais. Seus presets e favoritos "
                        "ficam como estão. Continuar?"),
                    [this] {
                        const auto st = s_.restoreFactory();
                        ui::showMessage(txt("Presets de fábrica"),
                                        st ? txt("Presets de fábrica restaurados.") : AppState::fromUtf8(st.message),
                                        !st);
                    });
    };
    setupLabel(aboutLabel_,
               txt("Sucuzinho versão " JUCE_APPLICATION_VERSION_STRING ". Código aberto, licença AGPLv3, feito com JUCE.\n"
                   "O áudio é processado só neste computador: nada é enviado pela internet."),
               *this, 13.5f);
    aboutLabel_.setJustificationType(juce::Justification::topLeft);
    aboutLabel_.setColour(juce::Label::textColourId, ui::kMuted);

    s_.engine().onStateChanged = [this] { refreshFormatLists(); };
    refreshDeviceLists();
    refreshFormatLists();
    refreshMonitorList();

    items_[0] = {&modeLabel_, &modeBox_, &inLabel_, &inBox_, &outLabel_, &outBox_, &rateLabel_, &rateBox_, &bufLabel_, &bufBox_,
                 &cableHint_, &audioInfo_, &measure_, &measureInfo_, &systemMic_, &systemMicHelp_};
    items_[1] = {&monitorLabel_, &monitorBox_, &monitorHint_};
    items_[2] = {&startup_, &startupHelp_, &closeToTray_, &trayHelp_};
    items_[3] = {&pathLabel_, &openLib_, &openBackups_, &backupNow_, &restoreFactory_, &factoryHelp_};
    items_[4] = {&aboutLabel_, &guide_, &openLog_, &copyReport_};
    showCategory(0);
    startTimerHz(2);
}

void SettingsPage::showCategory(int index) {
    category_ = juce::jlimit(0, kCategories - 1, index);
    for (int i = 0; i < kCategories; ++i) {
        cats_[static_cast<std::size_t>(i)]->setToggleState(i == category_, juce::dontSendNotification);
        for (auto* c : items_[static_cast<std::size_t>(i)])
            c->setVisible(i == category_);
    }
    const auto& info = kCategoryInfo[static_cast<std::size_t>(category_)];
    pageTitle_.setText(txt(info.title), juce::dontSendNotification);
    pageSub_.setText(txt(info.sub), juce::dontSendNotification);
    if (category_ == 0) {
        refreshAudioInfo();
        systemMicHelp_.setText(s_.systemMic().statusText(), juce::dontSendNotification);
    }
    resized();
    repaint();
}

// Latência medida (não só a informada pelo driver): clique na saída, escutado no CABLE Output. Pergunta antes porque
// quem estiver ouvindo o CABLE Output (Discord, OBS) escuta os cliques.
void SettingsPage::measureLatency() {
    if (probe_.busy())
        return;
    ui::confirm(txt("Medir latência"),
                txt("O Sucuzinho vai tocar 5 cliques curtos no CABLE Input. Quem estiver ouvindo o CABLE Output (Discord, OBS) "
                    "vai ouvir os cliques. Continuar?"),
                [this] {
                    measure_.setEnabled(false);
                    measureInfo_.setColour(juce::Label::textColourId, ui::kMuted);
                    measureInfo_.setText(txt("Medindo..."), juce::dontSendNotification);
                    juce::Component::SafePointer<SettingsPage> self(this);
                    probe_.start([self](const LatencyProbe::Result& r) {
                        if (self == nullptr)
                            return;
                        self->measure_.setEnabled(true);
                        if (!r.ok) {
                            self->measureInfo_.setColour(juce::Label::textColourId, ui::kWarn);
                            self->measureInfo_.setText(r.message, juce::dontSendNotification);
                            return;
                        }
                        const auto st = self->s_.engine().status();
                        const auto f = [](double v) { return juce::String(v, 1); };
                        const double inMs = st.sampleRate > 0 ? 1000.0 * st.inputLatency / st.sampleRate : 0.0;
                        const double fxMs = st.sampleRate > 0 ? 1000.0 * st.effectsLatency / st.sampleRate : 0.0;
                        juce::String t;
                        t << txt("Medido: saída do Sucuzinho até o cabo ") << f(r.medianMs) << txt(" ms (mín. ") << f(r.minMs)
                          << txt(", máx. ") << f(r.maxMs) << txt("; ") << r.hits << txt(" de 5 cliques).\n")
                          << txt("Estimado até o CABLE Output: microfone ") << f(inMs) << txt(" (informado pelo driver) + efeitos ")
                          << f(fxMs) << txt(" + medido ") << f(r.medianMs) << " = " << f(inMs + fxMs + r.medianMs) << " ms.";
                        self->measureInfo_.setColour(juce::Label::textColourId, ui::kGood);
                        self->measureInfo_.setText(t, juce::dontSendNotification);
                    });
                });
}

void SettingsPage::refreshAudioInfo() {
    const auto st = s_.engine().status();
    juce::String t;
    if (st.running) {
        // mesma conta do Painel: o que o driver informa de entrada e saída mais o atraso dos efeitos ligados
        const int total = st.inputLatency + st.outputLatency + st.effectsLatency;
        t << txt("Rodando a ") << juce::String(st.sampleRate, 0) << " Hz, buffer de " << st.bufferSize << txt(" amostras (")
          << ms(st.bufferSize, st.sampleRate) << txt("). Latência: entrada ") << ms(st.inputLatency, st.sampleRate) << txt(" + saída ")
          << ms(st.outputLatency, st.sampleRate) << txt(" + efeitos ") << ms(st.effectsLatency, st.sampleRate) << " = "
          << ms(total, st.sampleRate) << ".";
    } else {
        t = st.message.isNotEmpty() ? st.message : txt("O áudio está parado.");
    }
    audioInfo_.setText(t, juce::dontSendNotification);
    audioInfo_.setColour(juce::Label::textColourId, st.running ? ui::kMuted : ui::kWarn);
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
        bufBox_.addItem(juce::String(b) + txt(" amostras  ·  ") + ms(b, st.sampleRate), b);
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
    if (category_ == 0)
        refreshAudioInfo();
    if (++ticks_ % 8 == 0 && !inBox_.isPopupActive() && !outBox_.isPopupActive() && !monitorBox_.isPopupActive()) {
        refreshDeviceLists();
        refreshMonitorList();
    }
}

void SettingsPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    ui::drawCard(g, navCard_.toFloat());
    ui::drawCard(g, contentCard_.toFloat());
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold).withKerningFactor(0.08f));
    g.setColour(ui::kMuted);
    g.drawText(txt("CONFIGURAÇÕES"), navCard_.getX() + 18, navCard_.getY() + 14, navCard_.getWidth() - 36, 16,
               juce::Justification::centredLeft, false);
    g.setColour(ui::kLine.withAlpha(0.7f));
    g.fillRect(contentCard_.getX() + 24, pageSub_.getBottom() + 12, contentCard_.getWidth() - 48, 1);
}

void SettingsPage::resized() {
    auto r = getLocalBounds().reduced(16);
    navCard_ = r.removeFromLeft(r.getWidth() >= 1040 ? 260 : 232);
    r.removeFromLeft(12);
    contentCard_ = r;
    {
        auto n = navCard_.reduced(10, 14);
        n.removeFromTop(28);
        for (auto& c : cats_) {
            c->setBounds(n.removeFromTop(56));
            n.removeFromTop(4);
        }
    }
    auto c = contentCard_.reduced(24, 20);
    pageTitle_.setBounds(c.removeFromTop(30));
    pageSub_.setBounds(c.removeFromTop(20));
    c.removeFromTop(28);
    c = c.withWidth(std::min(c.getWidth(), 760));
    const auto row = [&c](juce::Label& l, juce::Component& b) {
        auto line = c.removeFromTop(32);
        l.setBounds(line.removeFromLeft(190));
        b.setBounds(line);
        c.removeFromTop(10);
    };
    const auto pair = [&c](juce::Component& a, juce::Component& b, int w) {
        auto line = c.removeFromTop(34);
        a.setBounds(line.removeFromLeft(w));
        line.removeFromLeft(10);
        b.setBounds(line.removeFromLeft(w));
    };
    switch (category_) {
    case 0:
        row(modeLabel_, modeBox_);
        row(inLabel_, inBox_);
        row(outLabel_, outBox_);
        row(rateLabel_, rateBox_);
        row(bufLabel_, bufBox_);
        c.removeFromTop(6);
        audioInfo_.setBounds(c.removeFromTop(40));
        measure_.setBounds(c.removeFromTop(32).removeFromLeft(250));
        c.removeFromTop(6);
        measureInfo_.setBounds(c.removeFromTop(56));
        cableHint_.setBounds(c.removeFromTop(48));
        c.removeFromTop(10);
        systemMic_.setBounds(c.removeFromTop(28));
        systemMicHelp_.setBounds(c.removeFromTop(40).withTrimmedLeft(46));
        break;
    case 1:
        row(monitorLabel_, monitorBox_);
        monitorHint_.setBounds(c.removeFromTop(24));
        break;
    case 2:
        startup_.setBounds(c.removeFromTop(28));
        startupHelp_.setBounds(c.removeFromTop(22).withTrimmedLeft(46));
        c.removeFromTop(16);
        closeToTray_.setBounds(c.removeFromTop(28));
        trayHelp_.setBounds(c.removeFromTop(22).withTrimmedLeft(46));
        break;
    case 3:
        pathLabel_.setBounds(c.removeFromTop(48));
        c.removeFromTop(10);
        pair(openLib_, openBackups_, 230);
        c.removeFromTop(10);
        backupNow_.setBounds(c.removeFromTop(34).withWidth(230));
        c.removeFromTop(28);
        restoreFactory_.setBounds(c.removeFromTop(34).withWidth(260));
        c.removeFromTop(6);
        factoryHelp_.setBounds(c.removeFromTop(22));
        break;
    default:
        aboutLabel_.setBounds(c.removeFromTop(48));
        c.removeFromTop(14);
        pair(guide_, openLog_, 230);
        c.removeFromTop(10);
        copyReport_.setBounds(c.removeFromTop(34).withWidth(260));
        break;
    }
}
