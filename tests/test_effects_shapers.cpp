#include "dsp_test_utils.h"

#include <vc_dsp/Effects.h>

#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace tu;

namespace {
double thirdHarmonicRatio(vc::Distortion& d, float amp) {
    auto x = sine(amp, 200, 48000);
    run(d, x);
    const double h1 = amplitudeAt(x.data() + 24000, 24000, 200), h3 = amplitudeAt(x.data() + 24000, 24000, 600);
    return h3 / h1;
}
} // namespace

TEST_CASE("Distortion: ganho baixo mal distorce, ganho alto gera harmonicos") {
    vc::Distortion low, high;
    for (auto* d : {&low, &high}) {
        set(*d, "tone", 12000.0f);
        set(*d, "level", 0.0f);
    }
    set(low, "drive", 0.0f);
    set(high, "drive", 30.0f);
    prepare(low);
    prepare(high);
    REQUIRE(thirdHarmonicRatio(low, 0.1f) < 0.01);
    REQUIRE(thirdHarmonicRatio(high, 0.1f) > 0.2);
}

TEST_CASE("Distortion: tipo duro limita o pico ao nivel de saida") {
    vc::Distortion d;
    set(d, "type", 1.0f);
    set(d, "drive", 40.0f);
    set(d, "tone", 12000.0f);
    set(d, "level", -6.0f);
    prepare(d);
    auto x = sine(0.5f, 200, 48000);
    run(d, x);
    float peak = 0;
    for (size_t i = 24000; i < x.size(); ++i)
        peak = std::max(peak, std::abs(x[i]));
    // 10^(-6/20) = 0.501; o filtro de tom (passa-baixa) faz um pequeno sobressinal nas quinas do quadrado
    REQUIRE(peak > 0.49f);
    REQUIRE(peak < 0.60f);
}

TEST_CASE("Distortion: 'tom' baixo escurece o resultado") {
    vc::Distortion dark, bright;
    for (auto* d : {&dark, &bright}) {
        set(*d, "drive", 0.0f);
        set(*d, "level", 0.0f);
    }
    set(dark, "tone", 500.0f);
    set(bright, "tone", 12000.0f);
    prepare(dark);
    prepare(bright);
    REQUIRE(gainDbAt(bright, 4000) - gainDbAt(dark, 4000) > 25.0);
}

TEST_CASE("Distortion: os tres tipos ficam limitados e estaveis") {
    for (float type : {0.0f, 1.0f, 2.0f}) {
        vc::Distortion d;
        set(d, "type", type);
        set(d, "drive", 40.0f);
        set(d, "level", 6.0f);
        prepare(d);
        auto x = noise(1.0f, 48000);
        run(d, x);
        REQUIRE(allFinite(x, 3.0f)); // 1.0 x 2 (nivel +6 dB) + folga do filtro
    }
}

TEST_CASE("Modulation anel: 1000 Hz x 300 Hz vira 700 Hz e 1300 Hz (sem o 1000 original)") {
    vc::Modulation m;
    set(m, "type", 0.0f);
    set(m, "freq", 300.0f);
    set(m, "depth", 1.0f);
    prepare(m);
    auto x = sine(0.8f, 1000, 48000);
    run(m, x);
    const float* t = x.data() + 24000;
    REQUIRE_THAT(amplitudeAt(t, 24000, 700), WithinAbs(0.4, 0.02));
    REQUIRE_THAT(amplitudeAt(t, 24000, 1300), WithinAbs(0.4, 0.02));
    REQUIRE(amplitudeAt(t, 24000, 1000) < 0.02);
}

TEST_CASE("Modulation anel: profundidade zero nao altera o som") {
    vc::Modulation m;
    set(m, "type", 0.0f);
    set(m, "depth", 0.0f);
    prepare(m);
    auto x = noise(0.5f, 9600);
    const auto in = x;
    run(m, x);
    for (size_t i = 0; i < x.size(); ++i)
        REQUIRE_THAT(x[i], WithinAbs(in[i], 1e-6));
}

TEST_CASE("Modulation tremolo: volume oscila entre quase zero e cheio na frequencia pedida") {
    vc::Modulation m;
    set(m, "type", 1.0f);
    set(m, "freq", 5.0f);
    set(m, "depth", 1.0f);
    prepare(m);
    auto x = sine(0.5f, 1000, 48000);
    run(m, x);
    double lo = 1e9, hi = 0;
    for (int w = 0; w + 480 <= 48000; w += 480) { // janelas de 10 ms
        const double r = rms(x.data() + w, 480);
        lo = std::min(lo, r);
        hi = std::max(hi, r);
    }
    REQUIRE(lo < 0.03 * hi);
    REQUIRE_THAT(hi, WithinAbs(0.5 / std::sqrt(2.0), 0.01));
}
