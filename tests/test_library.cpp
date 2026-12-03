#include <vc_core/FactoryPresets.h>
#include <vc_core/PresetLibrary.h>

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <thread>

namespace fs = std::filesystem;
using namespace vc;

namespace {
struct TempDir {
    fs::path path;
    TempDir() {
        path = fs::temp_directory_path() / ("vc_test_" + generateId());
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

Preset make(const std::string& name, const std::string& cat = "Vozes") {
    Preset p;
    p.name = name;
    p.category = cat;
    p.description = "desc de " + name;
    p.effects.push_back({"volume", true, {{"gain", -3.0f}}});
    return p;
}

void writeText(const fs::path& p, const std::string& s) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f << s;
}

const std::string kPng("\x89PNG\r\n\x1a\n\0\0\0\rIHDRxxxxxxxx", 24);
} // namespace

TEST_CASE("Biblioteca: salvar como novo, reler do disco e achar por id") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    std::string id;
    REQUIRE(lib.saveAsNew(make("Minha voz"), "", &id));
    REQUIRE(lib.presets().size() == 1);

    PresetLibrary again(t.path / "lib"); // outra instancia le o mesmo disco
    REQUIRE(again.scan());
    REQUIRE(again.presets().size() == 1);
    const auto* e = again.find(id);
    REQUIRE(e != nullptr);
    REQUIRE(e->preset.name == "Minha voz");
    REQUIRE(e->preset.effects[0].params[0].second == -3.0f);
    REQUIRE_FALSE(e->preset.created.empty());
}

TEST_CASE("Biblioteca: nomes iguais nao se sobrescrevem") {
    TempDir t;
    PresetLibrary lib(t.path);
    REQUIRE(lib.saveAsNew(make("Igual"), ""));
    REQUIRE(lib.saveAsNew(make("Igual"), ""));
    REQUIRE(lib.presets().size() == 2);
}

TEST_CASE("Biblioteca: pastas e subpastas ilimitadas, mover, renomear, apagar para a lixeira") {
    TempDir t;
    PresetLibrary lib(t.path);
    REQUIRE(lib.createFolder("A"));
    REQUIRE(lib.createFolder("A/B"));
    REQUIRE(lib.createFolder("A/B/C/D/E/F")); // profundidade sem limite pratico
    REQUIRE_FALSE(lib.createFolder("A")); // ja existe
    REQUIRE_FALSE(lib.createFolder("..")); // inseguro
    REQUIRE_FALSE(lib.createFolder("a/../b"));
    REQUIRE_FALSE(lib.createFolder("icons")); // reservada
    REQUIRE_FALSE(lib.createFolder(".lixeira"));
    REQUIRE_FALSE(lib.createFolder("CON"));

    std::string id;
    REQUIRE(lib.saveAsNew(make("X"), "A/B/C", &id));
    REQUIRE(lib.find(id)->folder == "A/B/C");

    REQUIRE(lib.renameFolder("A/B", "Renomeada"));
    REQUIRE(lib.find(id)->folder == "A/Renomeada/C");

    REQUIRE(lib.createFolder("Z"));
    REQUIRE(lib.moveFolder("A/Renomeada", "Z"));
    REQUIRE(lib.find(id)->folder == "Z/Renomeada/C");
    REQUIRE_FALSE(lib.moveFolder("Z", "Z/Renomeada")); // para dentro de si mesma

    REQUIRE(lib.movePreset(id, "A"));
    REQUIRE(lib.find(id)->folder == "A");

    REQUIRE(lib.deleteFolder("A"));
    REQUIRE(lib.find(id) == nullptr);
    REQUIRE(fs::exists(t.path / ".lixeira")); // nada foi apagado de verdade
    const auto& f = lib.folders();
    REQUIRE(std::find(f.begin(), f.end(), "A") == f.end());
}

TEST_CASE("Biblioteca: duplicar, renomear, favoritar") {
    TempDir t;
    PresetLibrary lib(t.path);
    std::string id, copyId;
    REQUIRE(lib.saveAsNew(make("Original"), "", &id));
    REQUIRE(lib.duplicate(id, &copyId));
    REQUIRE(lib.presets().size() == 2);
    REQUIRE(copyId != id);
    REQUIRE(lib.find(copyId)->preset.name == "Original (cópia)");

    REQUIRE(lib.renamePreset(copyId, "Outro nome"));
    REQUIRE(lib.find(copyId)->preset.name == "Outro nome");
    REQUIRE(lib.find(copyId)->file.find("Outro nome") != std::string::npos); // arquivo acompanha

    REQUIRE(lib.setFavorite(id, true));
    PresetLibrary again(t.path);
    REQUIRE(again.scan());
    REQUIRE(again.find(id)->preset.favorite); // persistiu
    REQUIRE_FALSE(again.find(copyId)->preset.favorite);
    REQUIRE_FALSE(lib.renamePreset("nao-existe", "x"));
}

TEST_CASE("Biblioteca: sobrescrever guarda copia de seguranca (maximo 10)") {
    TempDir t;
    PresetLibrary lib(t.path);
    std::string id;
    REQUIRE(lib.saveAsNew(make("Meu"), "", &id));
    for (int i = 0; i < 14; ++i) {
        Preset p = lib.find(id)->preset;
        p.effects[0].params[0].second = static_cast<float>(-i);
        p.description = "versao " + std::to_string(i);
        REQUIRE(lib.overwrite(p));
    }
    REQUIRE(lib.find(id)->preset.description == "versao 13");
    REQUIRE(lib.find(id)->preset.effects[0].params[0].second == -13.0f);
    int backups = 0;
    for (const auto& f : fs::directory_iterator(t.path / ".backups" / id))
        backups += f.path().extension() == ".vcpreset";
    REQUIRE(backups == 10);
    REQUIRE(lib.presets().size() == 1); // os backups nao aparecem como presets
}

TEST_CASE("Biblioteca: apagar vai para a lixeira, nao some") {
    TempDir t;
    PresetLibrary lib(t.path);
    std::string id;
    REQUIRE(lib.saveAsNew(make("Descartavel"), "", &id));
    REQUIRE(lib.deletePreset(id));
    REQUIRE(lib.presets().empty());
    bool found = false;
    for (const auto& f : fs::recursive_directory_iterator(t.path / ".lixeira"))
        found = found || f.path().extension() == ".vcpreset";
    REQUIRE(found);
}

TEST_CASE("Biblioteca: busca sem acento, por varias palavras, favoritos e categoria") {
    TempDir t;
    PresetLibrary lib(t.path);
    std::string a, b;
    auto p = make("Reverberação grande", "Efeitos");
    REQUIRE(lib.saveAsNew(p, "", &a));
    p = make("Voz de robô", "Vozes");
    p.description = "som metalico";
    REQUIRE(lib.saveAsNew(p, "", &b));
    REQUIRE(lib.setFavorite(b, true));

    REQUIRE(lib.search("reverberacao").size() == 1);
    REQUIRE(lib.search("REVERBERAÇÃO").size() == 1);
    REQUIRE(lib.search("robo").size() == 1);
    REQUIRE(lib.search("metalico robo").size() == 1);
    REQUIRE(lib.search("metalico grande").empty());
    REQUIRE(lib.search("").size() == 2);
    SearchOptions fav;
    fav.onlyFavorites = true;
    REQUIRE(lib.search("", fav).size() == 1);
    SearchOptions cat;
    cat.category = "efeitos";
    REQUIRE(lib.search("", cat).size() == 1);
    REQUIRE(lib.categories().size() == 2);
}

TEST_CASE("Biblioteca: arquivo quebrado vira aviso, nao derruba a lista") {
    TempDir t;
    PresetLibrary lib(t.path);
    REQUIRE(lib.saveAsNew(make("Bom"), ""));
    writeText(t.path / "quebrado.vcpreset", "{ nao e json");
    writeText(t.path / "Sub" / "vazio.vcpreset", "");
    REQUIRE(lib.scan());
    REQUIRE(lib.presets().size() == 1);
    REQUIRE(lib.issues().size() == 2);
}

TEST_CASE("Biblioteca: id repetido em dois arquivos vira aviso") {
    TempDir t;
    PresetLibrary lib(t.path);
    std::string id;
    REQUIRE(lib.saveAsNew(make("Um"), "", &id));
    fs::copy_file(t.path / "Um.vcpreset", t.path / "Copia manual.vcpreset");
    REQUIRE(lib.scan());
    REQUIRE(lib.presets().size() == 1);
    REQUIRE(lib.issues().size() == 1);
}

TEST_CASE("Biblioteca: icones importados (PNG/JPEG), com checagem do conteudo") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    writeText(t.path / "ok.png", kPng);
    writeText(t.path / "falso.png", "isto nao e imagem");
    writeText(t.path / "grande.png", kPng + std::string(2 * 1024 * 1024, 'x'));

    std::string ref;
    REQUIRE(lib.importIcon(t.path / "ok.png", &ref));
    REQUIRE(ref.rfind("file:icons/", 0) == 0);
    REQUIRE(lib.iconPath(ref).has_value());
    std::string ref2;
    REQUIRE(lib.importIcon(t.path / "ok.png", &ref2));
    REQUIRE(ref2 == ref); // mesmo conteudo, mesmo nome

    REQUIRE_FALSE(lib.importIcon(t.path / "falso.png", &ref2));
    REQUIRE_FALSE(lib.importIcon(t.path / "grande.png", &ref2));
    REQUIRE_FALSE(lib.importIcon(t.path / "nao-existe.png", &ref2));
    REQUIRE_FALSE(lib.iconPath("file:../fora.png").has_value());

    Preset p = make("Com icone");
    p.icon = ref;
    REQUIRE(lib.saveAsNew(p, ""));
    REQUIRE(lib.presets()[0].preset.icon == ref);
}

TEST_CASE("Biblioteca: backup completo em zip, mantendo so os ultimos") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    REQUIRE(lib.saveAsNew(make("A"), ""));
    const auto dir = t.path / "backups";
    fs::create_directories(dir);
    for (int i = 0; i < 4; ++i) {
        REQUIRE(lib.createBackup(dir, 3));
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    int zips = 0;
    for (const auto& f : fs::directory_iterator(dir))
        zips += f.path().extension() == ".zip";
    REQUIRE(zips == 3);
    REQUIRE(PresetLibrary::hasRecentBackup(dir, std::chrono::hours(1)));
    REQUIRE_FALSE(PresetLibrary::hasRecentBackup(t.path / "nao-existe", std::chrono::hours(1)));
}

TEST_CASE("Biblioteca: presets de fabrica instalados, restauraveis e sem duplicar") {
    TempDir t;
    PresetLibrary lib(t.path);
    REQUIRE(lib.installFactory(false));
    REQUIRE(lib.presets().size() == factoryPresets().size());
    REQUIRE(lib.installFactory(false)); // segunda vez nao duplica
    REQUIRE(lib.presets().size() == factoryPresets().size());
    REQUIRE(lib.find("factory.voz.robotica")->folder == "Fábrica/Vozes");
    REQUIRE(lib.find("factory.efeito.telefone")->folder == "Fábrica/Efeitos");

    // usuario estraga um preset de fabrica; restaurar recoloca o original e mantem o favorito
    Preset broken = lib.find("factory.efeito.eco")->preset;
    broken.effects[0].params[0].second = 1000.0f;
    REQUIRE(lib.overwrite(broken));
    REQUIRE(lib.setFavorite("factory.efeito.eco", true));
    REQUIRE(lib.installFactory(true));
    const auto* e = lib.find("factory.efeito.eco");
    REQUIRE(e->preset.effects[0].params[0].second == 380.0f);
    REQUIRE(e->preset.favorite);
    REQUIRE(lib.presets().size() == factoryPresets().size());
}

TEST_CASE("Biblioteca: atualizacao instala so os presets novos e respeita os apagados") {
    TempDir t;
    PresetLibrary lib(t.path);
    REQUIRE(lib.installFactory(false));
    REQUIRE(lib.deletePreset("factory.voz.robotica")); // usuario apagou de proposito
    REQUIRE(lib.deletePreset("factory.cinema.heroi"));  // e um novo que ele ainda nao tinha recebido
    REQUIRE(lib.installFactory(false, kFactoryV1Count));
    REQUIRE(lib.find("factory.voz.robotica") == nullptr);  // antigo apagado nao volta
    REQUIRE(lib.find("factory.cinema.heroi") != nullptr);  // novo e instalado
}

TEST_CASE("Biblioteca: refreshFactory reescreve so o preset revisado, mantem favorito e nao recria apagados") {
    TempDir t;
    PresetLibrary lib(t.path);
    REQUIRE(lib.installFactory(false));
    // simula a versao antiga do Demonio e um favorito
    Preset old = lib.find("factory.jogo.demonio")->preset;
    for (auto& fx : old.effects)
        if (fx.effect == "pitch")
            fx.params[0].second = -9.0f;
    REQUIRE(lib.overwrite(old));
    REQUIRE(lib.setFavorite("factory.jogo.demonio", true));
    REQUIRE(lib.deletePreset("factory.voz.robotica"));
    const auto pitchOf = [&](const char* id) {
        for (const auto& fx : lib.find(id)->preset.effects)
            if (fx.effect == "pitch")
                return fx.params[0].second;
        return 999.0f;
    };
    REQUIRE(pitchOf("factory.jogo.demonio") == -9.0f);
    REQUIRE(lib.refreshFactory({"factory.jogo.demonio", "factory.voz.robotica"}));
    REQUIRE(pitchOf("factory.jogo.demonio") == -6.0f);                // valor revisado voltou
    REQUIRE(lib.find("factory.jogo.demonio")->preset.favorite);        // favorito preservado
    REQUIRE(lib.find("factory.voz.robotica") == nullptr);              // apagado de proposito nao volta
}
