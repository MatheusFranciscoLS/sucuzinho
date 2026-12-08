#include "SetupGuide.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace {
juce::Component::SafePointer<juce::DialogWindow> gWindow;
constexpr int kW = 700, kH = 664;
} // namespace

void SetupGuide::show(AppState& state) {
    if (gWindow != nullptr) {
        gWindow->toFront(true);
        return;
    }
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = txt("Guia de configuração");
    o.content.setOwned(new SetupGuide(state));
    o.dialogBackgroundColour = ui::kBg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    gWindow = o.launchAsync();
}

SetupGuide::SetupGuide(AppState& state) : s_(state) {
    for (auto* c : std::initializer_list<juce::Component*>{&meter_, &monitorBox_, &cableLink_, &test_, &done_, &testStatus_, &systemMic_})
        addAndMakeVisible(*c);
    // Primeira abertura: já vem marcado, para o Audacity e outros programas receberem a voz alterada sem configurar nada.
    if (!s_.engine().settings().getBoolValue("firstRunDone", false) && !s_.engine().settings().containsKey("systemMic"))
        s_.systemMic().setEnabled(true);
    systemMic_.setToggleState(s_.systemMic().enabled(), juce::dontSendNotification);
    systemMic_.onClick = [this] { s_.systemMic().setEnabled(systemMic_.getToggleState()); };
    cableLink_.setButtonText(txt("Abrir a página do VB-Cable"));
    test_.setButtonText(txt("Gravar 4 s e ouvir minha voz alterada"));
    done_.setColour(juce::TextButton::buttonColourId, ui::kAccent);
    done_.setColour(juce::TextButton::textColourOffId, ui::kOnAccent);
    testStatus_.setFont(juce::FontOptions(13.0f));
    testStatus_.setColour(juce::Label::textColourId, ui::kMuted);

    const auto choices = s_.player().monitorChoices();
    monitorBox_.addItem(txt("Saída padrão do Windows"), 1);
    for (int i = 0; i < choices.size(); ++i)
        monitorBox_.addItem(choices[i], i + 2);
    const auto chosen = s_.player().chosenName();
    const int found = chosen.isEmpty() ? -1 : choices.indexOf(chosen);
    monitorBox_.setSelectedId(found >= 0 ? found + 2 : 1, juce::dontSendNotification);
    monitorBox_.onChange = [this] {
        s_.player().setChosenName(monitorBox_.getSelectedId() == 1 ? juce::String() : monitorBox_.getText());
        s_.sendChangeMessage();
    };
    cableLink_.onClick = [] { juce::URL("https://vb-audio.com/Cable/").launchInDefaultBrowser(); };
    test_.onClick = [this] { startTest(); };
    done_.onClick = [this] {
        s_.engine().settings().setValue("firstRunDone", true);
        s_.engine().settings().saveIfNeeded();
        if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
            dw->exitModalState(0);
    };
    setSize(kW, kH);
    timerCallback();
    startTimerHz(10);
}

SetupGuide::~SetupGuide() {
    stopTimer();
    s_.player().stop();
    s_.engine().settings().setValue("firstRunDone", true); // fechou o guia pelo X: não mostra sozinho de novo
    s_.engine().settings().saveIfNeeded();
}

void SetupGuide::startTest() {
    s_.player().stop();
    if (!s_.engine().startTestRecording(4.0)) {
        testStatus_.setText(txt("O áudio não está passando. Resolva os itens acima e tente de novo."), juce::dontSendNotification);
        testStatus_.setColour(juce::Label::textColourId, ui::kWarn);
        return;
    }
    recording_ = true;
    testStatus_.setText(txt("Gravando 4 segundos: fale uma frase agora..."), juce::dontSendNotification);
    testStatus_.setColour(juce::Label::textColourId, ui::kGood);
}

void SetupGuide::timerCallback() {
    const auto lv = s_.engine().inputMeter().read();
    meter_.update(lv);
    peak_ = std::max(peak_, lv.peak);
    const auto st = s_.engine().status();
    const auto c = s_.engine().choice();

    // 1) microfone
    rows_[0].title = txt("1. Microfone");
    rows_[0].ok = st.running && peak_ > 0.01f; // ouviu algo acima de -40 dB
    rows_[0].detail = !st.running ? txt("Nenhum microfone ativo: escolha um em Configurações.")
                      : peak_ > 0.01f ? txt("Ouvi sua voz em: ") + c.input
                                      : txt("Usando: ") + c.input + txt(". Fale alguma coisa e veja a barra mexer.");
    // 2) cabo virtual
    const bool cable = s_.engine().cableInstalled();
    const bool outCable = c.output.containsIgnoreCase("cable");
    rows_[1].title = txt("2. Cabo virtual VB-Cable");
    rows_[1].ok = cable && outCable && st.running;
    rows_[1].detail = !cable ? txt("O VB-Cable não está instalado. Instale (grátis), reinicie o computador e abra o Sucuzinho de novo.")
                      : !outCable ? txt("A saída não é o cabo. Em Configurações > Saída escolha \"CABLE Input\".")
                      : txt("Enviando sua voz para: ") + c.output;
    cableLink_.setVisible(!cable);
    // 3) fone
    const bool defaultOut = monitorBox_.getSelectedId() == 1;
    rows_[2].title = txt("3. Fone para se ouvir");
    rows_[2].ok = !defaultOut;
    rows_[2].detail = defaultOut ? txt("Está na saída padrão do Windows. Se for caixa de som, o microfone capta e dá microfonia: escolha seu FONE.")
                                 : txt("Os testes e o retorno da voz tocam só neste fone, nunca no Discord.");
    // 4) Discord
    rows_[3].title = txt("4. No Discord, OBS ou jogo");
    rows_[3].ok = true;
    rows_[3].detail = txt("Marque a opção abaixo e os programas que usam o microfone \"Padrão\" (Audacity, editores) já recebem a voz alterada. "
                          "No Discord, OBS ou jogo, escolha como microfone \"CABLE Output\" e deixe a Supressão de ruído em Nenhum.");

    if (recording_ && !s_.engine().testRecording()) {
        recording_ = false;
        AudioEngine::TestClip clip;
        if (s_.engine().takeTestClip(clip)) {
            s_.player().setClip(std::move(clip));
            const auto err = s_.player().play(true);
            testStatus_.setText(err.isEmpty() ? txt("Tocando sua voz alterada no fone. Se ouviu a voz diferente, está tudo certo.") : err,
                                juce::dontSendNotification);
            testStatus_.setColour(juce::Label::textColourId, err.isEmpty() ? ui::kGood : ui::kWarn);
        }
    }
    repaint();
}

void SetupGuide::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.drawText(txt("Vamos conferir se está tudo certo"), 20, 14, kW - 40, 28, juce::Justification::centredLeft);
    g.setColour(ui::kMuted);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(txt("Cada item abaixo é verificado ao vivo. Pode fechar e voltar depois em Configurações > Sobre e ajuda."),
               20, 42, kW - 40, 20, juce::Justification::centredLeft);
    for (int i = 0; i < 4; ++i) {
        const auto r = rowBounds_[i];
        ui::drawCard(g, r.toFloat());
        g.setColour(rows_[i].ok ? ui::kGood : ui::kWarn);
        g.fillEllipse(static_cast<float>(r.getX() + 14), static_cast<float>(r.getY() + 16), 14.0f, 14.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        g.drawText(rows_[i].title, r.getX() + 38, r.getY() + 10, r.getWidth() - 50, 22, juce::Justification::centredLeft);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawFittedText(rows_[i].detail, r.getX() + 38, r.getY() + 34, r.getWidth() - 52, 36, juce::Justification::topLeft, 2);
    }
    const auto r = rowBounds_[3];
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawText(txt("5. Teste"), 20, r.getBottom() + 14, 200, 22, juce::Justification::centredLeft);
}

void SetupGuide::resized() {
    auto r = getLocalBounds().reduced(20);
    r.removeFromTop(52);
    const int heights[4] = {112, 92, 112, 116};
    for (int i = 0; i < 4; ++i) {
        rowBounds_[i] = r.removeFromTop(heights[i]);
        r.removeFromTop(8);
    }
    // controles dentro dos cartões
    meter_.setBounds(rowBounds_[0].getX() + 38, rowBounds_[0].getY() + 74, rowBounds_[0].getWidth() - 56, 24);
    systemMic_.setBounds(rowBounds_[3].getX() + 38, rowBounds_[3].getBottom() - 34, rowBounds_[3].getWidth() - 56, 26);
    cableLink_.setBounds(rowBounds_[1].getX() + 38, rowBounds_[1].getY() + 62, 220, 24);
    monitorBox_.setBounds(rowBounds_[2].getX() + 38, rowBounds_[2].getY() + 74, rowBounds_[2].getWidth() - 56, 28);
    r.removeFromTop(28); // título do teste
    test_.setBounds(r.removeFromTop(34).removeFromLeft(320));
    r.removeFromTop(6);
    testStatus_.setBounds(r.removeFromTop(24));
    done_.setBounds(getLocalBounds().reduced(20).removeFromBottom(34).removeFromRight(140));
}
