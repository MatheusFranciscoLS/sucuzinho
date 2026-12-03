#include "dsp_test_utils.h"

#include <vc_dsp/PitchFormant.h>

#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace tu;

namespace {
std::vector<float> render(vc::PitchFormant& p, std::vector<float> x) {
    run(p, x);
    return x;
}

// Voz sintetica: trem de impulsos a f0 passando por 3 ressonadores (formantes de um "a").
std::vector<float> vowel(double f0, int n) {
    std::vector<float> out(static_cast<size_t>(n), 0.0f);
    const double formant[3] = {700, 1220, 2600}, bw[3] = {90, 110, 160};
    for (int k = 0; k < 3; ++k) {
        const double r = std::exp(-std::numbers::pi * bw[k] / kSr), a1 = 2 * r * std::cos(2 * std::numbers::pi * formant[k] / kSr),
                     a2 = -r * r;
        double y1 = 0, y2 = 0, nextPulse = 0;
        for (int i = 0; i < n; ++i) {
            double in = 0;
            if (i >= nextPulse) {
                in = 1.0;
                nextPulse += kSr / f0;
            }
            const double y = in + a1 * y1 + a2 * y2;
            y2 = y1;
            y1 = y;
            out[static_cast<size_t>(i)] += static_cast<float>(y * (1.0 - r));
        }
    }
    return out;
}

// Centro de massa do espectro (Hz), somando as energias nos harmonicos de f0.
double centroid(const float* x, int n, double f0) {
    double num = 0, den = 0;
    for (int k = 1; k * f0 < 6000; ++k) {
        const double a = amplitudeAt(x, n, k * f0);
        num += k * f0 * a * a;
        den += a * a;
    }
    return num / den;
}
// Maior amplitude numa faixa de +-1,5 % em torno de f (a janela curta de 50 ms erra a frequência de um tom puro em até ~1 %).
double peakNear(const float* x, int n, double f) {
    double best = 0;
    for (double g = f * 0.985; g <= f * 1.015; g += f * 0.0015)
        best = std::max(best, amplitudeAt(x, n, g));
    return best;
}
} // namespace

TEST_CASE("PitchFormant: +12 semitons transforma 220 Hz em 440 Hz (timbre acompanha o tom)") {
    vc::PitchFormant p;
    set(p, "pitch", 12.0f);
    set(p, "keep", 0.0f);
    prepare(p);
    const auto y = render(p, sine(0.5f, 220, 96000));
    const float* t = y.data() + 72000;
    REQUIRE(peakNear(t, 24000, 440) > 0.4); // volume preservado (entrada 0.5)
    REQUIRE(amplitudeAt(t, 24000, 220) < 0.05);
}

TEST_CASE("PitchFormant: -12 semitons transforma 440 Hz em 220 Hz (timbre acompanha o tom)") {
    vc::PitchFormant p;
    set(p, "pitch", -12.0f);
    set(p, "keep", 0.0f);
    prepare(p);
    const auto y = render(p, sine(0.5f, 440, 96000));
    const float* t = y.data() + 72000;
    REQUIRE(peakNear(t, 24000, 220) > 0.4);
    REQUIRE(amplitudeAt(t, 24000, 440) < 0.05);
}

TEST_CASE("PitchFormant: com 'manter timbre' o tom tambem muda certo (volume cai, limitacao conhecida)") {
    vc::PitchFormant p; // padrao: manter timbre ligado
    set(p, "pitch", 7.0f);
    prepare(p);
    const auto y = render(p, sine(0.5f, 330, 96000));
    const float* t = y.data() + 72000;
    const double f = 330.0 * std::pow(2.0, 7.0 / 12.0);
    REQUIRE(peakNear(t, 24000, f) > 0.5 * 0.25); // medido: ~0.30, perda de ate ~9 dB; piso de -12 dB
    REQUIRE(amplitudeAt(t, 24000, 330) < 0.05);
}

TEST_CASE("PitchFormant: 'manter timbre' segura o timbre mais perto do original do que deixar acompanhar") {
    const double f0 = 200.0; // com a janela de 50 ms, vozes sintéticas abaixo de ~150 Hz perdem o efeito de timbre
    const auto in = vowel(f0, 144000);
    auto centroidAfter = [&](float keep) {
        vc::PitchFormant p;
        set(p, "pitch", 5.0f);
        set(p, "keep", keep);
        prepare(p);
        const auto y = render(p, in);
        return centroid(y.data() + 96000, 48000, f0 * std::pow(2.0, 5.0 / 12.0));
    };
    const double base = centroid(in.data() + 96000, 48000, f0);
    const double follow = centroidAfter(0.0f), keep = centroidAfter(1.0f);
    INFO("centroides: original " << base << " Hz, acompanha " << follow << " Hz, mantem " << keep << " Hz");
    REQUIRE(follow > 1.05 * base);    // sem correcao, o timbre sobe junto com o tom
    REQUIRE(keep < 0.9 * follow);     // com correcao, sobe bem menos
}

TEST_CASE("PitchFormant: tudo em zero preserva o tom") {
    vc::PitchFormant p;
    prepare(p);
    const auto y = render(p, sine(0.5f, 300, 96000));
    REQUIRE(amplitudeAt(y.data() + 72000, 24000, 300) > 0.45);
}

TEST_CASE("PitchFormant: informa latencia maior que zero e menor que 300 ms") {
    vc::PitchFormant p;
    prepare(p);
    REQUIRE(p.latencySamples() > 0);
    REQUIRE(p.latencySamples() < 0.07 * kSr); // janela de 50 ms
}

TEST_CASE("PitchFormant: formant move o timbre sem mudar o tom") {
    const double f0 = 125.0;
    const auto in = vowel(f0, 144000);
    auto measure = [&](float formantSt) {
        vc::PitchFormant p;
        set(p, "formant", formantSt);
        prepare(p);
        const auto y = render(p, in);
        const float* t = y.data() + 96000;
        return std::pair{centroid(t, 48000, f0), amplitudeAt(t, 48000, f0)};
    };
    const auto base = measure(0.0f), up = measure(6.0f), down = measure(-6.0f);
    INFO("centroides: -6st " << down.first << " Hz, 0st " << base.first << " Hz, +6st " << up.first << " Hz");
    REQUIRE(up.first > 1.15 * base.first);
    REQUIRE(down.first < 0.87 * base.first);
    // o tom (125 Hz) continua presente nos tres casos
    REQUIRE(up.second > 0.1 * base.second);
    REQUIRE(down.second > 0.1 * base.second);
}

TEST_CASE("PitchFormant: nao produz NaN nem estoura com ruido") {
    vc::PitchFormant p;
    set(p, "pitch", 12.0f);
    set(p, "formant", -12.0f);
    prepare(p);
    REQUIRE(allFinite(render(p, noise(0.8f, 96000)), 10.0f));
}

