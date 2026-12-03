#include <vc_dsp/LoadMeter.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;

TEST_CASE("LoadMeter: carga = tempo gasto / duracao do bloco") {
    vc::LoadMeter m;
    // bloco de 480 amostras a 48 kHz = 10 ms; gastou 2 ms = 20%
    m.record(0.002, 480, 48000.0);
    auto s = m.read();
    REQUIRE_THAT(s.maxLoad, WithinAbs(0.2, 1e-6));
    REQUIRE_THAT(s.maxProcessMs, WithinAbs(2.0, 1e-6));
}

TEST_CASE("LoadMeter: guarda o pior bloco e a media desde a ultima leitura") {
    vc::LoadMeter m;
    m.record(0.001, 480, 48000.0); // 10%
    m.record(0.003, 480, 48000.0); // 30%
    auto s = m.read();
    REQUIRE_THAT(s.maxLoad, WithinAbs(0.3, 1e-6));
    REQUIRE_THAT(s.avgLoad, WithinAbs(0.2, 1e-6));
    REQUIRE(s.blocks == 2);
    auto vazio = m.read();
    REQUIRE(vazio.blocks == 0);
    REQUIRE(vazio.maxLoad == 0.0);
}

TEST_CASE("LoadMeter: ignora bloco invalido") {
    vc::LoadMeter m;
    m.record(0.001, 0, 48000.0);
    m.record(0.001, 480, 0.0);
    REQUIRE(m.read().blocks == 0);
}
