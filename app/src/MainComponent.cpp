#include "MainComponent.h"

namespace {
void setupLabel(juce::Label& l, const juce::String& text, juce::Component& parent) {
    l.setText(text, juce::dontSendNotification);
    l.setFont(juce::FontOptions(14.0f));
    parent.addAndMakeVisible(l);
}
juce::String ms(int samples, double sr) { return sr > 0 ? juce::String(samples * 1000.0 / sr, 1) + " ms" : "-"; }
} // namespace

MainComponent::MainComponent() {
    title_.setText("VoiceChanger", juce::dontSendNotification);
    title_.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    addAndMakeVisible(title_);

    setupLabel(modeLabel_, "Modo do Windows", *this);
    setupLabel(inLabel_, "Microfone", *this);
    setupLabel(outLabel_, txt("Saída (cabo virtual)"), *this);
    setupLabel(rateLabel_, "Taxa de amostragem", *this);
    setupLabel(bufLabel_, "Buffer", *this);
    setupLabel(status_, {}, *this);
    setupLabel(latency_, {}, *this);
    setupLabel(load_, {}, *this);
    setupLabel(channels_, {}, *this);
    status_.setFont(juce::FontOptions(15.0f, juce::Font::bold));

    modeBox_.addItem("Normal (WASAPI compartilhado)", 1);
    modeBox_.addItem(txt("Baixa latência (WASAPI, se o driver suportar)"), 2);
    modeBox_.setSelectedId(engine_.choice().mode == kModeLowLatency ? 2 : 1, juce::dontSendNotification);

    for (auto* b : {&modeBox_, &inBox_, &outBox_, &rateBox_, &bufBox_}) {
        addAndMakeVisible(*b);
        b->onChange = [this] { if (!updating_) applyChoice(); };
    }
    effectsTitle_.setText(txt("Efeitos (liga/desliga e ajuste; a ordem vem do preset)"), juce::dontSendNotification);
    effectsTitle_.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    addAndMakeVisible(effectsTitle_);
    effectsView_.setViewedComponent(&effects_, false);
    effectsView_.setScrollBarsShown(true, false);
    addAndMakeVisible(effectsView_);
    addAndMakeVisible(presetBar_);
    addAndMakeVisible(inMeter_);
    addAndMakeVisible(outMeter_);

    engine_.onStateChanged = [this] { refreshFormatLists(); };
    refreshDeviceLists();
    refreshFormatLists();
    startTimerHz(30);
    setSize(1240, 660);
}

MainComponent::~MainComponent() {
    stopTimer();
    engine_.onStateChanged = nullptr;
}

void MainComponent::refreshDeviceLists() {
    const juce::ScopedValueSetter<bool> guard(updating_, true);
    const auto c = engine_.choice();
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
    fill(inBox_, engine_.inputNames(), c.input);
    fill(outBox_, engine_.outputNames(), c.output);
}

void MainComponent::refreshFormatLists() {
    const juce::ScopedValueSetter<bool> guard(updating_, true);
    const auto st = engine_.status();

    rateBox_.clear(juce::dontSendNotification);
    for (auto r : engine_.sampleRates())
        rateBox_.addItem(juce::String(r, 0) + " Hz", juce::roundToInt(r));
    rateBox_.setSelectedId(juce::roundToInt(st.sampleRate), juce::dontSendNotification);

    bufBox_.clear(juce::dontSendNotification);
    for (auto b : engine_.bufferSizes())
        bufBox_.addItem(juce::String(b) + " amostras (" + ms(b, st.sampleRate) + ")", b);
    bufBox_.setSelectedId(st.bufferSize, juce::dontSendNotification);

    rateBox_.setEnabled(st.running);
    bufBox_.setEnabled(st.running);
}

void MainComponent::applyChoice() {
    DeviceChoice c = engine_.choice();
    const juce::String mode = modeBox_.getSelectedId() == 2 ? kModeLowLatency : kModeShared;
    if (mode != c.mode) {
        // Modo novo: deixa o driver escolher taxa e buffer de novo.
        c.mode = mode;
        c.sampleRate = 0;
        c.bufferSize = 0;
        engine_.setChoice(c);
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
    engine_.setChoice(c);
    refreshDeviceLists();
}

void MainComponent::timerCallback() {
    inMeter_.update(engine_.inputMeter().read());
    outMeter_.update(engine_.outputMeter().read());

    if (++timerTicks_ % 8 != 0) // texto ~4x/s
        return;

    const auto st = engine_.status();
    if (st.running) {
        status_.setText("Ligado: " + engine_.choice().input + "  ->  " + engine_.choice().output,
                        juce::dontSendNotification);
        status_.setColour(juce::Label::textColourId, juce::Colour(0xff35c46a));
    } else {
        status_.setText(st.message.isNotEmpty() ? st.message : "Parado", juce::dontSendNotification);
        status_.setColour(juce::Label::textColourId, juce::Colours::orange);
    }

    const auto lm = engine_.loadMeter().read();
    load_.setText("Processamento: pior bloco " + juce::String(lm.maxProcessMs, 3) + txt(" ms, carga média ") +
                      juce::String(lm.avgLoad * 100.0, 1) + "% (pior " + juce::String(lm.maxLoad * 100.0, 1) + "%)",
                  juce::dontSendNotification);

    if (st.sampleRate > 0) {
        latency_.setText(txt("Latência: entrada ") + ms(st.inputLatency, st.sampleRate) + txt(" + saída ") +
                             ms(st.outputLatency, st.sampleRate) + " + efeitos " +
                             ms(st.effectsLatency, st.sampleRate) + " = " +
                             ms(st.inputLatency + st.outputLatency + st.effectsLatency, st.sampleRate) +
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

    // Lista de dispositivos pode ter mudado (plugou/desplugou): atualiza a cada ~2 s.
    if (timerTicks_ % 64 == 0 && !inBox_.isPopupActive() && !outBox_.isPopupActive())
        refreshDeviceLists();
}

void MainComponent::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff15181b)); }

void MainComponent::resized() {
    auto all = getLocalBounds().reduced(16);
    auto right = all.removeFromRight(480);
    all.removeFromRight(16);
    effectsTitle_.setBounds(right.removeFromTop(30));
    effectsView_.setBounds(right);
    effects_.setSize(right.getWidth() - effectsView_.getScrollBarThickness(), effects_.contentHeight());
    auto r = all;
    title_.setBounds(r.removeFromTop(36));
    presetBar_.setBounds(r.removeFromTop(54));
    r.removeFromTop(8);

    const auto row = [&](juce::Label& l, juce::ComboBox& b) {
        auto line = r.removeFromTop(28);
        l.setBounds(line.removeFromLeft(170));
        b.setBounds(line);
        r.removeFromTop(6);
    };
    row(modeLabel_, modeBox_);
    row(inLabel_, inBox_);
    row(outLabel_, outBox_);
    row(rateLabel_, rateBox_);
    row(bufLabel_, bufBox_);
    r.removeFromTop(8);
    status_.setBounds(r.removeFromTop(40)); // 2 linhas para mensagens de erro
    r.removeFromTop(8);
    inMeter_.setBounds(r.removeFromTop(22));
    r.removeFromTop(6);
    outMeter_.setBounds(r.removeFromTop(22));
    r.removeFromTop(12);
    load_.setBounds(r.removeFromTop(22));
    latency_.setBounds(r.removeFromTop(22));
    channels_.setBounds(r.removeFromTop(22));
}
