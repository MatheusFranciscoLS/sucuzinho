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

void MainComponent::captureScreens(const juce::File& dir, std::function<void()> done) {
    dir.createDirectory();
    if (juce::JUCEApplicationBase::getCommandLineParameters().contains("--demo-gravador"))
        recorder_.loadDemoForSelfTest();
    struct Step {
        int page;
        int category; // -1 = não é Configurações
        juce::String name;
    };
    auto steps = std::make_shared<std::vector<Step>>();
    const char* pageNames[] = {"painel", "biblioteca", "editor", "gravador", "soundboard", "atalhos", "configuracoes"};
    for (int i = 0; i < 6; ++i)
        steps->push_back({i, -1, juce::String(i + 1).paddedLeft('0', 2) + "-" + pageNames[i]});
    const char* catNames[] = {"audio", "fone", "sistema", "presets", "sobre"};
    for (int c = 0; c < SettingsPage::categoryCount(); ++c)
        steps->push_back({6, c, "07-configuracoes-" + juce::String(catNames[c])});
    auto run = std::make_shared<std::function<void(size_t)>>();
    *run = [this, dir, steps, done, run](size_t k) {
        if (k >= steps->size()) {
            if (done)
                done();
            return;
        }
        const auto s = (*steps)[k];
        showPage(s.page);
        if (s.category >= 0)
            settings_.showCategoryForCapture(s.category);
        // Dá tempo das telas atualizarem (os timers de cada uma) antes de fotografar.
        juce::Timer::callAfterDelay(700, [this, dir, s, k, run] {
            auto img = createComponentSnapshot(getLocalBounds(), true, 1.0f);
            const auto file = dir.getChildFile(s.name + ".png");
            file.deleteFile();
            if (auto out = file.createOutputStream())
                juce::PNGImageFormat().writeImageToStream(img, *out);
            (*run)(k + 1);
        });
    };
    (*run)(0);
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
