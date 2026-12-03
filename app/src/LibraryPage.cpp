#include "LibraryPage.h"

namespace {
bool inside(const std::string& folder, const std::string& root) {
    return root.empty() || folder == root || (folder.size() > root.size() && folder.compare(0, root.size(), root) == 0 &&
                                              folder[root.size()] == '/');
}
std::string leaf(const std::string& p) { return p.substr(p.rfind('/') == std::string::npos ? 0 : p.rfind('/') + 1); }
int depth(const std::string& p) { return static_cast<int>(std::count(p.begin(), p.end(), '/')); }
} // namespace

struct LibraryPage::PresetModel final : juce::ListBoxModel {
    explicit PresetModel(LibraryPage& p) : page(p) {}
    int getNumRows() override { return static_cast<int>(page.rows_.size()); }
    juce::String getNameForRow(int row) override {
        return row >= 0 && row < getNumRows() ? AppState::fromUtf8(page.rows_[static_cast<std::size_t>(row)]->preset.name)
                                              : juce::String();
    }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= getNumRows())
            return;
        const auto& e = *page.rows_[static_cast<std::size_t>(row)];
        g.setColour(selected ? ui::kAccent.withAlpha(0.30f) : (row % 2 ? juce::Colour(0xff1d2125) : juce::Colour(0xff20252a)));
        g.fillRect(0, 0, w, h);
        ui::drawIcon(g, juce::Rectangle<float>(8.0f, 7.0f, static_cast<float>(h - 14), static_cast<float>(h - 14)),
                     e.preset.icon, page.s_.lib());
        auto r = juce::Rectangle<int>(h + 6, 4, w - h - 56, h - 8);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        juce::String title = AppState::fromUtf8(e.preset.name);
        if (e.preset.factory)
            title += txt("   · fábrica");
        if (e.preset.id == page.s_.currentId())
            title += txt("   · em uso");
        g.drawText(title, r.removeFromTop(22), juce::Justification::centredLeft, true);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        const auto where = e.folder.empty() ? juce::String("(raiz)") : AppState::fromUtf8(e.folder);
        g.drawText(where + "  —  " + AppState::fromUtf8(e.preset.description), r, juce::Justification::centredLeft, true);
        g.setColour(e.preset.favorite ? juce::Colour(0xffffc83d) : juce::Colour(0xff55606a));
        g.setFont(juce::FontOptions(22.0f));
        g.drawText(txt(e.preset.favorite ? "★" : "☆"), juce::Rectangle<int>(w - 44, 0, 36, h), juce::Justification::centred);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent& ev) override {
        if (row < 0 || row >= getNumRows())
            return;
        if (ev.x > page.presetList_.getWidth() - 56) { // estrela
            const auto& e = *page.rows_[static_cast<std::size_t>(row)];
            page.s_.lib().setFavorite(e.preset.id, !e.preset.favorite);
            page.afterLibraryChange();
        }
    }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override {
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
            g.setColour(ui::kAccent.withAlpha(0.30f));
            g.fillRect(0, 0, w, h);
        }
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(14.0f));
        int count = 0;
        for (const auto& e : page.s_.lib().presets())
            count += inside(e.folder, f);
        const int indent = 10 + (f.empty() ? 0 : (depth(f) + 1) * 14);
        const auto name = f.empty() ? txt("Todos os presets") : AppState::fromUtf8(leaf(f));
        g.drawText((f.empty() ? txt("") : txt("▸ ")) + name + "  (" + juce::String(count) + ")",
                   juce::Rectangle<int>(indent, 0, w - indent - 4, h), juce::Justification::centredLeft, true);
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
    presetList_.setRowHeight(52);
    folderList_.setRowHeight(28);
    for (auto* l : {&presetList_, &folderList_}) {
        l->setColour(juce::ListBox::backgroundColourId, ui::kCard);
        l->setColour(juce::ListBox::outlineColourId, ui::kLine);
        l->setOutlineThickness(1);
    }
    folderTitle_.setText("Pastas", juce::dontSendNotification);
    presetTitle_.setText("Presets", juce::dontSendNotification);
    for (auto* l : {&folderTitle_, &presetTitle_})
        l->setFont(juce::FontOptions(16.0f, juce::Font::bold));
    status_.setFont(juce::FontOptions(13.0f));
    search_.setTextToShowWhenEmpty(txt("Buscar por nome, descrição, categoria ou pasta..."), ui::kMuted);
    search_.onTextChange = [this] { rebuild(); };
    onlyFav_.onClick = [this] { rebuild(); };
    category_.onChange = [this] { if (!rebuilding_) rebuild(); };

    for (auto* c : std::initializer_list<juce::Component*>{&presetList_, &folderList_, &search_, &onlyFav_, &category_,
                                                           &folderTitle_, &presetTitle_, &status_, &listen_, &apply_, &favorite_,
                                                           &duplicate_, &rename_, &move_, &icon_, &delete_, &newFolder_,
                                                           &renameFolder_, &moveFolder_, &deleteFolder_, &export_,
                                                           &import_})
        addAndMakeVisible(*c);

    listen_.setTooltip(txt("Ouve este preset com a SUA voz, só no fone (não vai para o Discord/OBS e não troca a voz atual). "
                           "Na primeira vez grava 4 s do microfone; depois reaproveita. Clique com Shift para regravar."));
    listen_.onClick = [this] { listen(juce::ModifierKeys::currentModifiers.isShiftDown()); };
    apply_.onClick = [this] { if (auto* e = selectedPreset()) s_.apply(e->preset.id); };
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
    renameFolder_.onClick = [this] { renameFolder(); };
    moveFolder_.onClick = [this] { moveFolder(); };
    deleteFolder_.onClick = [this] { deleteFolder(); };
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
    presetTitle_.setText("Presets (" + juce::String(rows_.size()) + ")", juce::dontSendNotification);
    if (!s_.lib().issues().empty())
        report(juce::String(s_.lib().issues().size()) + txt(" arquivo(s) de preset com problema foram ignorados (veja a pasta dos presets)."), true);
    updateButtons();
}

void LibraryPage::updateButtons() {
    const bool has = selectedPreset() != nullptr;
    for (auto* b : {&listen_, &apply_, &favorite_, &duplicate_, &rename_, &move_, &icon_, &delete_})
        b->setEnabled(has);
    if (const auto* e = selectedPreset())
        favorite_.setButtonText(e->preset.favorite ? txt("★ Desfavoritar") : txt("☆ Favoritar"));
    const bool folder = !folderFilter_.empty();
    for (auto* b : {&renameFolder_, &moveFolder_, &deleteFolder_})
        b->setEnabled(folder);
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
                folderFilter_.empty() ? "Nome da pasta (na raiz da biblioteca):"
                                      : "Nome da subpasta (dentro de \"" + AppState::fromUtf8(leaf(folderFilter_)) + "\"):",
                {}, [this](juce::String name) {
                    const auto path = folderFilter_.empty() ? AppState::toUtf8(name) : folderFilter_ + "/" + AppState::toUtf8(name);
                    const auto st = s_.lib().createFolder(path);
                    report(st ? txt("Pasta criada.") : AppState::fromUtf8(st.message), !st);
                    afterLibraryChange();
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
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&moveFolder_), [this, f](int r) {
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
                "Ela vai para a lixeira interna da biblioteca (pasta .lixeira), não some de vez."),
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
                                     txt("\"? Ele vai para a lixeira interna da biblioteca (pasta .lixeira)."),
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
    menu.addItem(1, txt("Escolher imagem do computador (PNG ou JPEG)..."));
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
                               .getChildFile((folder.empty() ? juce::String("Biblioteca VoiceChanger") : AppState::fromUtf8(leaf(folder))) + ".zip");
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

void LibraryPage::paint(juce::Graphics& g) { g.fillAll(ui::kBg); }

void LibraryPage::resized() {
    auto r = getLocalBounds().reduced(14);
    auto left = r.removeFromLeft(250);
    r.removeFromLeft(12);

    folderTitle_.setBounds(left.removeFromTop(26));
    auto folderButtons = left.removeFromBottom(34 * 3 + 12);
    folderList_.setBounds(left);
    left = folderButtons;
    left.removeFromTop(6);
    auto b1 = left.removeFromTop(30);
    newFolder_.setBounds(b1.removeFromLeft(120));
    b1.removeFromLeft(6);
    renameFolder_.setBounds(b1);
    left.removeFromTop(4);
    auto b2 = left.removeFromTop(30);
    moveFolder_.setBounds(b2.removeFromLeft(120));
    b2.removeFromLeft(6);
    deleteFolder_.setBounds(b2);
    left.removeFromTop(4);
    auto b3 = left.removeFromTop(30);
    import_.setBounds(b3.removeFromLeft(120));
    b3.removeFromLeft(6);
    export_.setBounds(b3);

    auto top = r.removeFromTop(26);
    presetTitle_.setBounds(top.removeFromLeft(140));
    auto filters = r.removeFromTop(30);
    category_.setBounds(filters.removeFromRight(190));
    filters.removeFromRight(8);
    onlyFav_.setBounds(filters.removeFromRight(120));
    filters.removeFromRight(8);
    search_.setBounds(filters);
    r.removeFromTop(8);
    status_.setBounds(r.removeFromBottom(24));
    auto actions = r.removeFromBottom(32);
    r.removeFromBottom(8);
    presetList_.setBounds(r);
    const int w = (actions.getWidth() - 7 * 6) / 8;
    for (auto* b : {&listen_, &apply_, &favorite_, &duplicate_, &rename_, &move_, &icon_, &delete_}) {
        b->setBounds(actions.removeFromLeft(w));
        actions.removeFromLeft(6);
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
