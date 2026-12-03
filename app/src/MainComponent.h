#pragma once
#include "AudioEngine.h"
#include "EffectsPanel.h"
#include "LevelMeterView.h"
#include "PresetBar.h"

#include <juce_gui_basics/juce_gui_basics.h>

class MainComponent final : public juce::Component, private juce::Timer {
public:
    MainComponent();
    ~MainComponent() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshDeviceLists();
    void refreshFormatLists();
    void applyChoice();

    AudioEngine engine_;

    juce::Label title_, modeLabel_, inLabel_, outLabel_, rateLabel_, bufLabel_;
    juce::ComboBox modeBox_, inBox_, outBox_, rateBox_, bufBox_;
    juce::Label status_, latency_, load_, channels_;
    LevelMeterView inMeter_{"Entrada"}, outMeter_{txt("Saída")};
    juce::Label effectsTitle_;
    EffectsPanel effects_{engine_.chain()};
    juce::Viewport effectsView_;
    PresetBar presetBar_{engine_.chain(), effects_};
    bool updating_ = false;
    int timerTicks_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
