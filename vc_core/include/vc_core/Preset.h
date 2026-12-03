#pragma once
// Preset: o "retrato" da cadeia de efeitos (quais efeitos, ligados ou não, parâmetros e ordem) mais os dados de
// biblioteca (nome, categoria, ícone...). Gravado como JSON versionado.
#include <vc_core/Util.h>

#include <nlohmann/json_fwd.hpp>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace vc {

inline constexpr int kPresetSchemaVersion = 1;
inline constexpr const char* kPresetSchemaName = "voicechanger.preset";

struct EffectState {
    std::string effect; // id do efeito: "pitch", "echo"...
    bool enabled = false;
    std::vector<std::pair<std::string, float>> params; // id do parâmetro -> valor
};

struct Preset {
    std::string id;          // UUID v4
    std::string name;
    std::string description;
    std::string category;
    std::string icon = "builtin:mic"; // "builtin:<nome>" ou "file:icons/<hash>.png|jpg"
    std::string created, modified;    // ISO 8601 UTC
    bool favorite = false;
    bool factory = false;
    int version = kPresetSchemaVersion;
    std::vector<EffectState> effects; // a ORDEM do vetor é a ordem de processamento
};

// Limites (também protegem contra arquivos hostis na importação).
inline constexpr std::size_t kMaxPresetBytes = 256 * 1024;
inline constexpr int kMaxNameChars = 80, kMaxDescriptionChars = 500, kMaxCategoryChars = 40;

// ---- catálogo de efeitos e ícones conhecidos
struct ParamSchema {
    std::string id, name, unit;
    float min = 0, max = 1, def = 0;
    bool discrete = false;
};
struct EffectSchema {
    std::string id, name;
    int chainIndex = 0; // posição no enum EffectId do vc_dsp
    std::vector<ParamSchema> params;
};
const std::vector<EffectSchema>& effectCatalog();
const EffectSchema* findEffectSchema(std::string_view id);
const std::vector<std::string>& builtinIconIds();

// ---- migração: cada passo converte o JSON da versão `from` para `from + 1`.
struct MigrationStep {
    int from = 0;
    std::function<void(nlohmann::ordered_json&)> apply;
};
const std::vector<MigrationStep>& builtinMigrations(); // vazia: a v1 é a primeira versão

struct ParseResult {
    std::optional<Preset> preset;
    std::string error; // vazio se deu certo
    std::vector<std::string> warnings;
    explicit operator bool() const noexcept { return preset.has_value(); }
};

// Lê e valida um preset. Valores fora da faixa são limitados (com aviso); problemas estruturais viram erro.
// `currentVersion` só muda nos testes (exercita a cadeia de migração antes de existir uma v2 de verdade).
ParseResult parsePreset(std::string_view json, const std::vector<MigrationStep>& steps = builtinMigrations(),
                        int currentVersion = kPresetSchemaVersion);

// Valida e normaliza (aparar nomes, limitar valores, conferir efeitos/parâmetros/ícone). Usado ao ler e ao salvar.
Status validatePreset(Preset& p, std::vector<std::string>* warnings = nullptr);

std::string serializePreset(const Preset& p);

int utf8Length(std::string_view s); // caracteres (não bytes)

} // namespace vc
