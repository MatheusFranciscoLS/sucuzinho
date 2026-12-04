#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <vc_core/Recording.h>

#include <cmath>
#include <cstdio>
#include <filesystem>

using namespace vc;

namespace {
Recording three() {
    Recording r(48000.0);
    const std::vector<std::pair<int, float>> parts{{100, 0.1f}, {200, 0.2f}, {50, 0.3f}};
    for (const auto& [n, v] : parts) {
        const auto s = r.beginTake();
        std::vector<float> a(static_cast<std::size_t>(n), v);
        r.append(a.data(), n);
        r.endTake(s);
    }
    return r;
}
int markers(const Recording& r) {
    int n = 0;
    for (const auto& l : r.labels())
        n += l.take ? 0 : 1;
    return n;
}
} // namespace

TEST_CASE("Takes: cada voz ganha um identificador permanente", "[takes]") {
    auto r = three();
    const auto t = r.takes();
    REQUIRE(t.size() == 3);
    CHECK(t[0].id != t[1].id);
    CHECK(t[1].id != t[2].id);
    CHECK(t[0].id > 0);
    const int id2 = t[1].id;
    REQUIRE(r.moveTake(1, 0));
    const auto m = r.takes();
    CHECK(m[0].id == id2); // a voz que andou mantém o identificador
    CHECK(m[0].text == "1"); // mas o número é refeito pela ordem
}

TEST_CASE("Takes: renomear entra no desfazer e vai para o nome do arquivo", "[takes]") {
    auto r = three();
    REQUIRE(r.renameTake(1, "Demônio"));
    CHECK(r.takes()[1].name == "Demônio");
    CHECK_FALSE(r.renameTake(1, "Demônio"));
    CHECK_FALSE(r.renameTake(9, "x"));
    const auto sl = takeSlices(r.labels());
    REQUIRE(sl.size() == 3);
    CHECK(sl[0].name == "1");
    CHECK(sl[1].name.rfind("2 Dem", 0) == 0);
    REQUIRE(r.undo());
    CHECK(r.takes()[1].name.empty());
}

TEST_CASE("Takes: regravar uma voz mais longa empurra as seguintes", "[takes]") {
    auto r = three();
    r.addLabel(100, 100, 4, "no inicio da voz 2");
    r.addLabel(250, 250, 5, "dentro da voz 2");
    const int id2 = r.takes()[1].id;
    REQUIRE(r.replaceTake(1, std::vector<float>(300, 0.9f))); // 200 -> 300
    const auto t = r.takes();
    REQUIRE(t.size() == 3);
    CHECK(t[1].start == 100);
    CHECK(t[1].end == 400);
    CHECK(t[1].id == id2);
    CHECK(t[1].text == "2");
    CHECK(t[2].start == 400); // a voz 3 andou 100 amostras
    CHECK(t[2].end == 450);
    CHECK(r.frames() == 450);
    CHECK(r.samples()[100] == 0.9f);
    CHECK(r.samples()[400] == 0.3f);
    CHECK(markers(r) == 2);
    bool inicio = false, dentro = false;
    for (const auto& l : r.labels()) {
        if (l.take)
            continue;
        inicio = inicio || l.start == 100;
        dentro = dentro || l.start == 250;
    }
    CHECK(inicio);
    CHECK(dentro);
}

TEST_CASE("Takes: regravar uma voz mais curta puxa as seguintes e o desfazer devolve tudo", "[takes]") {
    auto r = three();
    r.addLabel(250, 250, 5, "perto do fim da voz 2");
    const auto before = r.samples();
    const auto labelsBefore = r.labels();
    REQUIRE(r.replaceTake(1, std::vector<float>(50, 0.9f))); // 200 -> 50
    const auto t = r.takes();
    CHECK(t[1].end == 150);
    CHECK(t[2].start == 150);
    CHECK(r.frames() == 200);
    for (const auto& l : r.labels())
        if (!l.take)
            CHECK(l.start <= 150); // o marcador que estava no fim da voz antiga não passa do novo fim
    REQUIRE(r.undo());
    CHECK(r.samples() == before);
    CHECK(r.labels() == labelsBefore);
    REQUIRE(r.redo());
    CHECK(r.frames() == 200);
}

TEST_CASE("Takes: regravar com índice ou áudio inválidos não muda nada", "[takes]") {
    auto r = three();
    CHECK_FALSE(r.replaceTake(5, std::vector<float>(10, 0.5f)));
    CHECK_FALSE(r.replaceTake(-1, std::vector<float>(10, 0.5f)));
    CHECK_FALSE(r.replaceTake(0, {}));
    CHECK(r.frames() == 350);
    CHECK_FALSE(r.canUndo());
}

TEST_CASE("Apagar vários trechos de uma vez: um só desfazer, marcadores acompanham", "[takes]") {
    Recording r(48000.0);
    std::vector<float> a(1000);
    for (std::size_t i = 0; i < a.size(); ++i)
        a[i] = static_cast<float>(i) / 1000.0f;
    r.reset(a, 48000.0);
    r.addLabel(500, 500, 1, "meio");
    r.addLabel(900, 900, 2, "fim");
    REQUIRE(r.deleteRanges({{100, 200}, {400, 450}, {800, 850}}));
    CHECK(r.frames() == 1000 - 100 - 50 - 50);
    CHECK(r.samples()[100] == 0.2f);                    // o que estava em 200 veio para 100
    CHECK(r.samples()[300] == Catch::Approx(0.45f).margin(1e-6)); // 450 -> 300
    const auto& ls = r.labels();
    REQUIRE(ls.size() == 2);
    CHECK(ls[0].start == 500 - 100 - 50); // 350
    CHECK(ls[1].start == 900 - 200);      // 700
    REQUIRE(r.undo());
    CHECK(r.frames() == 1000);
    CHECK(r.labels()[0].start == 500);
    REQUIRE(r.undo()); // o próximo passo desfeito já é a criação do segundo marcador: apagar foi um passo só
    CHECK(r.labels().size() == 1);
}

TEST_CASE("Apagar vários trechos: sobrepostos e fora da faixa são tratados", "[takes]") {
    Recording r(48000.0);
    r.reset(std::vector<float>(100, 0.5f), 48000.0);
    REQUIRE(r.deleteRanges({{10, 30}, {20, 40}, {-5, 3}, {95, 500}}));
    CHECK(r.frames() == 100 - 30 - 3 - 5); // 10..40 (30), 0..3 (3), 95..100 (5)
    CHECK_FALSE(r.deleteRanges({}));
    CHECK_FALSE(r.deleteRanges({{50, 50}, {70, 60}}));
}

TEST_CASE("Projeto guarda nome e identificador das vozes", "[takes]") {
    auto r = three();
    REQUIRE(r.renameTake(0, "Narrador"));
    const auto id1 = r.takes()[0].id;
    const auto path = std::filesystem::temp_directory_path() / "sucuzinho_test_takeops.sucuzinho";
    REQUIRE(saveProject(path, r));
    Recording back(48000.0);
    REQUIRE(loadProject(path, back));
    std::filesystem::remove(path);
    REQUIRE(back.takeCount() == 3);
    CHECK(back.takes()[0].name == "Narrador");
    CHECK(back.takes()[0].id == id1);
    CHECK(back.takes()[1].id != back.takes()[0].id);
}

TEST_CASE("Rampa de volume: vai de um ganho ao outro, em dB, e desfaz", "[takes]") {
    Recording r(48000.0);
    std::vector<float> a(1000, 0.5f);
    r.append(a.data(), 1000);
    REQUIRE(r.gainRamp(0, 1000, 0.0f, -20.0f));
    CHECK(r.samples()[0] == Catch::Approx(0.5f).margin(1e-4));
    CHECK(r.samples()[500] == Catch::Approx(0.5f * std::pow(10.0f, -10.0f / 20.0f)).margin(2e-3));
    CHECK(r.samples()[999] == Catch::Approx(0.05f).margin(2e-3));
    CHECK(r.samples()[1000 - 1] < r.samples()[500]);
    REQUIRE(r.undo());
    CHECK(r.samples()[999] == 0.5f);
    CHECK_FALSE(r.gainRamp(0, 1000, 0.0f, 0.0f)); // nada a fazer
    CHECK_FALSE(r.gainRamp(10, 10, 0.0f, -6.0f));
    // só o trecho escolhido muda
    REQUIRE(r.gainRamp(200, 400, -6.0f, -6.0f));
    CHECK(r.samples()[199] == 0.5f);
    CHECK(r.samples()[200] == Catch::Approx(0.25f).margin(2e-3));
    CHECK(r.samples()[400] == 0.5f);
}

TEST_CASE("Dividir voz: uma voz vira duas, os números se refazem e o desfazer volta", "[takes]") {
    auto r = three(); // 100 + 200 + 50
    REQUIRE(r.splitTake(150)); // dentro da voz 2 (100..300)
    auto t = r.takes();
    REQUIRE(t.size() == 4);
    CHECK(t[1].start == 100);
    CHECK(t[1].end == 150);
    CHECK(t[2].start == 150);
    CHECK(t[2].end == 300);
    CHECK(t[2].text == "3");
    CHECK(t[3].text == "4");
    CHECK(t[1].id != t[2].id);
    CHECK(r.frames() == 350); // o áudio não muda
    // o nome fica na primeira metade
    REQUIRE(r.undo());
    REQUIRE(r.takeCount() == 3);
    REQUIRE(r.renameTake(1, "Fala"));
    REQUIRE(r.splitTake(200));
    CHECK(r.takes()[1].name == "Fala");
    CHECK(r.takes()[2].name.empty());
    // nos limites ou fora de qualquer voz não divide
    CHECK_FALSE(r.splitTake(0));
    CHECK_FALSE(r.splitTake(100));
    CHECK_FALSE(r.splitTake(350));
    CHECK_FALSE(r.splitTake(9999));
}

TEST_CASE("Punch: trocar um trecho dentro de uma voz mantém as vozes e os marcadores", "[takes]") {
    auto r = three();
    r.addLabel(120, 120, 2, "ponto");
    // regrava 120..160 com um trecho mais comprido: o resto anda junto
    REQUIRE(r.replaceRange(120, 160, std::vector<float>(60, 0.9f)));
    CHECK(r.frames() == 350 + 20);
    const auto t = r.takes();
    REQUIRE(t.size() == 3);
    CHECK(t[1].start == 100);
    CHECK(t[1].end == 320);
    CHECK(t[2].start == 320);
    CHECK(t[2].end == 370);
    bool found = false;
    for (const auto& l : r.labels())
        if (!l.take) {
            found = true;
            CHECK(l.start == 120);
        }
    CHECK(found);
}

TEST_CASE("Punch: gravar além do fim estende a última voz", "[takes]") {
    auto r = three(); // 350 quadros
    REQUIRE(r.replaceRange(340, 350, std::vector<float>(40, 0.7f)));
    CHECK(r.frames() == 380);
    const auto t = r.takes();
    REQUIRE(t.size() == 3);
    CHECK(t[2].end == 380);
}
