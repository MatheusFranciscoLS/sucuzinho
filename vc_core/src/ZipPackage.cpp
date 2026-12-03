// Pacotes zip da biblioteca (exportar/importar pasta), com proteção contra zip-slip e zip-bomb.
//
// Conteúdo do pacote:  manifest.json | presets/<subpastas>/<nome>.vcpreset | icons/<hash>.(png|jpg)
#include <vc_core/PresetLibrary.h>

#include <miniz.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <map>
#include <regex>
#include <set>

namespace fs = std::filesystem;

namespace vc {

namespace {
constexpr std::size_t kMaxZipBytes = 50u * 1024 * 1024;
constexpr std::size_t kMaxTotalUncompressed = 50u * 1024 * 1024;
constexpr mz_uint kMaxEntries = 5000;
constexpr std::size_t kMaxIconBytes = 2u * 1024 * 1024;
constexpr const char* kPackageSchema = "voicechanger.package";

const char* imageExt(std::string_view d) {
    if (d.size() >= 8 && d.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0)
        return "png";
    if (d.size() >= 3 && static_cast<unsigned char>(d[0]) == 0xFF && static_cast<unsigned char>(d[1]) == 0xD8 &&
        static_cast<unsigned char>(d[2]) == 0xFF)
        return "jpg";
    return nullptr;
}

std::string lastSegment(std::string_view p) {
    const auto i = p.rfind('/');
    return std::string(i == std::string_view::npos ? p : p.substr(i + 1));
}

bool startsWith(std::string_view s, std::string_view prefix) { return s.compare(0, prefix.size(), prefix) == 0; }
} // namespace

std::string PresetLibrary::buildZip(std::string_view folder, std::string& error) const {
    const auto inFolder = [&](const PresetEntry& e) {
        return folder.empty() || e.folder == folder ||
               (e.folder.size() > folder.size() && startsWith(e.folder, folder) && e.folder[folder.size()] == '/');
    };

    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip, 0, 0)) {
        error = "Não foi possível criar o pacote zip.";
        return {};
    }
    const auto add = [&](const std::string& name, const std::string& data) {
        return mz_zip_writer_add_mem(&zip, name.c_str(), data.data(), data.size(), MZ_DEFAULT_LEVEL) != 0;
    };

    nlohmann::ordered_json manifest;
    manifest["schema"] = kPackageSchema;
    manifest["version"] = 1;
    manifest["folder"] = folder.empty() ? std::string("Biblioteca") : lastSegment(folder);
    manifest["created"] = nowIsoUtc();

    int count = 0;
    bool ok = true;
    std::set<std::string> icons;
    const std::string prefix = folder.empty() ? std::string() : std::string(folder) + "/";
    for (const auto& e : presets_) {
        if (!inFolder(e))
            continue;
        const auto data = readFile(abs(e.file), kMaxPresetBytes);
        if (!data)
            continue;
        const auto inner = (!prefix.empty() && startsWith(e.file, prefix)) ? e.file.substr(prefix.size()) : e.file;
        ok = ok && add("presets/" + inner, *data);
        ++count;
        if (e.preset.icon.rfind("file:", 0) == 0)
            icons.insert(e.preset.icon);
    }
    for (const auto& ref : icons) {
        const auto bytes = readIconBytes(ref);
        if (!bytes.empty())
            ok = ok && add(ref.substr(5), bytes); // "icons/<hash>.png"
    }
    manifest["presets"] = count;
    ok = ok && add("manifest.json", manifest.dump(2));

    void* buf = nullptr;
    std::size_t size = 0;
    std::string out;
    if (ok && mz_zip_writer_finalize_heap_archive(&zip, &buf, &size) && buf)
        out.assign(static_cast<const char*>(buf), size);
    else
        error = "Falha ao montar o pacote zip.";
    if (buf)
        mz_free(buf);
    mz_zip_writer_end(&zip);
    return out;
}

Status PresetLibrary::exportZip(std::string_view folder, const fs::path& zipFile) {
    if (auto st = checkFolderPath(folder, true); !st)
        return st;
    std::string error;
    const auto bytes = buildZip(folder, error);
    if (bytes.empty())
        return Status::fail(error);
    return writeFileAtomic(zipFile, bytes);
}

ImportReport PresetLibrary::importZip(const fs::path& zipFile, std::string_view targetFolder) {
    ImportReport rep;
    rep.status = checkFolderPath(targetFolder, false);
    if (!rep.status)
        return rep;
    const auto data = readFile(zipFile, kMaxZipBytes);
    if (!data) {
        rep.status = Status::fail("Não foi possível ler o arquivo zip (ou ele passa de 50 MB).");
        return rep;
    }
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, data->data(), data->size(), 0)) {
        rep.status = Status::fail("Esse arquivo não é um pacote zip válido.");
        return rep;
    }
    struct Guard {
        mz_zip_archive* z;
        ~Guard() { mz_zip_reader_end(z); }
    } guard{&zip};

    const mz_uint n = mz_zip_reader_get_num_files(&zip);
    if (n > kMaxEntries) {
        rep.status = Status::fail("O pacote tem arquivos demais (limite 5000).");
        return rep;
    }

    // 1ª passada: confere nomes e tamanhos declarados antes de extrair qualquer coisa.
    struct Item {
        mz_uint index;
        std::string name;
    };
    std::vector<Item> items;
    unsigned long long total = 0;
    for (mz_uint i = 0; i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip, i, &st))
            continue;
        if (st.m_is_directory)
            continue;
        const std::string name = st.m_filename;
        total += st.m_uncomp_size;
        if (total > kMaxTotalUncompressed) {
            rep.status = Status::fail("O pacote descompactado passa de 50 MB; foi recusado por segurança.");
            return rep;
        }
        if (!isSafeRelativePath(name)) {
            ++rep.skipped;
            rep.messages.push_back("Ignorado (caminho inseguro): " + name.substr(0, 80));
            continue;
        }
        items.push_back({i, name});
    }

    const auto extract = [&](const Item& it, std::size_t limit) -> std::optional<std::string> {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip, it.index, &st) || st.m_uncomp_size > limit)
            return std::nullopt;
        std::size_t size = 0;
        void* p = mz_zip_reader_extract_to_heap(&zip, it.index, &size, 0);
        if (!p)
            return std::nullopt;
        std::string s(static_cast<const char*>(p), size);
        mz_free(p);
        if (s.size() > limit)
            return std::nullopt;
        return s;
    };

    // pasta de destino: nome vindo do manifesto (ou do nome do zip)
    std::string pkgName = pathToUtf8(zipFile.stem());
    for (const auto& it : items)
        if (it.name == "manifest.json") {
            if (const auto m = extract(it, 64 * 1024)) {
                const auto j = nlohmann::json::parse(*m, nullptr, false);
                if (j.is_object() && j.value("schema", "") == kPackageSchema && j.contains("folder") &&
                    j["folder"].is_string())
                    pkgName = j["folder"].get<std::string>();
            }
        }
    pkgName = sanitizeName(pkgName);
    if (!isValidFolderName(pkgName))
        pkgName = "Importado";
    std::string destRoot;
    {
        const std::string base = targetFolder.empty() ? pkgName : std::string(targetFolder) + "/" + pkgName;
        std::error_code ec;
        destRoot = base;
        for (int k = 2; fs::exists(abs(destRoot), ec); ++k)
            destRoot = base + " (" + std::to_string(k) + ")";
    }
    rep.folder = destRoot;

    // ícones primeiro: o nome é refeito a partir do conteúdo (nunca confiamos no nome do zip)
    std::map<std::string, std::string> iconMap; // "icons/x.png" (zip) -> "file:icons/<hash>.png"
    for (const auto& it : items) {
        if (!startsWith(it.name, "icons/"))
            continue;
        const auto bytes = extract(it, kMaxIconBytes);
        const char* ext = bytes ? imageExt(*bytes) : nullptr;
        if (!ext) {
            ++rep.skipped;
            rep.messages.push_back("Ícone ignorado (não é PNG/JPEG ou é grande demais): " + it.name.substr(0, 80));
            continue;
        }
        const auto newName = contentHash(*bytes) + "." + ext;
        const auto dest = root_ / "icons" / pathFromUtf8(newName);
        std::error_code ec;
        if (!fs::exists(dest, ec))
            if (auto st = writeFileAtomic(dest, *bytes); !st) {
                rep.status = st;
                return rep;
            }
        iconMap[it.name] = "file:icons/" + newName;
        ++rep.icons;
    }

    std::set<std::string> usedIds;
    for (const auto& e : presets_)
        usedIds.insert(e.preset.id);

    for (const auto& it : items) {
        if (!startsWith(it.name, "presets/") || fs::path(pathFromUtf8(it.name)).extension() != ".vcpreset")
            continue;
        const auto text = extract(it, kMaxPresetBytes);
        if (!text) {
            ++rep.skipped;
            rep.messages.push_back("Preset ignorado (grande demais ou ilegível): " + it.name.substr(0, 80));
            continue;
        }
        auto parsed = parsePreset(*text);
        if (!parsed) {
            ++rep.skipped;
            rep.messages.push_back("Preset ignorado (" + it.name.substr(0, 60) + "): " + parsed.error);
            continue;
        }
        Preset p = std::move(*parsed.preset);
        if (usedIds.count(p.id))
            p.id = generateId();
        usedIds.insert(p.id);
        p.factory = false;
        if (p.icon.rfind("file:", 0) == 0) {
            const auto found = iconMap.find(p.icon.substr(5));
            p.icon = found != iconMap.end() ? found->second : std::string("builtin:mic");
        }
        if (auto st = validatePreset(p); !st) {
            ++rep.skipped;
            rep.messages.push_back("Preset ignorado: " + st.message);
            continue;
        }

        // subpastas do pacote -> subpastas na biblioteca (cada nível saneado)
        std::string folder = destRoot;
        const auto inner = it.name.substr(8); // depois de "presets/"
        const auto lastSlash = inner.rfind('/');
        if (lastSlash != std::string::npos) {
            std::size_t pos = 0;
            const auto dirs = inner.substr(0, lastSlash);
            while (pos <= dirs.size()) {
                const auto next = dirs.find('/', pos);
                auto seg = sanitizeName(dirs.substr(pos, next == std::string::npos ? std::string::npos : next - pos));
                if (!isValidFolderName(seg))
                    seg = "_" + seg;
                folder += "/" + seg;
                if (next == std::string::npos)
                    break;
                pos = next + 1;
            }
        }
        std::error_code ec;
        fs::create_directories(abs(folder), ec);
        if (auto st = writeNew(p, folder); !st) {
            rep.status = st;
            return rep;
        }
        ++rep.presets;
    }

    if (rep.presets == 0 && rep.icons == 0) {
        std::error_code ec;
        fs::remove(abs(destRoot), ec); // pasta vazia criada à toa (se existir)
        rep.status = Status::fail("O pacote não tem nenhum preset válido.");
        return rep;
    }
    rep.status = scan();
    return rep;
}

} // namespace vc
