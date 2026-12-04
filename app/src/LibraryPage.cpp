#include "LibraryPage.h"

namespace {
bool inside(const std::string& folder, const std::string& root) {
    return root.empty() || folder == root || (folder.size() > root.size() && folder.compare(0, root.size(), root) == 0 &&
                                              folder[root.size()] == '/');
}
std::string leaf(const std::string& p) { return p.substr(p.rfind('/') == std::string::npos ? 0 : p.rfind('/') + 1); }
int depth(const std::string& p) { return static_cast<int>(std::count(p.begin(), p.end(), '/')); }

juce::FontOptions monoFont(float size) { return juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain); }

using ui::drawChip;

void drawFolderGlyph(juce::Graphics& g, float x, float y, juce::Colour c) {
    juce::Path p;
    p.startNewSubPath(x, y + 12.0f);
    p.lineTo(x, y + 1.5f);
    p.lineTo(x + 5.5f, y + 1.5f);
    p.lineTo(x + 7.5f, y + 3.5f);
    p.lineTo(x + 15.0f, y + 3.5f);
    p.lineTo(x + 15.0f, y + 12.0f);
    p.closeSubPath();
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void drawStackGlyph(juce::Graphics& g, float x, float y, juce::Colour c) { // "todos os presets": três cartões
    g.setColour(c);
    for (int i = 0; i < 3; ++i)
        g.drawRoundedRectangle(x + static_cast<float>(i) * 1.5f, y + 1.0f + static_cast<float>(i) * 3.5f, 15.0f - static_cast<float>(i) * 3.0f,
                               4.0f, 1.5f, 1.3f);
}

juce::String shortDate(const std::string& iso) { // "2026-12-03T..." -> "03/12/2026"
    if (iso.size() < 10)
        return {};
    return AppState::fromUtf8(iso.substr(8, 2) + "/" + iso.substr(5, 2) + "/" + iso.substr(0, 4));
}
} // namespace

struct LibraryPage::PresetModel final : juce::ListBoxModel {
    explicit PresetModel(LibraryPage& p) : page(p) {}
    int getNumRows() override { return static_cast<int>(page.rows_.size()); }
    juce::String getNameForRow(int row) override {
        if (row < 0 || row >= getNumRows())
            return {};
        const auto& e = *page.rows_[static_cast<std::size_t>(row)];
        auto name = AppState::fromUtf8(e.preset.name);
        if (e.preset.id == page.s_.currentId())
            name += txt(", em uso");
        if (e.preset.favorite)
            name += ", favorito";
        return name;
    }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= getNumRows())
            return;
        const auto& e = *page.rows_[static_cast<std::size_t>(row)];
        const bool compact = page.compactList_;
        const bool inUse = e.preset.id == page.s_.currentId();
        const auto card = juce::Rectangle<float>(2.0f, 2.0f, static_cast<float>(w) - 4.0f, static_cast<float>(h) - 4.0f);
        g.setColour(selected ? ui::kAccent.withAlpha(0.13f) : ui::kRowB);
        g.fillRoundedRectangle(card, compact ? 6.0f : 9.0f);
        if (selected) {
            g.setColour(ui::kAccent.withAlpha(0.75f));
            g.drawRoundedRectangle(card.reduced(0.5f), compact ? 6.0f : 9.0f, 1.2f);
        }
        const float icon = compact ? 20.0f : 38.0f;
        ui::drawIcon(g, juce::Rectangle<float>(compact ? 10.0f : 12.0f, (static_cast<float>(h) - icon) / 2.0f, icon, icon), e.preset.icon,
                     page.s_.lib());

        // estrela (clique alterna o favorito)
        const int starW = 40;
        g.setColour(e.preset.favorite ? juce::Colour(0xffffc83d) : ui::kMuted.withAlpha(0.55f));
        g.setFont(juce::FontOptions(compact ? 17.0f : 20.0f));
        g.drawText(txt(e.preset.favorite ? "★" : "☆"), juce::Rectangle<int>(w - starW - 4, 0, starW, h), juce::Justification::centred);

        const float x = compact ? 40.0f : 62.0f;
        const float right = static_cast<float>(w - starW - 8);
        const juce::Font nameFont(juce::FontOptions(compact ? 13.5f : 14.5f, juce::Font::bold));
        const auto name = AppState::fromUtf8(e.preset.name);
        const float chipW = inUse ? juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)), txt("em uso")) + 24.0f
                                  : 0.0f;
        const float nameW = std::min(juce::GlyphArrangement::getStringWidth(nameFont, name) + 2.0f,
                                     (compact ? (right - x) * 0.55f : right - x) - chipW);
        const float nameY = compact ? 0.0f : 9.0f, nameH = compact ? static_cast<float>(h) : 22.0f;
        g.setColour(ui::kText);
        g.setFont(nameFont);
        g.drawText(name, juce::Rectangle<float>(x, nameY, nameW, nameH), juce::Justification::centredLeft, true);
        float after = x + nameW + 8.0f;
        if (inUse)
            after += drawChip(g, after, nameY + (nameH - 18.0f) / 2.0f, txt("em uso"), ui::kAccent, 18.0f) + 8.0f;

        juce::String sub = AppState::fromUtf8(e.preset.category);
        g.setColour(ui::kMuted);
        if (compact) {
            g.setFont(juce::FontOptions(13.0f));
            g.drawText(sub, juce::Rectangle<float>(after + 4.0f, 0.0f, std::max(0.0f, right - after - 4.0f), static_cast<float>(h)),
                       juce::Justification::centredLeft, true);
        } else {
            if (e.preset.description.size() > 0)
                sub += (sub.isEmpty() ? juce::String() : txt("  ·  ")) + AppState::fromUtf8(e.preset.description);
            g.setFont(juce::FontOptions(13.0f));
            g.drawText(sub, juce::Rectangle<float>(x, 31.0f, right - x, 20.0f), juce::Justification::centredLeft, true);
        }
    }
    void listBoxItemClicked(int row, const juce::MouseEvent& ev) override {
        if (row < 0 || row >= getNumRows())
            return;
        if (ev.x > page.presetList_.getVisibleRowWidth() - 46) { // estrela
            const auto& e = *page.rows_[static_cast<std::size_t>(row)];
            page.s_.lib().setFavorite(e.preset.id, !e.preset.favorite);
            page.afterLibraryChange();
        }
    }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override {
        if (row >= 0 && row < getNumRows())
            page.s_.apply(page.rows_[static_cast<std::size_t>(row)]->preset.id);
    }
    void returnKeyPressed(int row) override {
        if (row >= 0 && row < getNumRows())
            page.s_.apply(page.rows_[static_cast<std::size_t>(row)]->preset.id);
    }
    void selectedRowsChanged(int row) override {
        if (page.rebuilding_)
            return;
        page.selectedId_ = row >= 0 && row < getNumRows() ? page.rows_[static_cast<std::size_t>(row)]->preset.id : "";
        page.updateButtons();
    }
    LibraryPage& page;
};

struct LibraryPage::FolderModel final : juce::ListBoxModel {
    explicit FolderModel(LibraryPage& p) : page(p) {}
    int getNumRows() override { return static_cast<int>(page.folderRows_.size()); }
    juce::String getNameForRow(int row) override {
        if (row < 0 || row >= getNumRows())
            return {};
        const auto& f = page.folderRows_[static_cast<std::size_t>(row)];
        return f.empty() ? txt("Todos os presets") : "Pasta " + AppState::fromUtf8(f);
    }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= getNumRows())
            return;
        const auto& f = page.folderRows_[static_cast<std::size_t>(row)];
        if (selected) {
            g.setColour(ui::kAccent.withAlpha(0.13f));
            g.fillRoundedRectangle(juce::Rectangle<float>(2.0f, 1.0f, static_cast<float>(w) - 4.0f, static_cast<float>(h) - 2.0f), 6.0f);
        }
        int count = 0;
        for (const auto& e : page.s_.lib().presets())
            count += inside(e.folder, f);
        const auto colour = selected ? ui::kAccent : ui::kText;
        const int indent = 10 + (f.empty() ? 0 : depth(f) * 14);
        const float gy = (static_cast<float>(h) - 13.0f) / 2.0f;
        if (f.empty())
            drawStackGlyph(g, static_cast<float>(indent), gy, selected ? ui::kAccent : ui::kMuted);
        else
            drawFolderGlyph(g, static_cast<float>(indent), gy, selected ? ui::kAccent : ui::kMuted);
        const auto num = juce::String(count);
        g.setColour(selected ? ui::kAccent : ui::kMuted);
        g.setFont(monoFont(12.0f));
        g.drawText(num, juce::Rectangle<int>(w - 44, 0, 34, h), juce::Justification::centredRight, false);
        g.setColour(colour);
        g.setFont(juce::FontOptions(13.5f, selected ? juce::Font::bold : juce::Font::plain));
        const auto name = f.empty() ? txt("Todos os presets") : AppState::fromUtf8(leaf(f));
        g.drawText(name, juce::Rectangle<int>(indent + 24, 0, w - indent - 24 - 48, h), juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged(int row) override {
        if (page.rebuilding_)
            return;
        page.folderFilter_ = row >= 0 && row < getNumRows() ? page.folderRows_[static_cast<std::size_t>(row)] : "";
        page.rebuild();
    }
    LibraryPage& page;
};

LibraryPage::LibraryPage(AppState& state) : s_(state) {
    presetModel_ = std::make_unique<PresetModel>(*this);
    folderModel_ = std::make_unique<FolderModel>(*this);
    presetList_.setModel(presetModel_.get());
    folderList_.setModel(folderModel_.get());
    presetList_.setRowHeight(62);
    folderList_.setRowHeight(30);
    presetList_.setTitle("Presets");
    folderList_.setTitle("Pastas");
    for (auto* l : {&presetList_, &folderList_}) {
        l->setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        l->setOutlineThickness(0);
    }
    status_.setFont(juce::FontOptions(13.0f));
    search_.setTextToShowWhenEmpty(txt("Buscar por nome, descrição, categoria ou pasta…"), ui::kMuted);
    search_.setTitle("Buscar presets");
    search_.onTextChange = [this] { rebuild(); };
    onlyFav_.onClick = [this] { rebuild(); };
    category_.setTitle("Categoria");
    category_.onChange = [this] { if (!rebuilding_) rebuild(); };
    compactView_.setClickingTogglesState(true);
    compactView_.setColour(juce::TextButton::buttonOnColourId, ui::kAccent);
    compactView_.setColour(juce::TextButton::textColourOnId, ui::kOnAccent);
    compactView_.setTooltip(txt("Lista compacta: uma linha por preset, para ver mais de uma vez"));
    compactView_.onClick = [this] { setCompactList(compactView_.getToggleState()); };

    apply_.setColour(juce::TextButton::buttonColourId, ui::kAccent);
    apply_.setColour(juce::TextButton::textColourOffId, ui::kOnAccent);
    apply_.setTooltip(txt("Usa este preset agora (também: clique duplo ou Enter na lista)"));
    delete_.setColour(juce::TextButton::textColourOffId, ui::kDanger);
    edit_.setTooltip(txt("Aplica este preset e abre o Editor para mexer nos efeitos"));
    folderMore_.setTooltip(txt("Renomear, mover ou apagar a pasta selecionada"));
    export_.setTooltip(txt("Salva a pasta selecionada (ou a biblioteca toda) num pacote zip"));
    import_.setTooltip(txt("Traz presets de um pacote zip para uma pasta nova, sem sobrescrever os seus"));

    for (auto* c : std::initializer_list<juce::Component*>{&folderList_, &newFolder_, &folderMore_, &import_, &export_, &search_,
                                                           &onlyFav_, &category_, &compactView_, &presetList_, &status_, &apply_,
                                                           &listen_, &favorite_, &edit_, &duplicate_, &rename_, &move_, &icon_,
                                                           &delete_})
        addAndMakeVisible(*c);

    listen_.setTooltip(txt("Ouve este preset com a SUA voz, só no fone (não vai para o Discord/OBS e não troca a voz atual). "
                           "Na primeira vez grava 4 s do microfone; depois reaproveita. Clique com Shift para regravar."));
    listen_.onClick = [this] { listen(juce::ModifierKeys::currentModifiers.isShiftDown()); };
    apply_.onClick = [this] { if (auto* e = selectedPreset()) s_.apply(e->preset.id); };
    edit_.onClick = [this] {
        if (auto* e = selectedPreset())
            if (s_.apply(e->preset.id) && onEdit)
                onEdit();
    };
    favorite_.onClick = [this] {
        if (auto* e = selectedPreset()) {
            s_.lib().setFavorite(e->preset.id, !e->preset.favorite);
            afterLibraryChange();
        }
    };
    duplicate_.onClick = [this] {
        if (auto* e = selectedPreset()) {
            std::string id;
            const auto st = s_.lib().duplicate(e->preset.id, &id);
            if (st)
                selectedId_ = id;
            report(st ? txt("Preset duplicado.") : AppState::fromUtf8(st.message), !st);
            afterLibraryChange();
        }
    };
    rename_.onClick = [this] { renamePreset(); };
    move_.onClick = [this] { movePreset(); };
    icon_.onClick = [this] { iconMenu(); };
    delete_.onClick = [this] { deletePreset(); };
    newFolder_.onClick = [this] { newFolder(); };
    folderMore_.onClick = [this] { folderActions(); };
    export_.onClick = [this] { exportZip(); };
    import_.onClick = [this] { importZip(); };

    s_.addChangeListener(this);
    rebuild();
}

LibraryPage::~LibraryPage() {
    stopTimer();
    s_.removeChangeListener(this);
    presetList_.setModel(nullptr);
    folderList_.setModel(nullptr);
}

const vc::PresetEntry* LibraryPage::selectedPreset() const {
    return selectedId_.empty() ? nullptr : s_.lib().find(selectedId_);
}
std::string LibraryPage::selectedFolder() const { return folderFilter_; }

void LibraryPage::report(const juce::String& text, bool error) {
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, error ? ui::kWarn : ui::kGood);
}

void LibraryPage::setCompactList(bool compact) {
    compactList_ = compact;
    compactView_.setToggleState(compact, juce::dontSendNotification);
    presetList_.setRowHeight(compact ? 34 : 62);
    presetList_.repaint();
}

void LibraryPage::rebuild() {
    const juce::ScopedValueSetter<bool> guard(rebuilding_, true);
    // pastas
    folderRows_.assign(1, "");
    for (const auto& f : s_.lib().folders())
        folderRows_.push_back(f);
    if (std::find(folderRows_.begin(), folderRows_.end(), folderFilter_) == folderRows_.end())
        folderFilter_.clear();
    folderList_.updateContent();
    folderList_.selectRow(static_cast<int>(std::find(folderRows_.begin(), folderRows_.end(), folderFilter_) -
                                           folderRows_.begin()),
                          false, true);

    // categorias
    const auto prevCat = category_.getSelectedId() > 1 ? category_.getText() : juce::String();
    category_.clear(juce::dontSendNotification);
    category_.addItem(txt("Todas as categorias"), 1);
    int id = 2;
    for (const auto& c : s_.lib().categories())
        category_.addItem(AppState::fromUtf8(c), id++);
    category_.setSelectedId(1, juce::dontSendNotification);
    for (int i = 2; i < id; ++i)
        if (category_.getItemText(i - 1) == prevCat && prevCat.isNotEmpty())
            category_.setSelectedId(i, juce::dontSendNotification);

    // presets
    vc::SearchOptions opt;
    opt.onlyFavorites = onlyFav_.getToggleState();
    if (category_.getSelectedId() > 1)
        opt.category = AppState::toUtf8(category_.getText());
    rows_.clear();
    for (const auto* e : s_.lib().search(AppState::toUtf8(search_.getText()), opt))
        if (inside(e->folder, folderFilter_))
            rows_.push_back(e);
    presetList_.updateContent();
    int sel = -1;
    for (std::size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i]->preset.id == selectedId_)
            sel = static_cast<int>(i);
    presetList_.selectRow(sel, false, true);
    if (sel < 0)
        selectedId_.clear();
    presetList_.repaint();
    repaint();
    if (!s_.lib().issues().empty())
        report(juce::String(s_.lib().issues().size()) + txt(" arquivo(s) de preset com problema foram ignorados (veja a pasta dos presets)."), true);
    updateButtons();
}

void LibraryPage::updateButtons() {
    const bool has = selectedPreset() != nullptr;
    for (auto* b : {&listen_, &apply_, &favorite_, &edit_, &duplicate_, &rename_, &move_, &icon_, &delete_})
        b->setEnabled(has);
    const auto* e = selectedPreset();
    favorite_.setButtonText(e && e->preset.favorite ? txt("★ Desfavoritar") : txt("☆ Favoritar"));
    folderMore_.setEnabled(!folderFilter_.empty());
    repaint();
}

juce::PopupMenu LibraryPage::folderMenu(const std::string& exclude, int baseId) const {
    juce::PopupMenu m;
    m.addItem(baseId, "(raiz da biblioteca)");
    int i = 1;
    for (const auto& f : s_.lib().folders()) {
        if (!exclude.empty() && inside(f, exclude))
            ++i; // pasta a mover e as filhas não são destino
        else
            m.addItem(baseId + i++, AppState::fromUtf8(f));
    }
    return m;
}

void LibraryPage::newFolder() {
    ui::askText(this, "Nova pasta",
                folderFilter_.empty() ? "Nome da pasta, na raiz da biblioteca:"
                                      : "Nome da subpasta, dentro de \"" + AppState::fromUtf8(leaf(folderFilter_)) + "\":",
                {}, [this](juce::String name) {
                    const auto path = folderFilter_.empty() ? AppState::toUtf8(name) : folderFilter_ + "/" + AppState::toUtf8(name);
                    const auto st = s_.lib().createFolder(path);
                    report(st ? txt("Pasta criada.") : AppState::fromUtf8(st.message), !st);
                    afterLibraryChange();
                });
}

void LibraryPage::folderActions() {
    if (folderFilter_.empty())
        return;
    juce::PopupMenu m;
    m.addItem(1, txt("Renomear pasta…"));
    m.addItem(2, txt("Mover pasta…"));
    m.addSeparator();
    m.addItem(3, txt("Apagar pasta…"));
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&folderMore_), [this](int r) {
        if (r == 1)
            renameFolder();
        else if (r == 2)
            moveFolder();
        else if (r == 3)
            deleteFolder();
    });
}

void LibraryPage::renameFolder() {
    const auto f = folderFilter_;
    ui::askText(this, "Renomear pasta", "Novo nome:", AppState::fromUtf8(leaf(f)), [this, f](juce::String name) {
        const auto st = s_.lib().renameFolder(f, AppState::toUtf8(name));
        if (st)
            folderFilter_ = (f.rfind('/') == std::string::npos ? "" : f.substr(0, f.rfind('/') + 1)) + AppState::toUtf8(name);
        report(st ? txt("Pasta renomeada.") : AppState::fromUtf8(st.message), !st);
        afterLibraryChange();
    });
}

void LibraryPage::moveFolder() {
    const auto f = folderFilter_;
    auto menu = folderMenu(f, 1000);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&folderMore_), [this, f](int r) {
        if (r < 1000)
            return;
        const auto& folders = s_.lib().folders();
        const std::string target = r == 1000 ? "" : folders[static_cast<std::size_t>(r - 1001)];
        const auto st = s_.lib().moveFolder(f, target);
        if (st)
            folderFilter_ = target.empty() ? leaf(f) : target + "/" + leaf(f);
        report(st ? txt("Pasta movida.") : AppState::fromUtf8(st.message), !st);
        afterLibraryChange();
    });
}

void LibraryPage::deleteFolder() {
    const auto f = folderFilter_;
    ui::confirm("Apagar pasta",
                "Apagar a pasta \"" + AppState::fromUtf8(f) + txt("\" e tudo que está dentro dela? "
                "Ela vai para a lixeira interna da biblioteca e não some de vez."),
                [this, f] {
                    const auto st = s_.lib().deleteFolder(f);
                    if (st)
                        folderFilter_.clear();
                    report(st ? txt("Pasta movida para a lixeira.") : AppState::fromUtf8(st.message), !st);
                    afterLibraryChange();
                });
}

void LibraryPage::renamePreset() {
    const auto* e = selectedPreset();
    if (!e)
        return;
    const auto id = e->preset.id;
    ui::askText(this, "Renomear preset", "Novo nome:", AppState::fromUtf8(e->preset.name), [this, id](juce::String name) {
        const auto st = s_.lib().renamePreset(id, AppState::toUtf8(name));
        report(st ? txt("Preset renomeado.") : AppState::fromUtf8(st.message), !st);
        afterLibraryChange();
    });
}

void LibraryPage::movePreset() {
    const auto* e = selectedPreset();
    if (!e)
        return;
    const auto id = e->preset.id;
    auto menu = folderMenu({}, 1000);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&move_), [this, id](int r) {
        if (r < 1000)
            return;
        const auto& folders = s_.lib().folders();
        const std::string target = r == 1000 ? "" : folders[static_cast<std::size_t>(r - 1001)];
        const auto st = s_.lib().movePreset(id, target);
        report(st ? txt("Preset movido.") : AppState::fromUtf8(st.message), !st);
        afterLibraryChange();
    });
}

void LibraryPage::deletePreset() {
    const auto* e = selectedPreset();
    if (!e)
        return;
    const auto id = e->preset.id;
    ui::confirm("Apagar preset", "Apagar \"" + AppState::fromUtf8(e->preset.name) +
                                     txt("\"? Ele vai para a lixeira interna da biblioteca."),
                [this, id] {
                    const auto st = s_.lib().deletePreset(id);
                    if (st)
                        selectedId_.clear();
                    report(st ? txt("Preset movido para a lixeira.") : AppState::fromUtf8(st.message), !st);
                    afterLibraryChange();
                });
}

void LibraryPage::iconMenu() {
    const auto* e = selectedPreset();
    if (!e)
        return;
    const auto id = e->preset.id;
    juce::PopupMenu menu, builtin;
    menu.addItem(1, txt("Escolher imagem PNG ou JPEG…"));
    const auto& ids = vc::builtinIconIds();
    for (std::size_t i = 0; i < ids.size(); ++i)
        builtin.addItem(static_cast<int>(100 + i), AppState::fromUtf8(ids[i]));
    menu.addSubMenu(txt("Ícones internos"), builtin);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&icon_), [this, id](int r) {
        if (r >= 100) {
            const auto st = s_.setIcon(id, "builtin:" + vc::builtinIconIds()[static_cast<std::size_t>(r - 100)]);
            report(st ? txt("Ícone alterado.") : AppState::fromUtf8(st.message), !st);
        } else if (r == 1) {
            chooser_ = std::make_unique<juce::FileChooser>(txt("Escolha uma imagem"), juce::File(), "*.png;*.jpg;*.jpeg");
            chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, id](const juce::FileChooser& fc) {
                                      const auto file = fc.getResult();
                                      if (file == juce::File())
                                          return;
                                      std::string ref;
                                      auto st = s_.lib().importIcon(AppState::toPath(file), &ref);
                                      if (st)
                                          st = s_.setIcon(id, ref);
                                      report(st ? txt("Ícone importado.") : AppState::fromUtf8(st.message), !st);
                                  });
        }
    });
}

void LibraryPage::exportZip() {
    const auto folder = folderFilter_;
    const auto suggested = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                               .getChildFile((folder.empty() ? juce::String("Biblioteca Sucuzinho") : AppState::fromUtf8(leaf(folder))) + ".zip");
    chooser_ = std::make_unique<juce::FileChooser>(txt("Exportar pacote zip"), suggested, "*.zip");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                              juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, folder](const juce::FileChooser& fc) {
                              auto file = fc.getResult();
                              if (file == juce::File())
                                  return;
                              file = file.withFileExtension("zip");
                              const auto st = s_.lib().exportZip(folder, AppState::toPath(file));
                              report(st ? "Exportado: " + file.getFullPathName() : AppState::fromUtf8(st.message), !st);
                          });
}

void LibraryPage::importZip() {
    const auto target = folderFilter_;
    chooser_ = std::make_unique<juce::FileChooser>(txt("Importar pacote zip"), juce::File(), "*.zip");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, target](const juce::FileChooser& fc) {
                              const auto file = fc.getResult();
                              if (file == juce::File())
                                  return;
                              const auto rep = s_.lib().importZip(AppState::toPath(file), target);
                              if (!rep.status) {
                                  report(AppState::fromUtf8(rep.status.message), true);
                                  return;
                              }
                              juce::String msg = juce::String(rep.presets) + " preset(s) e " + juce::String(rep.icons) +
                                                 txt(" ícone(s) importados para \"") + AppState::fromUtf8(rep.folder) + "\".";
                              if (rep.skipped > 0)
                                  msg += "\n" + juce::String(rep.skipped) + " item(ns) ignorado(s) por seguranca/erro:";
                              for (std::size_t i = 0; i < rep.messages.size() && i < 8; ++i)
                                  msg += "\n- " + AppState::fromUtf8(rep.messages[i]);
                              report(juce::String(rep.presets) + " preset(s) importado(s)" +
                                         (rep.skipped ? ", " + juce::String(rep.skipped) + " ignorado(s)" : juce::String()),
                                     rep.skipped > 0);
                              ui::showMessage("Importar pacote", msg, rep.skipped > 0);
                              afterLibraryChange();
                          });
}

void LibraryPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (const auto& c : {folderCard_, listCard_, detailCard_})
        ui::drawCard(g, c.toFloat());
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold).withKerningFactor(0.08f));
    g.setColour(ui::kMuted);
    const auto caption = [&g](const juce::Rectangle<int>& card, const juce::String& text) {
        g.drawText(text, card.getX() + 16, card.getY() + 14, card.getWidth() - 32, 16, juce::Justification::centredLeft, false);
    };
    caption(folderCard_, txt("PASTAS"));
    caption(listCard_, txt("PRESETS  ·  ") + juce::String(rows_.size()));
    caption(detailCard_, txt("DETALHES"));
    if (rows_.empty()) { // lista vazia: diz o porquê em vez de deixar o cartão em branco
        const bool filtered = search_.getText().isNotEmpty() || onlyFav_.getToggleState() || category_.getSelectedId() > 1;
        g.setFont(juce::FontOptions(13.5f));
        g.drawFittedText(filtered                ? txt("Nenhum preset com esses filtros. Limpe a busca ou escolha outra categoria.")
                         : folderFilter_.empty() ? txt("A biblioteca está vazia. Importe um pacote zip ou restaure os presets de fábrica em Configurações.")
                                                 : txt("Esta pasta está vazia. Use Mover… num preset para trazê-lo para cá."),
                         presetList_.getBounds().reduced(24, 0).withHeight(60).translated(0, 40), juce::Justification::centred, 3);
    }

    if (const auto* e = selectedPreset()) {
        paintDetails(g, detailText_, *e);
    } else {
        auto box = detailText_.withTrimmedTop(70).removeFromTop(210).reduced(10, 0);
        const auto ring = box.removeFromTop(64).withSizeKeepingCentre(56, 56).toFloat();
        g.setColour(ui::kAccent.withAlpha(0.10f));
        g.fillEllipse(ring);
        g.setColour(ui::kAccent.withAlpha(0.55f));
        g.drawEllipse(ring.reduced(0.75f), 1.5f);
        g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
        g.drawText(txt("♪"), ring.toNearestInt(), juce::Justification::centred, false);
        box.removeFromTop(12);
        g.setColour(ui::kText);
        g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
        g.drawText(txt("Nenhum preset selecionado"), box.removeFromTop(24), juce::Justification::centred, false);
        box.removeFromTop(6);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.5f));
        g.drawFittedText(txt("Escolha um preset na lista para ver os efeitos e as ações. Clique duplo aplica na hora."), box,
                         juce::Justification::centredTop, 4);
    }
}

void LibraryPage::paintDetails(juce::Graphics& g, juce::Rectangle<int> area, const vc::PresetEntry& e) {
    auto r = area;
    // ícone grande com halo e nome ao lado
    auto top = r.removeFromTop(72);
    const auto ic = top.removeFromLeft(64).withSizeKeepingCentre(60, 60).toFloat();
    g.setColour(ui::kAccent.withAlpha(0.10f));
    g.fillRoundedRectangle(ic.expanded(5.0f), 16.0f);
    ui::drawIcon(g, ic, e.preset.icon, s_.lib());
    top.removeFromLeft(14);
    g.setColour(ui::kText);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawFittedText(AppState::fromUtf8(e.preset.name), top.removeFromTop(48), juce::Justification::bottomLeft, 2, 0.85f);
    if (!e.preset.category.empty())
        drawChip(g, static_cast<float>(top.getX()), static_cast<float>(top.getY() + 3), AppState::fromUtf8(e.preset.category), ui::kOrange);
    r.removeFromTop(14);

    // selos
    float x = static_cast<float>(r.getX());
    const float y = static_cast<float>(r.getY());
    if (e.preset.id == s_.currentId())
        x += drawChip(g, x, y, txt("Em uso"), ui::kAccent) + 6.0f;
    x += drawChip(g, x, y, e.preset.factory ? txt("Fábrica") : txt("Seu preset"), e.preset.factory ? ui::kMuted : ui::kPink) + 6.0f;
    if (e.preset.favorite)
        drawChip(g, x, y, txt("★ Favorito"), juce::Colour(0xffffc83d));
    r.removeFromTop(30);

    g.setColour(ui::kMuted);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(txt("Pasta: ") + (e.folder.empty() ? txt("raiz da biblioteca") : AppState::fromUtf8(e.folder)), r.removeFromTop(20),
               juce::Justification::centredLeft, true);
    r.removeFromTop(8);

    // rodapé do painel: data
    const auto date = shortDate(e.preset.modified.empty() ? e.preset.created : e.preset.modified);
    auto foot = r.removeFromBottom(18);
    if (date.isNotEmpty()) {
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(txt("Alterado em ") + date, foot, juce::Justification::centredLeft, false);
    }
    r.removeFromBottom(6);

    // efeitos ligados, em etiquetas que quebram linha (de baixo para cima no espaço que sobrar)
    std::vector<juce::String> fx;
    for (const auto& st : e.preset.effects)
        if (st.enabled)
            if (const auto* sc = vc::findEffectSchema(st.effect))
                fx.push_back(AppState::fromUtf8(sc->name));
    const juce::Font chipFont(juce::FontOptions(11.5f, juce::Font::bold));
    int lines = 1;
    {
        float lx = 0.0f;
        for (const auto& t : fx) {
            const float w = juce::GlyphArrangement::getStringWidth(chipFont, t) + 16.0f;
            if (lx > 0.0f && lx + w > static_cast<float>(r.getWidth())) {
                ++lines;
                lx = 0.0f;
            }
            lx += w + 6.0f;
        }
    }
    const int fxH = fx.empty() ? 20 : lines * 26;
    auto fxArea = r.removeFromBottom(fxH);
    auto fxCaption = r.removeFromBottom(22);
    r.removeFromBottom(8);
    g.setColour(ui::kMuted);
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold).withKerningFactor(0.08f));
    g.drawText(txt("EFEITOS LIGADOS  ·  ") + juce::String(static_cast<int>(fx.size())), fxCaption, juce::Justification::centredLeft, false);
    if (fx.empty()) {
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(txt("Nenhum: a voz passa sem efeito."), fxArea, juce::Justification::centredLeft, false);
    } else {
        float fxX = static_cast<float>(fxArea.getX()), fxY = static_cast<float>(fxArea.getY());
        for (const auto& t : fx) {
            const float w = juce::GlyphArrangement::getStringWidth(chipFont, t) + 16.0f;
            if (fxX > static_cast<float>(fxArea.getX()) && fxX + w > static_cast<float>(fxArea.getRight())) {
                fxX = static_cast<float>(fxArea.getX());
                fxY += 26.0f;
            }
            fxX += drawChip(g, fxX, fxY, t, ui::kAccent) + 6.0f;
        }
    }

    // descrição no espaço do meio
    if (!e.preset.description.empty() && r.getHeight() > 16) {
        g.setColour(ui::kText.withAlpha(0.9f));
        g.setFont(juce::FontOptions(13.5f));
        g.drawFittedText(AppState::fromUtf8(e.preset.description), r, juce::Justification::topLeft, std::max(1, r.getHeight() / 18), 1.0f);
    }
}

void LibraryPage::resized() {
    auto r = getLocalBounds().reduced(16);
    status_.setBounds(r.removeFromBottom(22));
    r.removeFromBottom(8);
    const bool roomy = r.getWidth() >= 1040;
    folderCard_ = r.removeFromLeft(roomy ? 232 : 204);
    r.removeFromLeft(12);
    detailCard_ = r.removeFromRight(roomy ? 312 : 272);
    r.removeFromRight(12);
    listCard_ = r;

    // pastas
    {
        auto in = folderCard_.reduced(10, 12);
        in.removeFromTop(28);
        auto buttons = in.removeFromBottom(30 * 2 + 6);
        in.removeFromBottom(10);
        folderList_.setBounds(in);
        auto b1 = buttons.removeFromTop(30);
        const int half = (b1.getWidth() - 6) / 2;
        newFolder_.setBounds(b1.removeFromLeft(half));
        folderMore_.setBounds(b1.withTrimmedLeft(6));
        buttons.removeFromTop(6);
        import_.setBounds(buttons.removeFromLeft(half));
        export_.setBounds(buttons.withTrimmedLeft(6));
    }

    // lista
    {
        auto in = listCard_.reduced(12);
        auto header = in.removeFromTop(28);
        compactView_.setBounds(header.removeFromRight(96).withSizeKeepingCentre(96, 26));
        auto filters = in.removeFromTop(32);
        if (in.getWidth() < 560) { // estreita: categoria sobe para o cabeçalho
            header.removeFromRight(8);
            const int cw = std::min(180, header.getWidth() - 110);
            category_.setBounds(header.removeFromRight(cw).withSizeKeepingCentre(cw, 26));
        } else {
            category_.setBounds(filters.removeFromRight(176));
            filters.removeFromRight(8);
        }
        onlyFav_.setBounds(filters.removeFromRight(128));
        filters.removeFromRight(8);
        search_.setBounds(filters);
        in.removeFromTop(10);
        presetList_.setBounds(in);
    }

    // detalhes e ações
    {
        auto in = detailCard_.reduced(16);
        in.removeFromTop(26);
        auto actions = in.removeFromBottom(38 + 8 + 30 * 4 + 6 * 3);
        in.removeFromBottom(14);
        detailText_ = in;
        apply_.setBounds(actions.removeFromTop(38));
        actions.removeFromTop(8);
        const int half = (actions.getWidth() - 6) / 2;
        for (auto [a, b] : {std::pair{&listen_, &favorite_}, std::pair{&edit_, &duplicate_}, std::pair{&rename_, &move_},
                            std::pair{&icon_, &delete_}}) {
            auto row = actions.removeFromTop(30);
            a->setBounds(row.removeFromLeft(half));
            b->setBounds(row.withTrimmedLeft(6));
            actions.removeFromTop(6);
        }
    }
}

void LibraryPage::listen(bool reRecord) {
    const auto* e = selectedPreset();
    if (!e)
        return;
    s_.player().stop();
    pendingListenId_ = e->preset.id;
    if (reRecord || !s_.player().hasClip()) {
        if (!s_.engine().startTestRecording(4.0)) {
            report(txt("O áudio não está passando: confira o microfone em Configurações para gravar a frase de teste."), true);
            pendingListenId_.clear();
            return;
        }
        recordingForListen_ = true;
        report(txt("Gravando 4 segundos: fale uma frase agora..."), false);
        startTimerHz(10);
        return;
    }
    timerCallback();
}

void LibraryPage::timerCallback() {
    if (recordingForListen_) {
        if (s_.engine().testRecording())
            return;
        recordingForListen_ = false;
        AudioEngine::TestClip clip;
        if (!s_.engine().takeTestClip(clip)) {
            stopTimer();
            report(txt("Não consegui gravar a frase de teste."), true);
            return;
        }
        s_.player().setClip(std::move(clip));
    }
    stopTimer();
    const auto* e = s_.lib().find(pendingListenId_);
    if (!e || !s_.player().hasClip())
        return;
    const auto& clip = s_.player().clip();
    const auto rendered = AppState::renderWithPreset(e->preset, clip.original, clip.sampleRate);
    const auto err = s_.player().playBuffer(rendered, clip.sampleRate);
    report(err.isEmpty() ? txt("Tocando no fone: ") + AppState::fromUtf8(e->preset.name) + txt("  (a voz atual não mudou)") : err,
           err.isNotEmpty());
}
