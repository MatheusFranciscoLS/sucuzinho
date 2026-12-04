#pragma once
// Biblioteca (1.3): pastas à esquerda, lista de presets no meio (cartões ou compacta) e, à direita, os detalhes do
// preset escolhido com as ações. Busca, favoritos, categorias, ícones, mover/duplicar/renomear/apagar e pacotes zip.
#include "AppState.h"
#include "Ui.h"

#include <functional>

class LibraryPage final : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    explicit LibraryPage(AppState& state);
    ~LibraryPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { if (isVisible()) rebuild(); }

    std::function<void()> onEdit; // "Editar": aplica o preset e abre o Editor

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { rebuild(); }
    void timerCallback() override;
    void listen(bool reRecord); // ouvir o preset selecionado, sem aplicar

    // listas
    struct PresetModel;
    struct FolderModel;
    void rebuild();
    void updateButtons();
    void setCompactList(bool compact);
    const vc::PresetEntry* selectedPreset() const;
    std::string selectedFolder() const; // "" = todos / raiz
    void paintDetails(juce::Graphics&, juce::Rectangle<int> area, const vc::PresetEntry& e);

    // ações
    void report(const juce::String& text, bool error);
    void afterLibraryChange() { s_.changed(); }
    void newFolder();
    void folderActions();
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
    juce::TextButton compactView_{"Compacta"};
    juce::Label status_;
    juce::TextButton apply_{"Aplicar"}, listen_{txt("▶ Ouvir")}, favorite_{txt("☆ Favoritar")}, edit_{"Editar"},
        duplicate_{"Duplicar"}, rename_{"Renomear"}, move_{txt("Mover…")}, icon_{txt("Ícone…")}, delete_{"Apagar"};
    juce::TextButton newFolder_{"Nova pasta"}, folderMore_{txt("Pasta ▾")}, export_{"Exportar zip"}, import_{"Importar zip"};

    std::vector<const vc::PresetEntry*> rows_;
    std::vector<std::string> folderRows_; // "" = todos; senão caminho relativo
    std::string selectedId_;
    std::string folderFilter_;
    std::unique_ptr<juce::FileChooser> chooser_;
    bool rebuilding_ = false;
    bool recordingForListen_ = false;
    bool compactList_ = false;
    std::string pendingListenId_;
    juce::Rectangle<int> folderCard_, listCard_, detailCard_, detailText_;
};
