#include "MainComponent.h"

MainComponent::MainComponent() {
    pages_ = {&dashboard_, &library_, &editor_, &recorder_, &soundboardPage_, &hotkeysPage_, &settings_};
    for (auto* p : pages_)
        addChildComponent(p);
    addAndMakeVisible(nav_);
    nav_.onSelect = [this](int i) { showPage(i); };
    library_.onEdit = [this] { showPage(2); }; // Editar na Biblioteca abre o Editor
    showPage(0);
    hotkeys_.onMarker = [this](int category, const juce::String& combo) { return recorder_.markerFromHotkey(category, combo); };
    setSize(1120 + SideNav::kWide, 760);
}

MainComponent::~MainComponent() {
    hotkeys_.onMarker = nullptr;
    nav_.onSelect = nullptr;
    library_.onEdit = nullptr;
}

void MainComponent::showPage(int index) {
    if (index < 0 || index >= static_cast<int>(pages_.size()))
        return;
    // Esconde a anterior antes de mostrar a nova: as telas atualizam ao ficar visíveis (como nas abas de antes).
    // Se a troca veio de um botão dentro da tela (ex.: Editar na Biblioteca), o foco não deve cair num item da barra.
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    const bool fromNav = focused != nullptr && nav_.isParentOf(focused);
    for (int i = 0; i < static_cast<int>(pages_.size()); ++i)
        if (i != index)
            pages_[static_cast<size_t>(i)]->setVisible(false);
    pages_[static_cast<size_t>(index)]->setVisible(true);
    nav_.setCurrent(index);
    if (!fromNav && focused != nullptr)
        juce::Component::unfocusAllComponents();
}

void MainComponent::paint(juce::Graphics& g) { g.fillAll(ui::kBg); }

void MainComponent::resized() {
    auto r = getLocalBounds();
    // Abaixo de 1240 px de largura a barra fica só com os ícones, para não apertar as telas.
    const bool compact = getWidth() < 1240;
    if (compact != nav_.compact())
        nav_.setCompact(compact);
    nav_.setBounds(r.removeFromLeft(compact ? SideNav::kNarrow : SideNav::kWide));
    for (auto* p : pages_)
        p->setBounds(r);
}
