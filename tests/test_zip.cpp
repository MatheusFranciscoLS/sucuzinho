#include <vc_core/PresetLibrary.h>

#include <catch2/catch_test_macros.hpp>
#include <miniz.h>

#include <fstream>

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

Preset make(const std::string& name) {
    Preset p;
    p.name = name;
    p.category = "Vozes";
    p.effects.push_back({"echo", true, {{"time", 250.0f}}});
    return p;
}

const std::string kPng("\x89PNG\r\n\x1a\n\0\0\0\rIHDRyyyyyyyy", 24);

void writeBytes(const fs::path& p, const std::string& s) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f.write(s.data(), static_cast<std::streamsize>(s.size()));
}

// Monta um zip qualquer (inclusive hostil) para os testes de seguranca. Escrito a mao (sem compressao) porque o
// miniz se recusa a gravar nomes como "../x". Com compress=true usa deflate via miniz para as entradas "validas".
void put16(std::string& s, unsigned v) { s.push_back(char(v & 255)); s.push_back(char((v >> 8) & 255)); }
void put32(std::string& s, unsigned v) { put16(s, v & 0xFFFF); put16(s, v >> 16); }

void makeZip(const fs::path& file, const std::vector<std::pair<std::string, std::string>>& entries) {
    std::string out, central;
    for (const auto& [n, d] : entries) {
        const auto crc = static_cast<unsigned>(mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(d.data()), d.size()));
        const auto offset = static_cast<unsigned>(out.size());
        put32(out, 0x04034b50); put16(out, 20); put16(out, 0); put16(out, 0); put16(out, 0); put16(out, 0x21);
        put32(out, crc); put32(out, unsigned(d.size())); put32(out, unsigned(d.size()));
        put16(out, unsigned(n.size())); put16(out, 0);
        out += n; out += d;
        put32(central, 0x02014b50); put16(central, 20); put16(central, 20); put16(central, 0); put16(central, 0);
        put16(central, 0); put16(central, 0x21); put32(central, crc); put32(central, unsigned(d.size()));
        put32(central, unsigned(d.size())); put16(central, unsigned(n.size())); put16(central, 0); put16(central, 0);
        put16(central, 0); put16(central, 0); put32(central, 0); put32(central, offset);
        central += n;
    }
    const auto cdOffset = static_cast<unsigned>(out.size());
    out += central;
    put32(out, 0x06054b50); put16(out, 0); put16(out, 0); put16(out, unsigned(entries.size()));
    put16(out, unsigned(entries.size())); put32(out, unsigned(central.size())); put32(out, cdOffset); put16(out, 0);
    writeBytes(file, out);
}

// Zip comprimido de verdade (deflate via miniz), para o teste de zip-bomb: 60 MB viram poucos KB.
void makeDeflatedZip(const fs::path& file, const std::vector<std::pair<std::string, std::string>>& entries) {
    mz_zip_archive z{};
    REQUIRE(mz_zip_writer_init_heap(&z, 0, 0));
    for (const auto& [n, d] : entries)
        REQUIRE(mz_zip_writer_add_mem(&z, n.c_str(), d.data(), d.size(), MZ_DEFAULT_LEVEL));
    void* buf = nullptr;
    size_t size = 0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&z, &buf, &size));
    writeBytes(file, std::string(static_cast<char*>(buf), size));
    mz_free(buf);
    mz_zip_writer_end(&z);
}

std::string validPreset(const std::string& id, const std::string& name) {
    Preset p = make(name);
    p.id = id;
    return serializePreset(p);
}
} // namespace

TEST_CASE("Zip: exportar uma pasta com subpastas e importar em outra biblioteca") {
    TempDir t;
    PresetLibrary a(t.path / "a");
    writeBytes(t.path / "icone.png", kPng);
    std::string icon, id1, id2;
    REQUIRE(a.importIcon(t.path / "icone.png", &icon));
    Preset p = make("Raiz");
    p.icon = icon;
    REQUIRE(a.saveAsNew(p, "Pacote", &id1));
    REQUIRE(a.saveAsNew(make("Fundo"), "Pacote/Sub/Mais", &id2));
    REQUIRE(a.saveAsNew(make("Fora"), "Outra"));

    const auto zip = t.path / "pacote.zip";
    REQUIRE(a.exportZip("Pacote", zip));
    REQUIRE(fs::file_size(zip) > 0);

    PresetLibrary b(t.path / "b");
    const auto rep = b.importZip(zip, "");
    REQUIRE(rep.status);
    REQUIRE(rep.presets == 2); // "Fora" nao entrou
    REQUIRE(rep.icons == 1);
    REQUIRE(rep.folder == "Pacote");
    REQUIRE(b.presets().size() == 2);
    const auto found = b.search("fundo");
    REQUIRE(found.size() == 1);
    REQUIRE(found[0]->folder == "Pacote/Sub/Mais"); // subpastas preservadas
    const auto raiz = b.search("raiz");
    REQUIRE(raiz[0]->preset.icon == icon);
    REQUIRE(b.iconPath(icon).has_value()); // icone veio junto
    REQUIRE(raiz[0]->preset.effects[0].params[0].second == 250.0f);
}

TEST_CASE("Zip: importar na mesma biblioteca nao sobrescreve e gera ids novos") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    std::string id;
    REQUIRE(lib.saveAsNew(make("Unico"), "P", &id));
    const auto zip = t.path / "p.zip";
    REQUIRE(lib.exportZip("P", zip));
    const auto rep = lib.importZip(zip, "");
    REQUIRE(rep.status);
    REQUIRE(rep.folder == "P (2)");
    REQUIRE(lib.presets().size() == 2);
    REQUIRE(lib.presets()[0].preset.id != lib.presets()[1].preset.id);
    REQUIRE(lib.find(id)->folder == "P"); // original intacto
}

TEST_CASE("Zip: importar dentro de uma pasta escolhida") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    REQUIRE(lib.saveAsNew(make("Um"), "Origem"));
    const auto zip = t.path / "o.zip";
    REQUIRE(lib.exportZip("Origem", zip));
    REQUIRE(lib.createFolder("Destino"));
    const auto rep = lib.importZip(zip, "Destino");
    REQUIRE(rep.status);
    REQUIRE(rep.folder == "Destino/Origem");
}

TEST_CASE("Zip: zip-slip (..\\ e caminhos absolutos) e ignorado, nada escapa da biblioteca") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    const auto zip = t.path / "mau.zip";
    makeZip(zip, {{"presets/ok.vcpreset", validPreset("aaaaaaaa-1111-4111-8111-aaaaaaaaaaaa", "Bom")},
                  {"presets/../../fora.vcpreset", validPreset("bbbbbbbb-1111-4111-8111-bbbbbbbbbbbb", "Mau1")},
                  {"../fora2.vcpreset", validPreset("cccccccc-1111-4111-8111-cccccccccccc", "Mau2")},
                  {"/abs.vcpreset", validPreset("dddddddd-1111-4111-8111-dddddddddddd", "Mau3")},
                  {"C:/x.vcpreset", validPreset("eeeeeeee-1111-4111-8111-eeeeeeeeeeee", "Mau4")},
                  {"presets\\..\\..\\fora3.vcpreset", validPreset("ffffffff-1111-4111-8111-ffffffffffff", "Mau5")}});
    const auto rep = lib.importZip(zip, "");
    REQUIRE(rep.status);
    REQUIRE(rep.presets == 1);
    REQUIRE(rep.skipped == 5);
    REQUIRE(lib.presets().size() == 1);
    REQUIRE_FALSE(fs::exists(t.path / "fora.vcpreset"));
    REQUIRE_FALSE(fs::exists(t.path / "fora2.vcpreset"));
    REQUIRE_FALSE(fs::exists(t.path / "fora3.vcpreset"));
    REQUIRE_FALSE(fs::exists(t.path / "lib" / "abs.vcpreset"));
}

TEST_CASE("Zip: zip-bomb (descompactado gigante) e recusado") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    const auto zip = t.path / "bomba.zip";
    makeDeflatedZip(zip, {{"presets/a.vcpreset", std::string(30u * 1024 * 1024, ' ')},
                  {"presets/b.vcpreset", std::string(30u * 1024 * 1024, ' ')}}); // 60 MB, comprime para poucos KB
    REQUIRE(fs::file_size(zip) < 1024 * 1024);
    const auto rep = lib.importZip(zip, "");
    REQUIRE_FALSE(rep.status);
    REQUIRE(lib.presets().empty());
}

TEST_CASE("Zip: preset invalido dentro do pacote e pulado, os bons entram") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    const auto zip = t.path / "misto.zip";
    makeZip(zip, {{"presets/bom.vcpreset", validPreset("aaaaaaaa-1111-4111-8111-aaaaaaaaaaaa", "Bom")},
                  {"presets/ruim.vcpreset", "{ nao e json"},
                  {"presets/nome.vcpreset", validPreset("bbbbbbbb-1111-4111-8111-bbbbbbbbbbbb", "")},
                  {"leia-me.txt", "arquivo estranho"}});
    const auto rep = lib.importZip(zip, "");
    REQUIRE(rep.status);
    REQUIRE(rep.presets == 1);
    REQUIRE(rep.skipped == 2);
    REQUIRE_FALSE(rep.messages.empty());
}

TEST_CASE("Zip: icone falso (nao e imagem) e ignorado e o preset volta ao icone padrao") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    Preset p = make("ComIcone");
    p.id = "aaaaaaaa-1111-4111-8111-aaaaaaaaaaaa";
    p.icon = "file:icons/0123456789abcdef.png";
    const auto zip = t.path / "icone.zip";
    makeZip(zip, {{"presets/a.vcpreset", serializePreset(p)}, {"icons/0123456789abcdef.png", "MZ executavel disfarcado"}});
    const auto rep = lib.importZip(zip, "");
    REQUIRE(rep.status);
    REQUIRE(rep.icons == 0);
    REQUIRE(lib.presets()[0].preset.icon == "builtin:mic");
    REQUIRE_FALSE(fs::exists(t.path / "lib" / "icons" / "0123456789abcdef.png"));
}

TEST_CASE("Zip: icone verdadeiro e renomeado pelo conteudo (nome do pacote nao e confiavel)") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    Preset p = make("ComIcone");
    p.id = "aaaaaaaa-1111-4111-8111-aaaaaaaaaaaa";
    p.icon = "file:icons/0123456789abcdef.png";
    const auto zip = t.path / "icone.zip";
    makeZip(zip, {{"presets/a.vcpreset", serializePreset(p)}, {"icons/0123456789abcdef.png", kPng}});
    const auto rep = lib.importZip(zip, "");
    REQUIRE(rep.status);
    REQUIRE(rep.icons == 1);
    const auto icon = lib.presets()[0].preset.icon;
    REQUIRE(icon != p.icon);
    REQUIRE(lib.iconPath(icon).has_value());
}

TEST_CASE("Zip: arquivo que nao e zip e pacote sem presets sao recusados") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    writeBytes(t.path / "x.zip", "isto nao e um zip");
    REQUIRE_FALSE(lib.importZip(t.path / "x.zip", "").status);
    REQUIRE_FALSE(lib.importZip(t.path / "nao-existe.zip", "").status);
    makeZip(t.path / "vazio.zip", {{"leia-me.txt", "oi"}});
    REQUIRE_FALSE(lib.importZip(t.path / "vazio.zip", "").status);
    REQUIRE(lib.folders().empty()); // nao deixou pasta vazia para tras
}

TEST_CASE("Zip: exportar pasta que nao existe falha com mensagem") {
    TempDir t;
    PresetLibrary lib(t.path / "lib");
    REQUIRE_FALSE(lib.exportZip("NaoExiste", t.path / "x.zip"));
}
