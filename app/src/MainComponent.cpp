#include "MainComponent.h"

MainComponent::MainComponent() {
    title_.setText("VoiceChanger", juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centred);
    title_.setFont(juce::FontOptions(28.0f, juce::Font::bold));
    addAndMakeVisible(title_);
    setSize(720, 480);
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void MainComponent::resized() { title_.setBounds(getLocalBounds()); }
