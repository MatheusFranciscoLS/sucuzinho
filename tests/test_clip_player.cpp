#include "dsp_test_utils.h"

#include <catch2/catch_approx.hpp>
#include <vc_dsp/ClipPlayer.h>

#include <memory>

namespace {
std::unique_ptr<vc::Clip> makeClip(float value, std::size_t n, float gain = 1.0f) {
    auto c = std::make_unique<vc::Clip>();
    c->samples.assign(n, value);
    c->gain = gain;
    return c;
}
double sum(const std::vector<float>& x) {
    double s = 0;
    for (float v : x)
        s += v;
    return s;
}
} // namespace

TEST_CASE("Soundboard: toca o trecho inteiro, soma ao sinal e para sozinho") {
    vc::ClipPlayer p;
    p.setClip(3, makeClip(0.25f, 1000));
    std::vector<float> out(512, 0.1f);
    p.mixInto(out.data(), 512);                 // sem disparo: nada muda
    REQUIRE(out[0] == Catch::Approx(0.1f));
    REQUIRE_FALSE(p.playing(3));

    p.trigger(3);
    out.assign(512, 0.1f);
    p.mixInto(out.data(), 512);
    REQUIRE(out[0] == Catch::Approx(0.35f));     // soma ao que ja estava la
    REQUIRE(out[511] == Catch::Approx(0.35f));
    REQUIRE(p.playing(3));
    out.assign(1024, 0.0f);
    p.mixInto(out.data(), 1024);                 // restam 488 amostras
    REQUIRE(out[487] == Catch::Approx(0.25f));
    REQUIRE(out[488] == 0.0f);
    REQUIRE_FALSE(p.playing(3));
}

TEST_CASE("Soundboard: disparar de novo recomeca; slot vazio nao faz nada; volume do trecho e o geral valem") {
    vc::ClipPlayer p;
    p.setClip(0, makeClip(1.0f, 100, 0.5f));
    p.setMasterGain(0.5f);
    p.trigger(0);
    std::vector<float> out(60, 0.0f);
    p.mixInto(out.data(), 60);
    REQUIRE(out[0] == Catch::Approx(0.25f));
    p.trigger(0); // recomeca: toca 100 de novo, nao 40 que restavam
    out.assign(200, 0.0f);
    p.mixInto(out.data(), 200);
    REQUIRE(sum(out) == Catch::Approx(100 * 0.25).margin(1e-3));
    p.trigger(5); // sem trecho
    out.assign(10, 0.0f);
    p.mixInto(out.data(), 10);
    REQUIRE(sum(out) == 0.0);
}

TEST_CASE("Soundboard: varios sons ao mesmo tempo somam; parar tudo faz fade curto e silencia") {
    vc::ClipPlayer p;
    p.setClip(1, makeClip(0.1f, 48000));
    p.setClip(2, makeClip(0.2f, 48000));
    p.trigger(1);
    p.trigger(2);
    std::vector<float> out(480, 0.0f);
    p.mixInto(out.data(), 480);
    REQUIRE(out[100] == Catch::Approx(0.3f));
    p.stopAll();
    out.assign(480, 0.0f);
    p.mixInto(out.data(), 480);
    REQUIRE(out[0] > 0.2f);          // comeca do volume cheio (sem corte seco)
    REQUIRE(out[300] == 0.0f);       // ja no silencio (fade ~256 amostras)
    REQUIRE_FALSE(p.playing(1));
    REQUIRE_FALSE(p.playing(2));
}

TEST_CASE("Soundboard: trocar o trecho enquanto toca e seguro (o antigo e aposentado, nao liberado)") {
    vc::ClipPlayer p;
    p.setClip(0, makeClip(0.5f, 4800));
    p.trigger(0);
    std::vector<float> out(100, 0.0f);
    p.mixInto(out.data(), 100);
    p.setClip(0, makeClip(0.1f, 4800)); // o antigo ainda esta tocando
    p.collectGarbage();                 // aposentado ha pouco: nao libera
    out.assign(100, 0.0f);
    p.mixInto(out.data(), 100);         // continua tocando o antigo sem problema
    REQUIRE(out[0] == Catch::Approx(0.5f));
    p.setClip(0, nullptr);
    REQUIRE_FALSE(p.hasClip(0));
}
