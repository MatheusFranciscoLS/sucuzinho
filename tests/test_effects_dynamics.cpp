#include "dsp_test_utils.h"

#include <vc_dsp/Effects.h>

#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace tu;

TEST_CASE("Volume: -6.02 dB divide a amplitude por 2") {
    vc::Volume v;
    set(v, "gain", -6.0206f);
    prepare(v);
    REQUIRE_THAT(gainDbAt(v, 1000), WithinAbs(-6.0206, 0.01));
}

TEST_CASE("Volume: no minimo vira silencio total") {
    vc::Volume v;
    set(v, "gain", -60.0f);
    prepare(v);
    auto x = sine(0.5f, 440, 4800);
    run(v, x);
    REQUIRE(rms(x.data(), 4800) == 0.0);
}

TEST_CASE("Volume: mudanca de ganho e suave, sem degrau") {
    vc::Volume v;
    prepare(v); // 0 dB
    set(v, "gain", -20.0f);
    std::vector<float> x(480, 1.0f); // corrente continua: um degrau seria visivel
    run(v, x);
    REQUIRE_THAT(x[0], WithinAbs(1.0, 0.01));
    float maxStep = 0;
    for (size_t i = 1; i < x.size(); ++i)
        maxStep = std::max(maxStep, std::abs(x[i] - x[i - 1]));
    REQUIRE(maxStep < 0.01f);
    std::vector<float> y(96000, 1.0f); // depois de 2 s chegou no alvo
    run(v, y);
    REQUIRE_THAT(y.back(), WithinAbs(0.1, 0.001));
}

TEST_CASE("NoiseGate: som alto passa, som baixo some depois da liberacao") {
    vc::NoiseGate g;
    set(g, "threshold", -40.0f);
    set(g, "attack", 1.0f);
    set(g, "release", 100.0f);
    set(g, "range", -80.0f);
    prepare(g);
    auto loud = sine(0.5f, 440, 24000);
    auto quiet = sine(0.001f, 440, 48000); // -60 dBFS
    const auto loudIn = loud, quietIn = quiet;
    run(g, loud);
    run(g, quiet);
    REQUIRE_THAT(db(rms(loud.data() + 12000, 12000) / rms(loudIn.data() + 12000, 12000)), WithinAbs(0.0, 0.3));
    REQUIRE(db(rms(quiet.data() + 24000, 24000) / rms(quietIn.data() + 24000, 24000)) < -60.0);
}

TEST_CASE("NoiseGate: 'reducao' limita o quanto o som e abaixado") {
    vc::NoiseGate g;
    set(g, "threshold", -40.0f);
    set(g, "release", 50.0f);
    set(g, "range", -20.0f);
    prepare(g);
    auto loud = sine(0.5f, 440, 24000);
    auto quiet = sine(0.001f, 440, 48000);
    const auto quietIn = quiet;
    run(g, loud);
    run(g, quiet);
    REQUIRE_THAT(db(rms(quiet.data() + 24000, 24000) / rms(quietIn.data() + 24000, 24000)), WithinAbs(-20.0, 1.0));
}

TEST_CASE("NoiseGate: reabre rapido quando a voz volta") {
    vc::NoiseGate g;
    set(g, "threshold", -40.0f);
    set(g, "attack", 1.0f);
    prepare(g);
    auto silence = sine(0.0005f, 440, 24000);
    auto voice = sine(0.5f, 440, 4800);
    run(g, silence);
    const auto in = voice;
    run(g, voice);
    // depois de 50 ms a voz ja esta quase inteira
    REQUIRE_THAT(db(rms(voice.data() + 2400, 2400) / rms(in.data() + 2400, 2400)), WithinAbs(0.0, 1.0));
}

TEST_CASE("Compressor: abaixo do limiar nao mexe no som") {
    vc::Compressor c;
    set(c, "threshold", -20.0f);
    prepare(c);
    REQUIRE_THAT(gainDbAt(c, 440, 0.01f), WithinAbs(0.0, 0.2)); // -43 dBFS de pico
}

TEST_CASE("Compressor: acima do limiar segue a conta limiar + (nivel - limiar) / razao") {
    vc::Compressor c;
    set(c, "threshold", -20.0f);
    set(c, "ratio", 4.0f);
    set(c, "attack", 10.0f);
    set(c, "release", 120.0f);
    prepare(c);
    auto x = sine(0.5f, 440, 72000);
    run(c, x);
    // entrada: pico 0.5 = RMS -9.03 dBFS; esperado: -20 + (-9.03 + 20) / 4 = -17.26 dBFS
    const double outDb = db(rms(x.data() + 48000, 24000));
    REQUIRE_THAT(outDb, WithinAbs(-17.26, 0.5));
}

TEST_CASE("Compressor: ganho de compensacao soma ao final") {
    vc::Compressor a, b;
    for (auto* c : {&a, &b}) {
        set(*c, "threshold", -20.0f);
        set(*c, "ratio", 4.0f);
    }
    set(b, "makeup", 6.0f);
    prepare(a);
    prepare(b);
    REQUIRE_THAT(gainDbAt(b, 440, 0.5f) - gainDbAt(a, 440, 0.5f), WithinAbs(6.0, 0.2));
}

TEST_CASE("Compressor: razao 1 nao comprime") {
    vc::Compressor c;
    set(c, "threshold", -30.0f);
    set(c, "ratio", 1.0f);
    prepare(c);
    REQUIRE_THAT(gainDbAt(c, 440, 0.5f), WithinAbs(0.0, 0.2));
}
