#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <vc_core/RecorderGuards.h>
#include <vc_core/Recording.h>

#include <cmath>
#include <set>
#include <vector>
#include <string>

using namespace vc;

TEST_CASE("Espaço em disco: níveis de aviso", "[guards]") {
    CHECK(diskLevel(50ull * 1024 * 1024 * 1024) == DiskLevel::Ok);
    CHECK(diskLevel(kDiskLowBytes) == DiskLevel::Ok);
    CHECK(diskLevel(kDiskLowBytes - 1) == DiskLevel::Low);
    CHECK(diskLevel(kDiskCriticalBytes - 1) == DiskLevel::Critical);
    CHECK(diskLevel(kDiskStopBytes - 1) == DiskLevel::Stop);
    CHECK(diskLevel(0) == DiskLevel::Stop);
}

TEST_CASE("Espaço em disco: minutos que ainda cabem", "[guards]") {
    // 48 kHz mono 32 bits = 192000 bytes/s = 11,52 MB por minuto
    CHECK(minutesOfRecordingLeft(11'520'000, 48000.0) == Catch::Approx(1.0));
    CHECK(minutesOfRecordingLeft(1'000'000'000ull, 44100.0) > 90.0);
    CHECK(minutesOfRecordingLeft(1'000'000, 0.0) == 0.0);
}

TEST_CASE("Texto sobre as cores dos marcadores é legível", "[guards]") {
    CHECK(darkTextOn(0xFFFFFF));
    CHECK_FALSE(darkTextOn(0x000000));
    CHECK_FALSE(darkTextOn(0x6C5040)); // cacau
    CHECK(darkTextOn(0xF4E8DC));       // creme
    CHECK(darkTextOn(0x98E0FF));       // céu
}

TEST_CASE("Nomes curtos e cores do Resolve das 16 categorias", "[guards]") {
    std::set<std::string> shorts, colors;
    for (int i = 0; i < kMarkerCategoryCount; ++i) {
        shorts.insert(markerShortName(i));
        colors.insert(markerResolveColor(i));
        CHECK(std::string(markerShortName(i)).size() <= 12);
    }
    CHECK(shorts.size() == 16);
    CHECK(colors.size() == 16);
    CHECK(std::string(markerResolveColor(0)) == "Blue");
    CHECK(std::string(markerResolveColor(12)) == "Lemon");
    CHECK(std::string(markerResolveColor(15)) == "Cream");
    CHECK(std::string(markerResolveColor(99)) == "Cream"); // fora da faixa vira a última
}

TEST_CASE("Exportar por marcador: nomes repetidos e caracteres especiais ficam únicos e válidos", "[guards]") {
    std::vector<Label> ls;
    for (int i = 0; i < 3; ++i) {
        Label l;
        l.start = i * 100;
        l.end = i * 100 + 50;
        l.category = 0;
        l.text = "a/b:c*?\"<>|"; // texto igual e cheio de caracteres proibidos em nome de arquivo
        ls.push_back(l);
    }
    const auto sl = labelSlices(ls);
    REQUIRE(sl.size() == 3);
    std::set<std::string> names;
    for (const auto& s : sl) {
        names.insert(s.name);
        for (char c : std::string("\\/:*?\"<>|"))
            CHECK(s.name.find(c) == std::string::npos);
    }
    CHECK(names.size() == 3);
}

TEST_CASE("OutageWatch: motor rodando nunca acusa queda", "[guards]") {
    OutageWatch w(1.5);
    for (int i = 0; i < 300; ++i)
        CHECK_FALSE(w.update(true, 1.0 / 30.0));
}

TEST_CASE("OutageWatch: acusa depois do limite de motor parado", "[guards]") {
    OutageWatch w(1.5);
    bool fired = false;
    double t = 0.0;
    for (int i = 0; i < 100; ++i) {
        fired = w.update(false, 1.0 / 30.0);
        t += 1.0 / 30.0;
        if (fired)
            break;
    }
    CHECK(fired);
    CHECK(t >= 1.5);
    CHECK(t < 1.6);
}

TEST_CASE("OutageWatch: volta rapida antes do limite zera a contagem", "[guards]") {
    OutageWatch w(1.5);
    for (int i = 0; i < 30; ++i)
        CHECK_FALSE(w.update(false, 1.0 / 30.0)); // 1 s parado
    CHECK_FALSE(w.update(true, 1.0 / 30.0));
    CHECK(w.offSeconds() == 0.0);
    for (int i = 0; i < 30; ++i)
        CHECK_FALSE(w.update(false, 1.0 / 30.0)); // mais 1 s: nao soma com o anterior
}

TEST_CASE("measureClipping: voz normal nao estoura", "[guards]") {
    std::vector<float> x(48000);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.5f * std::sin(static_cast<float>(i) * 0.05f);
    const auto s = measureClipping(x.data(), x.size());
    CHECK(s.events == 0);
    CHECK(s.peak == Catch::Approx(0.5f).margin(0.01));
}

TEST_CASE("measureClipping: conta sequencias de 3 amostras no teto", "[guards]") {
    std::vector<float> x(100, 0.1f);
    x[10] = x[11] = x[12] = 1.0f;       // 1 estouro
    x[20] = x[21] = 1.0f;               // so 2 seguidas: nao conta
    x[30] = x[31] = x[32] = x[33] = -1.0f; // 1 estouro (4 seguidas, negativo)
    x[50] = x[51] = x[52] = 0.99f;      // 1 estouro
    const auto s = measureClipping(x.data(), x.size());
    CHECK(s.events == 3);
    CHECK(s.peak == Catch::Approx(1.0f));
}

TEST_CASE("measureClipping: vazio e sem estouro", "[guards]") {
    const auto s = measureClipping(nullptr, 0);
    CHECK(s.events == 0);
    CHECK(s.peak == 0.0f);
}
