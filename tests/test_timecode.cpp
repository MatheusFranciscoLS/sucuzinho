#include <catch2/catch_test_macros.hpp>

#include <vc_core/Timecode.h>

using namespace vc;

namespace {
const FrameRate k24{24, 1, false}, k23976{24000, 1001, false}, k25{25, 1, false}, k2997{30000, 1001, false},
    k2997df{30000, 1001, true}, k60{60, 1, false};
}

TEST_CASE("Timecode: taxas e nomes", "[timecode]") {
    CHECK(nominalFps(k23976) == 24);
    CHECK(nominalFps(k2997) == 30);
    CHECK(nominalFps(k60) == 60);
    CHECK(frameRateLabel(k23976) == "23,976 fps");
    CHECK(frameRateLabel(k2997df) == "29,97 fps DF");
    CHECK(frameRates().size() == 9);
}

TEST_CASE("Timecode: amostra para quadro é arredondada e exata", "[timecode]") {
    CHECK(samplesToFrames(48000, 48000, k24) == 24);
    CHECK(samplesToFrames(48048, 48000, k23976) == 24); // 24 quadros a 23,976 duram 1,001 s
    CHECK(samplesToFrames(0, 48000, k25) == 0);
    CHECK(samplesToFrames(44100, 44100, k25) == 25);
    CHECK(samplesToFrames(1000, 48000, k24) == 1);      // 0,5 quadro arredonda para cima
    CHECK(samplesToFrames(999, 48000, k24) == 0);
    // 2 horas a 48 kHz em 59,94 não estoura: 345,6 milhões de amostras
    CHECK(samplesToFrames(345'600'000, 48000, FrameRate{60000, 1001, false}) == 431'568);
}

TEST_CASE("Timecode: sem drop frame", "[timecode]") {
    CHECK(formatTimecode(0, k24) == "00:00:00:00");
    CHECK(formatTimecode(24 * 3600, k24) == "01:00:00:00");
    CHECK(formatTimecode(24 * 3600 + 24 * 62 + 5, k24) == "01:01:02:05");
    CHECK(formatTimecode(1800, k2997) == "00:01:00:00");
    CHECK(formatTimecode(59, k25) == "00:00:02:09");
}

TEST_CASE("Timecode: drop frame 29,97 segue a regra dos minutos", "[timecode]") {
    CHECK(formatTimecode(1799, k2997df) == "00:00:59;29");
    CHECK(formatTimecode(1800, k2997df) == "00:01:00;02"); // quadros 00 e 01 não existem no minuto 1
    CHECK(formatTimecode(17982, k2997df) == "00:10:00;00"); // a cada dez minutos nada é descartado
    CHECK(formatTimecode(17981, k2997df) == "00:09:59;29");
    CHECK(formatTimecode(107892, k2997df) == "01:00:00;00"); // uma hora em drop frame = 107892 quadros
}

TEST_CASE("Timecode: texto vira quadros e volta", "[timecode]") {
    std::int64_t f = -1;
    REQUIRE(parseTimecode("01:00:00:00", k24, f));
    CHECK(f == 24 * 3600);
    REQUIRE(parseTimecode("01:00:00;00", k2997df, f));
    CHECK(f == 107892);
    CHECK_FALSE(parseTimecode("00:01:00;01", k2997df, f)); // quadro inexistente em drop frame
    CHECK_FALSE(parseTimecode("00:00:00:24", k24, f));      // quadro fora da taxa
    CHECK_FALSE(parseTimecode("abc", k24, f));
    CHECK_FALSE(parseTimecode("01:00:00", k24, f));
    for (std::int64_t n : {0ll, 1ll, 1799ll, 1800ll, 17981ll, 17982ll, 123456ll, 107892ll, 500000ll}) {
        std::int64_t back = -1;
        REQUIRE(parseTimecode(formatTimecode(n, k2997df), k2997df, back));
        CHECK(back == n);
        REQUIRE(parseTimecode(formatTimecode(n, k23976), k23976, back));
        CHECK(back == n);
    }
}
