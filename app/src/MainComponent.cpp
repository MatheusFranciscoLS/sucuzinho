#include "MainComponent.h"

MainComponent::MainComponent() {
    const auto tabColour = ui::kBg;
    tabs_.setTabBarDepth(38);
    tabs_.setOutline(0);
    tabs_.addTab(txt("Painel"), tabColour, &dashboard_, false);
    tabs_.addTab("Biblioteca", tabColour, &library_, false);
    tabs_.addTab("Editor", tabColour, &editor_, false);
    tabs_.addTab("Gravador", tabColour, &recorder_, false);
    tabs_.addTab("Soundboard", tabColour, &soundboardPage_, false);
    tabs_.addTab(txt("Atalhos"), tabColour, &hotkeysPage_, false);
    tabs_.addTab(txt("Configurações"), tabColour, &settings_, false);
    addAndMakeVisible(tabs_);
    hotkeys_.onMarker = [this](int category, const juce::String& combo) { return recorder_.markerFromHotkey(category, combo); };
    setSize(1120, 760);
}

MainComponent::~MainComponent() { hotkeys_.onMarker = nullptr; }

void MainComponent::paint(juce::Graphics& g) { g.fillAll(ui::kBg); }

void MainComponent::resized() { tabs_.setBounds(getLocalBounds()); }
