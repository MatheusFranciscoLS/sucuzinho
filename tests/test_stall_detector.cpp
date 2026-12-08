#include <catch2/catch_test_macros.hpp>
#include <vc_core/StallDetector.h>

TEST_CASE("StallDetector: contador que avanca nunca acusa parada") {
    vc::StallDetector d(2);
    for (unsigned long long c = 1; c <= 20; ++c)
        REQUIRE_FALSE(d.update(c * 100));
}

TEST_CASE("StallDetector: acusa depois de N leituras iguais seguidas") {
    vc::StallDetector d(2);
    REQUIRE_FALSE(d.update(500)); // primeira leitura so guarda
    REQUIRE_FALSE(d.update(500)); // 1 igual
    REQUIRE(d.update(500));       // 2 iguais: parou
}

TEST_CASE("StallDetector: um avanco no meio zera a contagem") {
    vc::StallDetector d(3);
    d.update(10);
    REQUIRE_FALSE(d.update(10));
    REQUIRE_FALSE(d.update(10));
    REQUIRE_FALSE(d.update(11)); // voltou a andar
    REQUIRE_FALSE(d.update(11));
    REQUIRE_FALSE(d.update(11));
    REQUIRE(d.update(11));
}

TEST_CASE("StallDetector: reset esquece o passado (dispositivo reaberto)") {
    vc::StallDetector d(2);
    d.update(7);
    d.update(7);
    REQUIRE(d.update(7));
    d.reset();
    REQUIRE_FALSE(d.update(7)); // contador novo pode comecar em qualquer valor
    REQUIRE_FALSE(d.update(7));
    REQUIRE(d.update(7));
}

TEST_CASE("StallDetector: limite 1 acusa na primeira repeticao") {
    vc::StallDetector d(1);
    REQUIRE_FALSE(d.update(3));
    REQUIRE(d.update(3));
}
