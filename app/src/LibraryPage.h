#pragma once
// Biblioteca: pastas, busca, favoritos, categorias, ícones, mover/duplicar/renomear/apagar e pacotes zip.
#include "AppState.h"
#include "Ui.h"

class LibraryPage final : public juce::Component, private juce::ChangeListener {
public:
    explicit LibraryPage(AppState& state);
    ~LibraryPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { if (isVisible()) rebuild(); }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { rebuild(); }

    // listas
    struct PresetModel;
    struct FolderModel;
    void rebuild();
    void updateButtons();
    const vc::PresetEntry* selectedPreset() const;
    std::string selectedFolder() const; // "" = todos / raiz

    // ações
    void report(const juce::String& text, bool error);
    void afterLibraryChange() { s_.changed(); }
    void newFolder();
    void renameFolder();
    void moveFolder();
    void deleteFolder();
    void renamePreset();
    void movePreset();
    void deletePreset();
    void iconMenu();
    void exportZip();
    void importZip();
    juce::PopupMenu folderMenu(const std::string& exclude, int baseId) const;

    AppState& s_;
    std::unique_ptr<PresetModel> presetModel_;
    std::unique_ptr<FolderModel> folderModel_;
    juce::ListBox presetList_, folderList_;
    juce::TextEditor search_;
    juce::ToggleButton onlyFav_{txt("Só favoritos")};
    juce::ComboBox category_;
    juce::Label folderTitle_, presetTitle_, status_;
    juce::TextButton apply_{"Aplicar"}, favorite_{txt("★ Favorito")}, duplicate_{"Duplicar"}, rename_{"Renomear"},
        move_{txt("Mover...")}, icon_{txt("Ícone...")}, delete_{"Apagar"};
    juce::TextButton newFolder_{"Nova pasta"}, renameFolder_{"Renomear pasta"}, moveFolder_{"Mover pasta..."},
        deleteFolder_{"Apagar pasta"}, export_{"Exportar zip"}, import_{"Importar zip"};

    std::vector<const vc::PresetEntry*> rows_;
    std::vector<std::string> folderRows_; // "" = todos; senão caminho relativo
    std::string selectedId_;
    std::string folderFilter_;
    std::unique_ptr<juce::FileChooser> chooser_;
    bool rebuilding_ = false;
    juce::Rectangle<int> leftCard_, rightCard_;
};
