#include <vc_core/Preset.h>

#include <vc_dsp/EffectChain.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <regex>
#include <set>

namespace vc {

using json = nlohmann::ordered_json;

// ---------------------------------------------------------------- catálogo
const std::vector<EffectSchema>& effectCatalog() {
    static const std::vector<EffectSchema> catalog = [] {
        EffectChain chain;
        std::vector<EffectSchema> out;
        for (int id : EffectChain::defaultOrder()) {
            const auto& fx = chain.effect(id);
            EffectSchema e;
            e.id = fx.id();
            e.name = fx.name();
            e.chainIndex = id;
            for (int p = 0; p < fx.numParams(); ++p) {
                const auto& pi = fx.paramInfo(p);
                e.params.push_back({pi.id, pi.name, pi.unit, pi.min, pi.max, pi.def, !pi.smooth});
            }
            out.push_back(std::move(e));
        }
        return out;
    }();
    return catalog;
}

const EffectSchema* findEffectSchema(std::string_view id) {
    for (const auto& e : effectCatalog())
        if (e.id == id)
            return &e;
    return nullptr;
}

const std::vector<std::string>& builtinIconIds() {
    static const std::vector<std::string> ids = {
        "mic", "male", "female", "child", "robot", "alien", "monster", "giant", "cartoon", "synth", "narrator",
        "distortion", "radio", "megaphone", "phone", "echo", "reverb", "wave", "water", "space", "metal", "creature",
        "tape", "ghost", "star", "heart", "fire", "bolt", "music", "skull", "computer", "game", "clone", "wizard",
        "stadium", "whisper"};
    return ids;
}

const std::vector<MigrationStep>& builtinMigrations() {
    static const std::vector<MigrationStep> steps; // v1 é a primeira versão; passos futuros entram aqui
    return steps;
}

int utf8Length(std::string_view s) {
    int n = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80)
            ++n;
    return n;
}

namespace {
std::string trim(std::string_view s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a])))
        ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
        --b;
    return std::string(s.substr(a, b - a));
}

bool validUtf8(std::string_view s) {
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i]);
        const int len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (len == 0 || i + static_cast<std::size_t>(len) > s.size())
            return false;
        for (int k = 1; k < len; ++k)
            if ((static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]) & 0xC0) != 0x80)
                return false;
        i += static_cast<std::size_t>(len);
    }
    return true;
}

bool hasControlChars(std::string_view s) {
    return std::any_of(s.begin(), s.end(), [](unsigned char c) { return c < 0x20 && c != '\n'; });
}
} // namespace

// ---------------------------------------------------------------- validação
Status validatePreset(Preset& p, std::vector<std::string>* warnings) {
    const auto warn = [&](std::string m) {
        if (warnings)
            warnings->push_back(std::move(m));
    };

    p.name = trim(p.name);
    p.description = trim(p.description);
    p.category = trim(p.category);
    if (p.name.empty())
        return Status::fail("O preset precisa de um nome.");
    if (!validUtf8(p.name) || !validUtf8(p.description) || !validUtf8(p.category))
        return Status::fail("O texto do preset tem caracteres inválidos.");
    if (hasControlChars(p.name) || hasControlChars(p.category) || p.name.find('\n') != std::string::npos)
        return Status::fail("O nome do preset tem caracteres de controle.");
    if (utf8Length(p.name) > kMaxNameChars)
        return Status::fail("O nome do preset passa de 80 caracteres.");
    if (utf8Length(p.description) > kMaxDescriptionChars)
        return Status::fail("A descrição passa de 500 caracteres.");
    if (utf8Length(p.category) > kMaxCategoryChars)
        return Status::fail("A categoria passa de 40 caracteres.");

    static const std::regex idRe("^[0-9a-fA-F][0-9a-fA-F-]{7,63}$|^[a-z0-9][a-z0-9._-]{0,63}$");
    if (p.id.empty() || p.id.find("..") != std::string::npos || !std::regex_match(p.id, idRe))
        return Status::fail("O identificador (id) do preset é inválido.");

    if (p.icon.rfind("builtin:", 0) == 0) {
        const auto name = p.icon.substr(8);
        const auto& ids = builtinIconIds();
        if (std::find(ids.begin(), ids.end(), name) == ids.end()) {
            warn("Ícone desconhecido \"" + name + "\": usado o ícone padrão.");
            p.icon = "builtin:mic";
        }
    } else if (p.icon.rfind("file:", 0) == 0) {
        static const std::regex fileRe("^file:icons/[0-9a-f]{16}\\.(png|jpg)$");
        if (!std::regex_match(p.icon, fileRe))
            return Status::fail("O caminho do ícone é inválido (deve ser relativo à biblioteca, em icons/).");
    } else {
        return Status::fail("O ícone do preset é inválido.");
    }

    if (p.effects.size() > effectCatalog().size())
        return Status::fail("O preset tem efeitos demais.");
    std::set<std::string> seen;
    for (auto& e : p.effects) {
        const auto* schema = findEffectSchema(e.effect);
        if (schema == nullptr)
            return Status::fail("Efeito desconhecido no preset: \"" + e.effect + "\".");
        if (!seen.insert(e.effect).second)
            return Status::fail("O efeito \"" + e.effect + "\" aparece duas vezes.");
        std::set<std::string> seenParams;
        for (auto& [pid, value] : e.params) {
            const auto it = std::find_if(schema->params.begin(), schema->params.end(),
                                         [&](const ParamSchema& ps) { return ps.id == pid; });
            if (it == schema->params.end())
                return Status::fail("Parâmetro desconhecido: \"" + e.effect + "." + pid + "\".");
            if (!seenParams.insert(pid).second)
                return Status::fail("O parâmetro \"" + e.effect + "." + pid + "\" aparece duas vezes.");
            if (!std::isfinite(value))
                return Status::fail("Valor inválido em \"" + e.effect + "." + pid + "\".");
            const float clamped = std::clamp(value, it->min, it->max);
            if (clamped != value) {
                warn("Valor de \"" + e.effect + "." + pid + "\" fora da faixa foi limitado.");
                value = clamped;
            }
        }
    }
    p.version = kPresetSchemaVersion;
    return Status::success();
}

// ---------------------------------------------------------------- leitura
namespace {
ParseResult failure(std::string msg) {
    ParseResult r;
    r.error = std::move(msg);
    return r;
}

bool getString(const json& j, const char* key, std::string& out, std::string& err, bool required) {
    const auto it = j.find(key);
    if (it == j.end() || it->is_null()) {
        if (required)
            err = std::string("Falta o campo \"") + key + "\".";
        return !required;
    }
    if (!it->is_string()) {
        err = std::string("O campo \"") + key + "\" deveria ser texto.";
        return false;
    }
    out = it->get<std::string>();
    return true;
}

bool getBool(const json& j, const char* key, bool& out, std::string& err) {
    const auto it = j.find(key);
    if (it == j.end() || it->is_null())
        return true;
    if (!it->is_boolean()) {
        err = std::string("O campo \"") + key + "\" deveria ser verdadeiro/falso.";
        return false;
    }
    out = it->get<bool>();
    return true;
}
} // namespace

ParseResult parsePreset(std::string_view text, const std::vector<MigrationStep>& steps, int currentVersion) {
    if (text.size() > kMaxPresetBytes)
        return failure("O arquivo do preset é grande demais.");
    json j = json::parse(text.begin(), text.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object())
        return failure("O arquivo não é um preset válido (JSON ilegível).");

    if (!j.contains("schema") || !j["schema"].is_string() || j["schema"].get<std::string>() != kPresetSchemaName)
        return failure("O arquivo não é um preset do VoiceChanger.");
    if (!j.contains("version") || !j["version"].is_number_integer())
        return failure("O preset não informa a versão.");
    int version = j["version"].get<int>();
    if (version < 1)
        return failure("Versão de preset inválida.");
    if (version > currentVersion)
        return failure("Este preset foi criado por uma versão mais nova do VoiceChanger (versão " +
                       std::to_string(version) + "). Atualize o aplicativo.");
    while (version < currentVersion) {
        const auto it = std::find_if(steps.begin(), steps.end(), [&](const MigrationStep& s) { return s.from == version; });
        if (it == steps.end())
            return failure("Não há migração do preset da versão " + std::to_string(version) + ".");
        it->apply(j);
        ++version;
        j["version"] = version;
    }

    Preset p;
    std::string err;
    if (!getString(j, "id", p.id, err, true) || !getString(j, "name", p.name, err, true) ||
        !getString(j, "description", p.description, err, false) || !getString(j, "category", p.category, err, false) ||
        !getString(j, "created", p.created, err, false) || !getString(j, "modified", p.modified, err, false) ||
        !getBool(j, "favorite", p.favorite, err) || !getBool(j, "factory", p.factory, err))
        return failure(err);
    if (j.contains("icon") && !j["icon"].is_null()) {
        if (!j["icon"].is_string())
            return failure("O campo \"icon\" deveria ser texto.");
        p.icon = j["icon"].get<std::string>();
    }

    if (!j.contains("effects") || !j["effects"].is_array())
        return failure("Falta a lista de efeitos (\"effects\").");
    if (j["effects"].size() > effectCatalog().size())
        return failure("O preset tem efeitos demais.");
    for (const auto& je : j["effects"]) {
        if (!je.is_object() || !je.contains("effect") || !je["effect"].is_string())
            return failure("Um efeito do preset está mal formado.");
        EffectState e;
        e.effect = je["effect"].get<std::string>();
        if (!getBool(je, "enabled", e.enabled, err))
            return failure(err);
        if (je.contains("params")) {
            if (!je["params"].is_object())
                return failure("Os parâmetros de \"" + e.effect + "\" estão mal formados.");
            for (const auto& [k, v] : je["params"].items()) {
                if (!v.is_number())
                    return failure("O parâmetro \"" + e.effect + "." + k + "\" deveria ser um número.");
                e.params.emplace_back(k, static_cast<float>(v.get<double>()));
            }
        }
        p.effects.push_back(std::move(e));
    }

    ParseResult r;
    const auto st = validatePreset(p, &r.warnings);
    if (!st)
        return failure(st.message);
    r.preset = std::move(p);
    return r;
}

// ---------------------------------------------------------------- escrita
std::string serializePreset(const Preset& p) {
    json j;
    j["schema"] = kPresetSchemaName;
    j["version"] = kPresetSchemaVersion;
    j["id"] = p.id;
    j["name"] = p.name;
    j["description"] = p.description;
    j["category"] = p.category;
    j["icon"] = p.icon;
    j["favorite"] = p.favorite;
    j["factory"] = p.factory;
    j["created"] = p.created;
    j["modified"] = p.modified;
    json effects = json::array();
    for (const auto& e : p.effects) {
        json je;
        je["effect"] = e.effect;
        je["enabled"] = e.enabled;
        json params = json::object();
        for (const auto& [k, v] : e.params)
            params[k] = std::round(static_cast<double>(v) * 10000.0) / 10000.0;
        je["params"] = std::move(params);
        effects.push_back(std::move(je));
    }
    j["effects"] = std::move(effects);
    return j.dump(2) + "\n";
}

} // namespace vc
