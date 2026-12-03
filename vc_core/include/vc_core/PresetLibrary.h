#pragma once
// Biblioteca de presets em disco: pastas e subpastas ilimitadas, um arquivo .vcpreset (JSON) por preset.
// Tudo na thread de mensagens (não é para a thread de áudio). Caminhos internos: relativos à raiz, com '/', UTF-8.
//
// Pastas do sistema (começam com '.'): .lixeira (o que o usuário apaga), .backups (cópia de cada preset sobrescrito).
// icons/: imagens importadas, com nome = hash do conteúdo.
#include <vc_core/Preset.h>

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

namespace vc {

struct PresetEntry {
    Preset preset;
    std::string folder; // "Fábrica/Vozes"; "" = raiz
    std::string file;   // caminho relativo do arquivo
};

struct LibraryIssue {
    std::string path;
    std::string message;
};

struct SearchOptions {
    bool onlyFavorites = false;
    std::string category; // vazio = todas
};

struct ImportReport {
    Status status;
    int presets = 0, icons = 0, skipped = 0;
    std::string folder; // pasta criada na biblioteca
    std::vector<std::string> messages;
};

class PresetLibrary {
public:
    explicit PresetLibrary(std::filesystem::path root);

    const std::filesystem::path& root() const noexcept { return root_; }

    // Relê o disco. Arquivos ilegíveis viram "issues" (não são apagados nem derrubam nada).
    Status scan();
    const std::vector<PresetEntry>& presets() const noexcept { return presets_; }
    const std::vector<std::string>& folders() const noexcept { return folders_; }
    const std::vector<LibraryIssue>& issues() const noexcept { return issues_; }
    const PresetEntry* find(std::string_view id) const;

    // ---- pastas
    Status createFolder(std::string_view path);
    Status renameFolder(std::string_view path, std::string_view newName);
    Status moveFolder(std::string_view path, std::string_view newParent);
    Status deleteFolder(std::string_view path); // vai para a lixeira

    // ---- presets
    Status saveAsNew(Preset p, std::string_view folder, std::string* newId = nullptr);
    Status overwrite(Preset p); // guarda cópia do arquivo antigo em .backups (últimas 10)
    Status duplicate(std::string_view id, std::string* newId = nullptr);
    Status renamePreset(std::string_view id, std::string_view name);
    Status setFavorite(std::string_view id, bool favorite);
    Status movePreset(std::string_view id, std::string_view folder);
    Status deletePreset(std::string_view id); // vai para a lixeira

    std::vector<const PresetEntry*> search(std::string_view query, const SearchOptions& opt = {}) const;
    std::vector<std::string> categories() const;

    // ---- ícones
    Status importIcon(const std::filesystem::path& imageFile, std::string* iconRef); // PNG ou JPEG, até 2 MB
    std::optional<std::filesystem::path> iconPath(std::string_view iconRef) const;

    // ---- pacotes zip
    Status exportZip(std::string_view folder, const std::filesystem::path& zipFile);
    ImportReport importZip(const std::filesystem::path& zipFile, std::string_view targetFolder);

    // ---- presets de fábrica e backup
    // Pasta "Fábrica/<categoria>". `firstIndex` pula os primeiros da lista (usado ao atualizar: só instala os novos,
    // sem recriar os que o usuário apagou de propósito).
    Status installFactory(bool overwriteExisting, std::size_t firstIndex = 0);
    // Reescreve com os valores atuais de fábrica só os presets de fábrica listados que já existem na biblioteca
    // (mantém favorito e pasta; não recria os que o usuário apagou).
    Status refreshFactory(const std::vector<std::string>& ids);
    Status createBackup(const std::filesystem::path& backupDir, int keep); // zip da biblioteca inteira
    static bool hasRecentBackup(const std::filesystem::path& backupDir, std::chrono::hours within);

private:
    std::filesystem::path abs(std::string_view rel) const;
    Status checkFolderPath(std::string_view path, bool mustExist) const;
    std::string uniqueFileName(std::string_view folder, std::string_view baseName) const;
    Status writeNew(Preset& p, std::string_view folder);
    Status rewrite(const PresetEntry& e, Preset updated, bool keepBackup);
    void backupFile(const PresetEntry& e) const;
    Status moveToTrash(const std::filesystem::path& absPath);
    std::string buildZip(std::string_view folder, std::string& error) const;
    std::string readIconBytes(std::string_view iconRef) const;

    std::filesystem::path root_;
    std::vector<PresetEntry> presets_;
    std::vector<std::string> folders_;
    std::vector<LibraryIssue> issues_;
};

} // namespace vc
