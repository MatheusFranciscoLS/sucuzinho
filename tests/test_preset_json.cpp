#include <vc_core/Preset.h>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

using namespace vc;

namespace {
Preset sample() {
    Preset p;
    p.id = "11111111-2222-4333-8444-555555555555";
    p.name = "Teste";
    p.description = "Descricao";
    p.category = "Vozes";
    p.created = p.modified = "2026-12-02T10:00:00Z";
    p.effects.push_back({"pitch", true, {{"pitch", -3.0f}, {"formant", 2.5f}}});
    p.effects.push_back({"echo", false, {{"time", 300.0f}}});
    return p;
}
nlohmann::ordered_json asJson(const Preset& p) { return nlohmann::ordered_json::parse(serializePreset(p)); }
} // namespace

TEST_CASE("Preset: serializar e ler de volta mantem tudo") {
    auto p = sample();
    p.favorite = true;
    const auto r = parsePreset(serializePreset(p));
    REQUIRE(r);
    REQUIRE(r.error.empty());
    REQUIRE(r.warnings.empty());
    REQUIRE(r.preset->id == p.id);
    REQUIRE(r.preset->name == "Teste");
    REQUIRE(r.preset->favorite);
    REQUIRE(r.preset->effects.size() == 2);
    REQUIRE(r.preset->effects[0].effect == "pitch"); // ordem preservada
    REQUIRE(r.preset->effects[0].enabled);
    REQUIRE(r.preset->effects[0].params[1].first == "formant");
    REQUIRE(r.preset->effects[0].params[1].second == 2.5f);
    REQUIRE_FALSE(r.preset->effects[1].enabled);
}

TEST_CASE("Preset: acentos e emoji passam pelo JSON") {
    auto p = sample();
    p.name = "Voz \xC3\xA1gil \xE2\x80\x94 ca\xC3\xA7\xC3\xA3o";
    const auto r = parsePreset(serializePreset(p));
    REQUIRE(r);
    REQUIRE(r.preset->name == p.name);
}

TEST_CASE("Preset: lixo, JSON quebrado e schema errado sao recusados com mensagem") {
    REQUIRE_FALSE(parsePreset("isto nao e json"));
    REQUIRE_FALSE(parsePreset("[1,2,3]"));
    REQUIRE_FALSE(parsePreset("{}"));
    auto j = asJson(sample());
    j["schema"] = "outra.coisa";
    const auto r = parsePreset(j.dump());
    REQUIRE_FALSE(r);
    REQUIRE_FALSE(r.error.empty());
}

TEST_CASE("Preset: versao mais nova que o app e recusada") {
    auto j = asJson(sample());
    j["version"] = 99;
    const auto r = parsePreset(j.dump());
    REQUIRE_FALSE(r);
    REQUIRE(r.error.find("mais nova") != std::string::npos);
}

TEST_CASE("Preset: cadeia de migracao roda passo a passo (v1 -> v2 -> v3 simulada)") {
    auto j = asJson(sample());
    j["version"] = 1;
    j["titulo"] = j["name"];
    j.erase("name");
    std::vector<MigrationStep> steps;
    steps.push_back({1, [](nlohmann::ordered_json& d) {
                         d["name"] = d["titulo"];
                         d.erase("titulo");
                     }});
    steps.push_back({2, [](nlohmann::ordered_json& d) { d["description"] = "migrado"; }});
    const auto r = parsePreset(j.dump(), steps, 3);
    REQUIRE(r);
    REQUIRE(r.preset->name == "Teste");
    REQUIRE(r.preset->description == "migrado");
    REQUIRE(r.preset->version == kPresetSchemaVersion);

    // sem o passo 2 a migracao falha de forma clara
    steps.pop_back();
    REQUIRE_FALSE(parsePreset(j.dump(), steps, 3));
}

TEST_CASE("Preset: valor fora da faixa e limitado com aviso") {
    auto p = sample();
    p.effects[0].params[0].second = 40.0f; // pitch max 12
    p.effects[1].params[0].second = 5.0f;  // echo time min 20
    const auto r = parsePreset(serializePreset(p));
    REQUIRE(r);
    REQUIRE(r.warnings.size() == 2);
    REQUIRE(r.preset->effects[0].params[0].second == 12.0f);
    REQUIRE(r.preset->effects[1].params[0].second == 20.0f);
}

TEST_CASE("Preset: efeito ou parametro desconhecido, duplicado, texto no lugar de numero") {
    auto p = sample();
    p.effects.push_back({"naoexiste", true, {}});
    REQUIRE_FALSE(parsePreset(serializePreset(p)));

    p = sample();
    p.effects[0].params.emplace_back("inventado", 1.0f);
    REQUIRE_FALSE(parsePreset(serializePreset(p)));

    p = sample();
    p.effects.push_back({"pitch", true, {}});
    REQUIRE_FALSE(parsePreset(serializePreset(p)));

    auto j = asJson(sample());
    j["effects"][0]["params"]["pitch"] = "alto";
    REQUIRE_FALSE(parsePreset(j.dump()));
}

TEST_CASE("Preset: nome vazio, nome gigante e id invalido sao recusados") {
    auto p = sample();
    p.name = "   ";
    REQUIRE_FALSE(parsePreset(serializePreset(p)));
    p = sample();
    p.name = std::string(81, 'a');
    REQUIRE_FALSE(parsePreset(serializePreset(p)));
    p = sample();
    p.id = "../../etc/passwd";
    REQUIRE_FALSE(parsePreset(serializePreset(p)));
}

TEST_CASE("Preset: icones aceitos e caminhos inseguros recusados") {
    auto p = sample();
    p.icon = "builtin:robot";
    REQUIRE(parsePreset(serializePreset(p)));
    p.icon = "file:icons/0123456789abcdef.png";
    REQUIRE(parsePreset(serializePreset(p)));
    for (const char* bad : {"file:../segredo.png", "file:icons/../../x.png", "file:C:/x.png", "file:/etc/passwd",
                            "file:icons/ABC.png", "http://site/icone.png", "qualquer"}) {
        p.icon = bad;
        INFO(bad);
        REQUIRE_FALSE(parsePreset(serializePreset(p)));
    }
    p.icon = "builtin:naoexiste"; // so avisa e usa o padrao
    const auto r = parsePreset(serializePreset(p));
    REQUIRE(r);
    REQUIRE(r.preset->icon == "builtin:mic");
    REQUIRE_FALSE(r.warnings.empty());
}

TEST_CASE("Preset: arquivo grande demais e recusado") {
    REQUIRE_FALSE(parsePreset(std::string(kMaxPresetBytes + 1, ' ')));
}

TEST_CASE("Preset: catalogo cobre os 11 efeitos e seus parametros") {
    REQUIRE(effectCatalog().size() == 11);
    REQUIRE(findEffectSchema("pitch") != nullptr);
    REQUIRE(findEffectSchema("nada") == nullptr);
    const auto* echo = findEffectSchema("echo");
    REQUIRE(echo->params.size() == 4);
}

TEST_CASE("Preset: ids que viram nome de pasta nao podem ser '.', '..' nem conter '..'") {
    for (const char* bad : {".", "..", "...", "a..b", ".oculto", "a/b", "a\b", "-abc"}) {
        auto p = sample();
        p.id = bad;
        INFO(bad);
        REQUIRE_FALSE(parsePreset(serializePreset(p)));
    }
    auto p = sample();
    p.id = "factory.voz.masculina-grave";
    REQUIRE(parsePreset(serializePreset(p)));
    p.id = "working-state";
    REQUIRE(parsePreset(serializePreset(p)));
}
