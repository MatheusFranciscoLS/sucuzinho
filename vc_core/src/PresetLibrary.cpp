#include <vc_core/FactoryPresets.h>
#include <vc_core/PresetLibrary.h>

#include <algorithm>
#include <fstream>
#include <regex>

namespace fs = std::filesystem;

namespace vc {

namespace {
constexpr const char* kExt = ".vcpreset";
constexpr int kKeepPerPresetBackups = 10;

std::vector<std::string> splitPath(std::string_view p) {
    std::vector<std::string> out;
    std::size_t pos = 0;
    while (pos <= p.size()) {
        const auto next = p.find('/', pos);
        out.emplace_back(p.substr(pos, next == std::string_view::npos ? std::string_view::npos : next - pos));
        if (next == std::string_view::npos)
            break;
        pos = next + 1;
    }
    return out;
}

std::string joinPath(std::string_view a, std::string_view b) {
    if (a.empty())
        return std::string(b);
    if (b.empty())
        return std::string(a);
    return std::string(a) + "/" + std::string(b);
}

bool isInside(std::string_view child, std::string_view parent) { // child == parent ou dentro de parent
    if (parent.empty())
        return true;
    return child == parent || (child.size() > parent.size() && child.compare(0, parent.size(), parent) == 0 &&
                               child[parent.size()] == '/');
}

std::string parentOf(std::string_view p) {
    const auto i = p.rfind('/');
    return i == std::string_view::npos ? std::string() : std::string(p.substr(0, i));
}
} // namespace

PresetLibrary::PresetLibrary(fs::path root) : root_(std::move(root)) {
    std::error_code ec;
    fs::create_directories(root_, ec);
}

fs::path PresetLibrary::abs(std::string_view rel) const { return rel.empty() ? root_ : root_ / pathFromUtf8(rel); }

const PresetEntry* PresetLibrary::find(std::string_view id) const {
    for (const auto& e : presets_)
        if (e.preset.id == id)
            return &e;
    return nullptr;
}

Status PresetLibrary::checkFolderPath(std::string_view path, bool mustExist) const {
    if (path.empty())
        return Status::success(); // raiz
    for (const auto& seg : splitPath(path))
        if (!isValidFolderName(seg))
            return Status::fail("Nome de pasta inválido: \"" + seg +
                                "\". Evite \\ / : * ? \" < > |, ponto no começo e o nome \"icons\".");
    std::error_code ec;
    if (mustExist && !fs::is_directory(abs(path), ec))
        return Status::fail("A pasta \"" + std::string(path) + "\" não existe.");
    return Status::success();
}

// ---------------------------------------------------------------- leitura do disco
Status PresetLibrary::scan() {
    presets_.clear();
    folders_.clear();
    issues_.clear();
    std::error_code ec;
    if (!fs::is_directory(root_, ec))
        return Status::fail("A pasta da biblioteca não existe.");

    fs::recursive_directory_iterator it(root_, fs::directory_options::skip_permission_denied, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        // lexically_relative: os caminhos do iterador já começam por root_; relative() resolveria links/redirecionamentos
        // (ex.: AppData virtualizado do Windows) e daria "../../..".
        const auto rel = pathToUtf8(it->path().lexically_relative(root_));
        const auto name = pathToUtf8(it->path().filename());
        if (it->is_directory(ec)) {
            if (name.front() == '.' || (rel == "icons")) {
                it.disable_recursion_pending();
                continue;
            }
            folders_.push_back(rel);
        } else if (it->is_regular_file(ec) && it->path().extension() == kExt) {
            const auto text = readFile(it->path(), kMaxPresetBytes);
            if (!text) {
                issues_.push_back({rel, "Arquivo ilegível ou grande demais."});
                continue;
            }
            auto r = parsePreset(*text);
            if (!r) {
                issues_.push_back({rel, r.error});
                continue;
            }
            if (find(r.preset->id)) {
                issues_.push_back({rel, "Outro preset já usa o mesmo identificador (id); este arquivo foi ignorado."});
                continue;
            }
            presets_.push_back({std::move(*r.preset), parentOf(rel), rel});
        }
    }
    std::sort(folders_.begin(), folders_.end(),
              [](const auto& a, const auto& b) { return foldForSearch(a) < foldForSearch(b); });
    std::sort(presets_.begin(), presets_.end(), [](const PresetEntry& a, const PresetEntry& b) {
        const auto fa = foldForSearch(a.preset.name), fb = foldForSearch(b.preset.name);
        return fa != fb ? fa < fb : a.preset.id < b.preset.id;
    });
    return Status::success();
}

// ---------------------------------------------------------------- lixeira
Status PresetLibrary::moveToTrash(const fs::path& absPath) {
    std::error_code ec;
    const auto rel = absPath.lexically_relative(root_);
    const auto dest = root_ / ".lixeira" / pathFromUtf8(compactStamp()) / rel;
    fs::create_directories(dest.parent_path(), ec);
    fs::rename(absPath, dest, ec);
    if (ec)
        return Status::fail("Não foi possível mover para a lixeira da biblioteca.");
    return Status::success();
}

// ---------------------------------------------------------------- pastas
Status PresetLibrary::createFolder(std::string_view path) {
    if (path.empty())
        return Status::fail("Informe o nome da pasta.");
    if (auto st = checkFolderPath(path, false); !st)
        return st;
    std::error_code ec;
    if (fs::exists(abs(path), ec))
        return Status::fail("Já existe uma pasta com esse nome.");
    fs::create_directories(abs(path), ec);
    if (ec)
        return Status::fail("Não foi possível criar a pasta.");
    return scan();
}

Status PresetLibrary::renameFolder(std::string_view path, std::string_view newName) {
    if (path.empty())
        return Status::fail("A raiz da biblioteca não pode ser renomeada.");
    if (auto st = checkFolderPath(path, true); !st)
        return st;
    if (!isValidFolderName(newName))
        return Status::fail("Nome de pasta inválido.");
    const auto target = joinPath(parentOf(path), newName);
    std::error_code ec;
    if (fs::exists(abs(target), ec))
        return Status::fail("Já existe uma pasta com esse nome.");
    fs::rename(abs(path), abs(target), ec);
    if (ec)
        return Status::fail("Não foi possível renomear a pasta.");
    return scan();
}

Status PresetLibrary::moveFolder(std::string_view path, std::string_view newParent) {
    if (path.empty())
        return Status::fail("A raiz da biblioteca não pode ser movida.");
    if (auto st = checkFolderPath(path, true); !st)
        return st;
    if (auto st = checkFolderPath(newParent, true); !st)
        return st;
    if (isInside(newParent, path))
        return Status::fail("Não é possível mover uma pasta para dentro dela mesma.");
    const auto name = splitPath(path).back();
    const auto target = joinPath(newParent, name);
    std::error_code ec;
    if (fs::exists(abs(target), ec))
        return Status::fail("O destino já tem uma pasta com esse nome.");
    fs::rename(abs(path), abs(target), ec);
    if (ec)
        return Status::fail("Não foi possível mover a pasta.");
    return scan();
}

Status PresetLibrary::deleteFolder(std::string_view path) {
    if (path.empty())
        return Status::fail("A raiz da biblioteca não pode ser apagada.");
    if (auto st = checkFolderPath(path, true); !st)
        return st;
    if (auto st = moveToTrash(abs(path)); !st)
        return st;
    return scan();
}

// ---------------------------------------------------------------- presets
std::string PresetLibrary::uniqueFileName(std::string_view folder, std::string_view baseName) const {
    const auto base = sanitizeName(baseName);
    std::error_code ec;
    for (int n = 1;; ++n) {
        const auto name = n == 1 ? base : base + " (" + std::to_string(n) + ")";
        if (!fs::exists(abs(folder) / pathFromUtf8(name + kExt), ec))
            return name + kExt;
    }
}

Status PresetLibrary::writeNew(Preset& p, std::string_view folder) {
    if (auto st = validatePreset(p); !st)
        return st;
    const auto file = uniqueFileName(folder, p.name);
    return writeFileAtomic(abs(folder) / pathFromUtf8(file), serializePreset(p));
}

Status PresetLibrary::saveAsNew(Preset p, std::string_view folder, std::string* newId) {
    if (auto st = checkFolderPath(folder, false); !st)
        return st;
    std::error_code ec;
    fs::create_directories(abs(folder), ec);
    p.id = generateId();
    p.created = p.modified = nowIsoUtc();
    p.factory = false;
    if (auto st = writeNew(p, folder); !st)
        return st;
    if (newId)
        *newId = p.id;
    return scan();
}

void PresetLibrary::backupFile(const PresetEntry& e) const {
    std::error_code ec;
    if (!isSafeRelativePath(e.preset.id))
        return;
    const auto dir = root_ / ".backups" / pathFromUtf8(e.preset.id);
    fs::create_directories(dir, ec);
    fs::copy_file(abs(e.file), dir / pathFromUtf8(compactStamp() + kExt), fs::copy_options::overwrite_existing, ec);
    std::vector<fs::path> files;
    for (const auto& f : fs::directory_iterator(dir, ec))
        if (f.is_regular_file(ec) && f.path().extension() == kExt)
            files.push_back(f.path());
    std::sort(files.begin(), files.end());
    while (static_cast<int>(files.size()) > kKeepPerPresetBackups) {
        fs::remove(files.front(), ec);
        files.erase(files.begin());
    }
}

Status PresetLibrary::rewrite(const PresetEntry& e, Preset updated, bool keepBackup) {
    updated.id = e.preset.id;
    updated.created = e.preset.created;
    updated.modified = nowIsoUtc();
    if (auto st = validatePreset(updated); !st)
        return st;
    if (keepBackup)
        backupFile(e);
    const auto wanted = sanitizeName(updated.name) + kExt;
    const auto currentName = pathToUtf8(abs(e.file).filename());
    std::error_code ec;
    if (wanted == currentName) {
        if (auto st = writeFileAtomic(abs(e.file), serializePreset(updated)); !st)
            return st;
    } else {
        const auto newFile = uniqueFileName(e.folder, updated.name);
        if (auto st = writeFileAtomic(abs(e.folder) / pathFromUtf8(newFile), serializePreset(updated)); !st)
            return st;
        fs::remove(abs(e.file), ec);
    }
    return Status::success();
}

Status PresetLibrary::overwrite(Preset p) {
    const auto* e = find(p.id);
    if (!e)
        return Status::fail("Esse preset não existe na biblioteca (use \"salvar como novo\").");
    p.factory = e->preset.factory;
    p.favorite = e->preset.favorite;
    if (auto st = rewrite(*e, std::move(p), true); !st)
        return st;
    return scan();
}

Status PresetLibrary::duplicate(std::string_view id, std::string* newId) {
    const auto* e = find(id);
    if (!e)
        return Status::fail("Preset não encontrado.");
    Preset p = e->preset;
    p.name = p.name.substr(0, 60) + " (cópia)";
    p.favorite = false;
    return saveAsNew(std::move(p), e->folder, newId);
}

Status PresetLibrary::renamePreset(std::string_view id, std::string_view name) {
    const auto* e = find(id);
    if (!e)
        return Status::fail("Preset não encontrado.");
    Preset p = e->preset;
    p.name = std::string(name);
    if (auto st = rewrite(*e, std::move(p), false); !st)
        return st;
    return scan();
}

Status PresetLibrary::setFavorite(std::string_view id, bool favorite) {
    const auto* e = find(id);
    if (!e)
        return Status::fail("Preset não encontrado.");
    Preset p = e->preset;
    p.favorite = favorite;
    if (auto st = rewrite(*e, std::move(p), false); !st)
        return st;
    return scan();
}

Status PresetLibrary::movePreset(std::string_view id, std::string_view folder) {
    const auto* e = find(id);
    if (!e)
        return Status::fail("Preset não encontrado.");
    if (auto st = checkFolderPath(folder, true); !st)
        return st;
    if (e->folder == folder)
        return Status::success();
    const auto file = uniqueFileName(folder, e->preset.name);
    std::error_code ec;
    fs::rename(abs(e->file), abs(folder) / pathFromUtf8(file), ec);
    if (ec)
        return Status::fail("Não foi possível mover o preset.");
    return scan();
}

Status PresetLibrary::deletePreset(std::string_view id) {
    const auto* e = find(id);
    if (!e)
        return Status::fail("Preset não encontrado.");
    if (auto st = moveToTrash(abs(e->file)); !st)
        return st;
    return scan();
}

// ---------------------------------------------------------------- busca
std::vector<const PresetEntry*> PresetLibrary::search(std::string_view query, const SearchOptions& opt) const {
    std::vector<std::string> tokens;
    {
        const auto folded = foldForSearch(query);
        std::size_t pos = 0;
        while (pos < folded.size()) {
            while (pos < folded.size() && folded[pos] == ' ')
                ++pos;
            const auto next = folded.find(' ', pos);
            if (pos < folded.size())
                tokens.push_back(folded.substr(pos, next == std::string::npos ? std::string::npos : next - pos));
            if (next == std::string::npos)
                break;
            pos = next + 1;
        }
    }
    std::vector<const PresetEntry*> out;
    for (const auto& e : presets_) {
        if (opt.onlyFavorites && !e.preset.favorite)
            continue;
        if (!opt.category.empty() && foldForSearch(e.preset.category) != foldForSearch(opt.category))
            continue;
        const auto hay = foldForSearch(e.preset.name + " " + e.preset.description + " " + e.preset.category + " " + e.folder);
        if (std::all_of(tokens.begin(), tokens.end(), [&](const auto& t) { return hay.find(t) != std::string::npos; }))
            out.push_back(&e);
    }
    return out;
}

std::vector<std::string> PresetLibrary::categories() const {
    std::vector<std::string> out;
    for (const auto& e : presets_)
        if (!e.preset.category.empty() && std::find(out.begin(), out.end(), e.preset.category) == out.end())
            out.push_back(e.preset.category);
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return foldForSearch(a) < foldForSearch(b); });
    return out;
}

// ---------------------------------------------------------------- ícones
namespace {
const char* imageExtension(std::string_view d) {
    if (d.size() >= 8 && d.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0)
        return "png";
    if (d.size() >= 3 && static_cast<unsigned char>(d[0]) == 0xFF && static_cast<unsigned char>(d[1]) == 0xD8 &&
        static_cast<unsigned char>(d[2]) == 0xFF)
        return "jpg";
    return nullptr;
}
} // namespace

Status PresetLibrary::importIcon(const fs::path& imageFile, std::string* iconRef) {
    const auto data = readFile(imageFile, 2 * 1024 * 1024);
    if (!data)
        return Status::fail("Não foi possível ler a imagem (ou ela passa de 2 MB).");
    const char* ext = imageExtension(*data);
    if (!ext)
        return Status::fail("A imagem precisa ser PNG ou JPEG.");
    const auto name = contentHash(*data) + "." + ext;
    const auto dest = root_ / "icons" / pathFromUtf8(name);
    std::error_code ec;
    if (!fs::exists(dest, ec))
        if (auto st = writeFileAtomic(dest, *data); !st)
            return st;
    if (iconRef)
        *iconRef = "file:icons/" + name;
    return Status::success();
}

std::optional<fs::path> PresetLibrary::iconPath(std::string_view iconRef) const {
    static const std::regex re("^file:icons/[0-9a-f]{16}\\.(png|jpg)$");
    const std::string s(iconRef);
    if (!std::regex_match(s, re))
        return std::nullopt;
    const auto p = root_ / pathFromUtf8(s.substr(5));
    std::error_code ec;
    if (!fs::is_regular_file(p, ec))
        return std::nullopt;
    return p;
}

std::string PresetLibrary::readIconBytes(std::string_view iconRef) const {
    const auto p = iconPath(iconRef);
    if (!p)
        return {};
    return readFile(*p, 2 * 1024 * 1024).value_or(std::string());
}

// ---------------------------------------------------------------- fábrica e backup
Status PresetLibrary::installFactory(bool overwriteExisting, std::size_t firstIndex) {
    if (auto st = scan(); !st)
        return st;
    const auto& all = factoryPresets();
    for (std::size_t i = firstIndex; i < all.size(); ++i) {
        auto p = all[i];
        const auto folder = "Fábrica/" + p.category;
        std::error_code ec;
        fs::create_directories(abs(folder), ec);
        if (const auto* e = find(p.id)) {
            if (!overwriteExisting)
                continue;
            Preset updated = p;
            updated.favorite = e->preset.favorite;
            if (auto st = rewrite(*e, std::move(updated), true); !st)
                return st;
        } else {
            p.created = p.modified = nowIsoUtc();
            if (auto st = writeNew(p, folder); !st)
                return st;
        }
    }
    return scan();
}

Status PresetLibrary::refreshFactory(const std::vector<std::string>& ids) {
    if (auto st = scan(); !st)
        return st;
    for (const auto& p : factoryPresets()) {
        if (std::find(ids.begin(), ids.end(), p.id) == ids.end())
            continue;
        if (const auto* e = find(p.id)) {
            Preset updated = p;
            updated.favorite = e->preset.favorite;
            if (auto st = rewrite(*e, std::move(updated), true); !st)
                return st;
        }
    }
    return scan();
}

Status PresetLibrary::createBackup(const fs::path& backupDir, int keep) {
    std::string error;
    const auto bytes = buildZip("", error);
    if (bytes.empty())
        return Status::fail(error);
    const auto file = backupDir / pathFromUtf8("biblioteca-" + compactStamp() + ".zip");
    if (auto st = writeFileAtomic(file, bytes); !st)
        return st;
    std::error_code ec;
    std::vector<fs::path> files;
    for (const auto& f : fs::directory_iterator(backupDir, ec))
        if (f.path().extension() == ".zip" && f.path().filename().string().rfind("biblioteca-", 0) == 0)
            files.push_back(f.path());
    std::sort(files.begin(), files.end());
    while (static_cast<int>(files.size()) > std::max(1, keep)) {
        fs::remove(files.front(), ec);
        files.erase(files.begin());
    }
    return Status::success();
}

bool PresetLibrary::hasRecentBackup(const fs::path& backupDir, std::chrono::hours within) {
    std::error_code ec;
    const auto now = fs::file_time_type::clock::now();
    for (const auto& f : fs::directory_iterator(backupDir, ec)) {
        const auto t = fs::last_write_time(f.path(), ec);
        if (!ec && f.path().extension() == ".zip" && now - t < within)
            return true;
    }
    return false;
}

} // namespace vc
