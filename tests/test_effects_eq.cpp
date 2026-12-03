#include "dsp_test_utils.h"

#include <vc_dsp/Effects.h>

#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace tu;

TEST_CASE("Equalizer: tudo em zero e transparente") {
    vc::Equalizer e;
    prepare(e);
    for (double f : {80.0, 500.0, 3000.0, 10000.0})
        REQUIRE_THAT(gainDbAt(e, f), WithinAbs(0.0, 0.05));
}

TEST_CASE("Equalizer: graves +12 dB sobem o grave e deixam o agudo em paz") {
    vc::Equalizer e;
    set(e, "low", 12.0f);
    prepare(e);
    REQUIRE_THAT(gainDbAt(e, 80), WithinAbs(12.0, 1.5));
    REQUIRE_THAT(gainDbAt(e, 8000), WithinAbs(0.0, 1.0));
}

TEST_CASE("Equalizer: agudos -12 dB descem o agudo e deixam o grave em paz") {
    vc::Equalizer e;
    set(e, "high", -12.0f);
    prepare(e);
    REQUIRE_THAT(gainDbAt(e, 10000), WithinAbs(-12.0, 1.5));
    REQUIRE_THAT(gainDbAt(e, 100), WithinAbs(0.0, 1.0));
}

TEST_CASE("Equalizer: medios +9 dB sobem perto de 1,2 kHz") {
    vc::Equalizer e;
    set(e, "mid", 9.0f);
    prepare(e);
    REQUIRE_THAT(gainDbAt(e, 1200), WithinAbs(9.0, 0.3));
    REQUIRE(gainDbAt(e, 100) < 2.0);
}

TEST_CASE("Equalizer: corte de graves em 300 Hz derruba 75 Hz e preserva 3 kHz") {
    vc::Equalizer e;
    set(e, "lowcut", 300.0f);
    prepare(e);
    REQUIRE(gainDbAt(e, 75) < -30.0);
    REQUIRE_THAT(gainDbAt(e, 3000), WithinAbs(0.0, 0.3));
    REQUIRE_THAT(gainDbAt(e, 300), WithinAbs(-3.0, 1.0)); // frequencia de corte = -3 dB
}

TEST_CASE("Equalizer: corte de agudos em 3 kHz derruba 12 kHz e preserva 500 Hz") {
    vc::Equalizer e;
    set(e, "highcut", 3000.0f);
    prepare(e);
    REQUIRE(gainDbAt(e, 12000) < -30.0);
    REQUIRE_THAT(gainDbAt(e, 500), WithinAbs(0.0, 0.3));
    REQUIRE_THAT(gainDbAt(e, 3000), WithinAbs(-3.0, 1.0));
}

TEST_CASE("Equalizer: dois canais ficam independentes") {
    vc::Equalizer e;
    set(e, "lowcut", 1000.0f);
    prepare(e, 480, 2);
    auto l = sine(0.5f, 100, 4800), r = sine(0.5f, 5000, 4800);
    const auto rIn = r;
    for (size_t pos = 0; pos < l.size(); pos += 480) {
        float* ch[2] = {l.data() + pos, r.data() + pos};
        e.process(ch, 2, 480);
    }
    REQUIRE(rms(l.data() + 2400, 2400) < 0.01);                    // 100 Hz cortado
    REQUIRE_THAT(rms(r.data() + 2400, 2400), WithinAbs(rms(rIn.data() + 2400, 2400), 0.01)); // 5 kHz passa
}
