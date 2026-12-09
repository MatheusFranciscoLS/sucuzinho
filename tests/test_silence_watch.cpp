#include <catch2/catch_test_macros.hpp>
#include <vc_core/SilenceWatch.h>

TEST_CASE("SilenceWatch: voz ou ruido de sala nunca acusa silencio") {
    vc::SilenceWatch w(5);
    for (int i = 0; i < 60; ++i)
        REQUIRE_FALSE(w.update(i % 2 ? 0.2f : 0.0004f, true)); // 0,0004 = -68 dBFS, ruido de quarto
}

TEST_CASE("SilenceWatch: acusa depois de N segundos de zero digital") {
    vc::SilenceWatch w(5);
    for (int i = 1; i < 5; ++i)
        REQUIRE_FALSE(w.update(0.0f, true));
    REQUIRE(w.update(0.0f, true)); // quinta leitura seguida
    REQUIRE(w.update(0.0f, true)); // continua acusando
    REQUIRE(w.silentSeconds() == 6);
}

TEST_CASE("SilenceWatch: um som no meio zera a contagem") {
    vc::SilenceWatch w(3);
    w.update(0.0f, true);
    w.update(0.0f, true);
    REQUIRE_FALSE(w.update(0.01f, true));
    REQUIRE(w.silentSeconds() == 0);
    REQUIRE_FALSE(w.update(0.0f, true));
}

TEST_CASE("SilenceWatch: audio parado nao conta e zera") {
    vc::SilenceWatch w(2);
    w.update(0.0f, true);
    REQUIRE_FALSE(w.update(0.0f, false));
    REQUIRE(w.silentSeconds() == 0);
    REQUIRE_FALSE(w.update(0.0f, true));
}

TEST_CASE("SilenceWatch: limite minimo e 1") {
    vc::SilenceWatch w(0);
    REQUIRE(w.update(0.0f, true));
}
