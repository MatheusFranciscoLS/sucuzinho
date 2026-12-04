#include <vc_core/Recording.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <fstream>

using namespace vc;
using Catch::Approx;

namespace {
std::vector<float> ramp(int n) {
    std::vector<float> v(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        v[static_cast<std::size_t>(i)] = static_cast<float>(i) / static_cast<float>(n);
    return v;
}
Recording make(int n = 1000) {
    Recording r(48000.0);
    r.reset(ramp(n), 48000.0);
    return r;
}
} // namespace

TEST_CASE("categorias: 16, cores distintas, indice invalido cai em Outros") {
    REQUIRE(kMarkerCategoryCount == 16);
    for (int i = 0; i < 16; ++i)
        for (int j = i + 1; j < 16; ++j)
            REQUIRE(markerCategory(i).rgb != markerCategory(j).rgb);
    REQUIRE(std::string(markerCategory(99).name) == "Queda / Pouso / Outros");
    REQUIRE(std::string(markerCategory(0).name) == "Water Power");
}

TEST_CASE("apagar, desfazer e refazer restauram o audio exato") {
    auto r = make();
    const auto original = r.samples();
    REQUIRE(r.deleteRange(100, 300));
    REQUIRE(r.frames() == 800);
    REQUIRE(r.samples()[100] == Approx(original[300]));
    REQUIRE(r.modified());
    REQUIRE(r.undo());
    REQUIRE(r.samples() == original);
    REQUIRE_FALSE(r.modified());
    REQUIRE(r.redo());
    REQUIRE(r.frames() == 800);
    REQUIRE_FALSE(r.redo());
}

TEST_CASE("editar depois de desfazer descarta o refazer") {
    auto r = make();
    r.deleteRange(0, 10);
    r.undo();
    REQUIRE(r.canRedo());
    r.silenceRange(0, 10);
    REQUIRE_FALSE(r.canRedo());
}

TEST_CASE("intervalos invertidos ou fora da faixa sao ajustados; vazio nao faz nada") {
    auto r = make();
    REQUIRE_FALSE(r.deleteRange(500, 500));
    REQUIRE_FALSE(r.deleteRange(2000, 3000));
    REQUIRE(r.deleteRange(900, -50)); // vira [0,900)
    REQUIRE(r.frames() == 100);
}

TEST_CASE("trim, silencio, inserir silencio, colar") {
    auto r = make();
    REQUIRE(r.trimTo(100, 200));
    REQUIRE(r.frames() == 100);
    REQUIRE(r.samples()[0] == Approx(0.1f));
    REQUIRE(r.silenceRange(10, 20));
    for (int i = 10; i < 20; ++i)
        REQUIRE(r.samples()[static_cast<std::size_t>(i)] == 0.0f);
    REQUIRE(r.insertSilence(50, 25));
    REQUIRE(r.frames() == 125);
    const auto clip = r.copyRange(0, 5);
    REQUIRE(r.paste(125, clip));
    REQUIRE(r.frames() == 130);
    REQUIRE(r.samples()[129] == Approx(clip[4]));
}

TEST_CASE("fade in/out: pontas zeradas e meio intacto proporcional") {
    Recording r(48000.0);
    r.reset(std::vector<float>(1000, 1.0f), 48000.0);
    r.fadeIn(0, 1000);
    REQUIRE(r.samples()[0] == Approx(0.0f));
    REQUIRE(r.samples()[500] == Approx(0.5f));
    r.undo();
    r.fadeOut(0, 1000);
    REQUIRE(r.samples()[999] == Approx(0.0f).margin(1e-6));
    REQUIRE(r.samples()[0] == Approx(0.999f));
}

TEST_CASE("ganho e normalizacao") {
    Recording r(48000.0);
    r.reset(std::vector<float>(100, 0.25f), 48000.0);
    r.amplify(0, 100, 6.0206f);
    REQUIRE(r.samples()[0] == Approx(0.5f).epsilon(1e-3));
    REQUIRE(r.normalize(0, 100, 0.0f));
    REQUIRE(r.samples()[50] == Approx(1.0f).epsilon(1e-5));
    REQUIRE_FALSE(r.normalize(0, 100, 0.0f)); // ja esta no alvo
    Recording mute(48000.0);
    mute.reset(std::vector<float>(100, 0.0f), 48000.0);
    REQUIRE_FALSE(mute.normalize(0, 100));
}

TEST_CASE("inverter trecho") {
    auto r = make(10);
    const auto o = r.samples();
    REQUIRE(r.reverse(0, 10));
    REQUIRE(r.samples()[0] == Approx(o[9]));
    r.undo();
    REQUIRE(r.samples() == o);
}

TEST_CASE("replaceRange troca por trecho de outro tamanho e desfaz") {
    auto r = make(100);
    const auto o = r.samples();
    REQUIRE(r.replaceRange(10, 20, std::vector<float>(50, 0.7f)));
    REQUIRE(r.frames() == 140);
    REQUIRE(r.samples()[30] == Approx(0.7f));
    r.undo();
    REQUIRE(r.samples() == o);
}

TEST_CASE("marcadores acompanham apagar e inserir") {
    auto r = make();
    r.addLabel(500, 600, 4, "impacto");
    r.addLabel(900, 900, 1);
    REQUIRE(r.labels().size() == 2);
    r.deleteRange(0, 100);
    REQUIRE(r.labels()[0].start == 400);
    REQUIRE(r.labels()[0].end == 500);
    REQUIRE(r.labels()[1].start == 800);
    r.insertSilence(450, 10); // dentro do primeiro marcador
    REQUIRE(r.labels()[0].start == 400);
    REQUIRE(r.labels()[0].end == 510);
    r.undo();
    r.undo();
    REQUIRE(r.labels()[0].start == 500);
}

TEST_CASE("apagar trecho que cobre um marcador colapsa o marcador no ponto") {
    auto r = make();
    r.addLabel(300, 400, 2);
    r.deleteRange(200, 600);
    REQUIRE(r.labels()[0].start == 200);
    REQUIRE(r.labels()[0].end == 200);
}

TEST_CASE("marcadores: adicionar, atualizar, remover, ordenar e desfazer") {
    auto r = make();
    const int i1 = r.addLabel(800, 900, 3, "b");
    REQUIRE(i1 == 0);
    const int i2 = r.addLabel(100, 200, 5, "a");
    REQUIRE(i2 == 0); // ordenado por inicio
    REQUIRE(r.labels()[1].text == "b");
    REQUIRE(r.updateLabel(0, Label{150, 250, 6, "a2"}));
    REQUIRE(r.labels()[0].category == 6);
    REQUIRE_FALSE(r.updateLabel(0, r.labels()[0])); // sem mudanca
    REQUIRE(r.removeLabel(1));
    REQUIRE(r.labels().size() == 1);
    r.undo();
    REQUIRE(r.labels().size() == 2);
    r.undo();
    REQUIRE(r.labels()[0].text == "a");
    REQUIRE_FALSE(r.removeLabel(9));
    REQUIRE(r.addLabel(5000, 4000, 99) >= 0); // ajustado: fim<inicio, categoria invalida
    REQUIRE(r.labels().back().end <= r.frames());
}

TEST_CASE("labelAt acha regiao e ponto") {
    auto r = make();
    r.addLabel(100, 200, 0);
    r.addLabel(500, 500, 1);
    REQUIRE(r.labelAt(150) == 0);
    REQUIRE(r.labelAt(200) == -1);
    REQUIRE(r.labelAt(500) == 1);
    REQUIRE(r.labelAt(10) == -1);
}

TEST_CASE("modified: salvar, editar, desfazer ate o ponto salvo") {
    auto r = make();
    REQUIRE_FALSE(r.modified());
    r.deleteRange(0, 10);
    r.markSaved();
    REQUIRE_FALSE(r.modified());
    r.deleteRange(0, 10);
    REQUIRE(r.modified());
    r.undo();
    REQUIRE_FALSE(r.modified());
    r.undo(); // passou do ponto salvo
    REQUIRE(r.modified());
    r.redo();
    REQUIRE_FALSE(r.modified());
    // edita a partir de um ponto anterior ao salvo: nunca mais "limpo" ate salvar de novo
    r.undo();
    r.silenceRange(0, 5);
    r.redo();
    REQUIRE(r.modified());
}

TEST_CASE("append (gravacao ao vivo) nao entra no desfazer e deixa nao salvo") {
    Recording r(48000.0);
    const std::vector<float> chunk(480, 0.1f);
    r.append(chunk.data(), 480);
    r.append(chunk.data(), 480);
    REQUIRE(r.frames() == 960);
    REQUIRE_FALSE(r.canUndo());
    REQUIRE(r.modified());
}

TEST_CASE("historico limitado nao quebra desfazer das ultimas edicoes") {
    auto r = make(100000);
    for (int i = 0; i < 300; ++i)
        r.silenceRange(i, i + 1);
    int undone = 0;
    while (r.undo())
        ++undone;
    REQUIRE(undone == 200);
    REQUIRE(r.modified()); // ponto salvo (inicial) saiu do historico
}

TEST_CASE("minMax: igual a varredura simples, mesmo apos edicoes") {
    Recording r(48000.0);
    std::vector<float> v(20000);
    for (std::size_t i = 0; i < v.size(); ++i)
        v[i] = std::sin(static_cast<float>(i) * 0.01f) * (1.0f + static_cast<float>(i % 7) * 0.1f);
    r.reset(v, 48000.0);
    const auto brute = [&](std::int64_t a, std::int64_t b) {
        float mn = 0, mx = 0;
        for (auto i = a; i < b; ++i) {
            mn = std::min(mn, r.samples()[static_cast<std::size_t>(i)]);
            mx = std::max(mx, r.samples()[static_cast<std::size_t>(i)]);
        }
        return std::pair{mn, mx};
    };
    const auto check = [&](std::int64_t a, std::int64_t b) {
        float mn, mx;
        r.minMax(a, b, mn, mx);
        const auto [bm, bx] = brute(a, b);
        REQUIRE(mn == bm);
        REQUIRE(mx == bx);
    };
    check(0, 20000);
    check(123, 9876);
    check(5, 400);
    r.silenceRange(2000, 8000);
    check(0, 20000); // cache de blocos tem de ser invalidado
    r.undo();
    check(0, 20000);
    r.deleteRange(100, 5000);
    check(0, r.frames());
    float mn, mx;
    r.minMax(10, 10, mn, mx);
    REQUIRE(mn == 0.0f);
    REQUIRE(mx == 0.0f);
}

TEST_CASE("texto Audacity: ida e volta com categoria e texto") {
    std::vector<Label> ls = {{48000, 96000, 4, "soco forte"}, {144000, 144000, 15, ""}, {0, 24000, 0, "x\ty"}};
    const auto txt = labelsToAudacityText(ls, 48000.0);
    REQUIRE(txt.find("1.000000\t2.000000\tFire Power / Impacts: soco forte\n") != std::string::npos);
    REQUIRE(txt.find("3.000000\t3.000000\tQueda / Pouso / Outros\n") != std::string::npos);
    const auto back = labelsFromAudacityText(txt, 48000.0, 1'000'000);
    REQUIRE(back.size() == 3);
    REQUIRE(back[0].category == 4);
    REQUIRE(back[0].text == "soco forte");
    REQUIRE(back[0].start == 48000);
    REQUIRE(back[0].end == 96000);
    REQUIRE(back[1].category == 15);
    REQUIRE(back[2].text == "x y");
}

TEST_CASE("texto Audacity: arquivo de outro programa, linhas ruins e limites") {
    const std::string txt = "0.500000\t1.500000\tminha nota\r\n\\\t100.0\t200.0\n\nlixo sem tab\n-1\t2\tneg\n99999\t100000\tfora\n";
    const auto v = labelsFromAudacityText(txt, 1000.0, 5000);
    REQUIRE(v.size() == 2);
    REQUIRE(v[0].start == 500);
    REQUIRE(v[0].category == 15);
    REQUIRE(v[0].text == "minha nota");
    REQUIRE(v[1].start == 5000); // limitado ao tamanho da gravacao
    REQUIRE(v[1].end == 5000);
}

TEST_CASE("fatias por marcador: so regioes, numeradas e com nome seguro") {
    std::vector<Label> ls = {{0, 100, 4, "a/b"}, {200, 200, 1, "ponto"}, {300, 400, 2, ""}};
    const auto s = labelSlices(ls);
    REQUIRE(s.size() == 2);
    REQUIRE(s[0].name.rfind("01 Fire Power", 0) == 0);
    REQUIRE(s[0].name.find('/') == std::string::npos);
    REQUIRE(s[1].name.rfind("02 Positive", 0) == 0);
    REQUIRE(s[1].start == 300);
}

namespace {
struct TmpFile {
    std::filesystem::path p = std::filesystem::temp_directory_path() / ("vc_rec_" + generateId() + kProjectExtension);
    ~TmpFile() {
        std::error_code ec;
        std::filesystem::remove(p, ec);
    }
};
} // namespace

TEST_CASE("projeto: salvar e abrir devolve audio e marcadores identicos") {
    TmpFile f;
    auto r = make(5000);
    r.addLabel(10, 90, 7, "áéí ção");
    r.addLabel(2000, 2000, 3);
    REQUIRE(saveProject(f.p, r));
    Recording o(44100.0);
    REQUIRE(loadProject(f.p, o));
    REQUIRE(o.sampleRate() == 48000.0);
    REQUIRE(o.samples() == r.samples());
    REQUIRE(o.labels() == r.labels());
    REQUIRE_FALSE(o.modified());
    REQUIRE_FALSE(o.canUndo());
}

TEST_CASE("projeto: arquivo cortado, lixo e inexistente dao erro claro sem travar") {
    TmpFile f;
    auto r = make(5000);
    REQUIRE(saveProject(f.p, r));
    const auto size = std::filesystem::file_size(f.p);
    std::filesystem::resize_file(f.p, size - 100);
    Recording o;
    REQUIRE_FALSE(loadProject(f.p, o));
    {
        std::ofstream(f.p, std::ios::binary) << "isto nao e um projeto";
    }
    const auto st = loadProject(f.p, o);
    REQUIRE_FALSE(st);
    REQUIRE_FALSE(st.message.empty());
    REQUIRE_FALSE(loadProject(f.p.string() + ".nao_existe", o));
}

TEST_CASE("addLabels: varios marcadores num so passo de desfazer, ajustados aos limites") {
    auto r = make();
    r.addLabel(10, 20, 0);
    const int n = r.addLabels({{500, 600, 3, "a"}, {50000, 60000, 99, "fora"}, {40, 30, 2, "invertido"}});
    REQUIRE(n == 3);
    REQUIRE(r.labels().size() == 4);
    for (const auto& l : r.labels()) {
        REQUIRE(l.start <= l.end);
        REQUIRE(l.end <= r.frames());
        REQUIRE(l.category >= 0);
        REQUIRE(l.category < kMarkerCategoryCount);
    }
    REQUIRE(r.undo()); // um unico passo desfaz os tres
    REQUIRE(r.labels().size() == 1);
    REQUIRE(r.addLabels({}) == 0);
}
