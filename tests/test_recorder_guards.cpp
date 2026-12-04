#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <vc_core/RecorderGuards.h>
#include <vc_core/Recording.h>

#include <set>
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
