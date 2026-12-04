#include <vc_dsp/ClipCounter.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using Catch::Matchers::WithinAbs;

namespace {
void push(vc::ClipCounter& c, const std::vector<float>& mono) {
    const float* ch[1] = {mono.data()};
    c.push(ch, 1, static_cast<int>(mono.size()));
}
} // namespace

TEST_CASE("ClipCounter: sinal normal nao conta estouro e guarda o pico") {
    vc::ClipCounter c;
    push(c, std::vector<float>(480, 0.3f));
    REQUIRE(c.events() == 0);
    REQUIRE_THAT(c.sessionPeak(), WithinAbs(0.3f, 1e-6));
}

TEST_CASE("ClipCounter: uma amostra isolada no teto nao e estouro (pico alto nao e clipping)") {
    vc::ClipCounter c;
    std::vector<float> b(480, 0.1f);
    b[100] = 1.0f;
    push(c, b);
    REQUIRE(c.events() == 0);
    REQUIRE_THAT(c.sessionPeak(), WithinAbs(1.0f, 1e-6));
}

TEST_CASE("ClipCounter: uma sequencia de amostras no teto e um estouro, contado uma vez") {
    vc::ClipCounter c;
    std::vector<float> b(480, 0.1f);
    for (int i = 200; i < 230; ++i)
        b[static_cast<std::size_t>(i)] = (i % 2 ? 1.0f : -1.0f);
    push(c, b);
    REQUIRE(c.events() == 1);
}

TEST_CASE("ClipCounter: dois trechos separados sao dois estouros") {
    vc::ClipCounter c;
    std::vector<float> b(480, 0.1f);
    for (int i = 50; i < 60; ++i) b[static_cast<std::size_t>(i)] = 1.0f;
    for (int i = 300; i < 310; ++i) b[static_cast<std::size_t>(i)] = -1.0f;
    push(c, b);
    REQUIRE(c.events() == 2);
}

TEST_CASE("ClipCounter: a sequencia que atravessa dois blocos conta uma vez so") {
    vc::ClipCounter c;
    std::vector<float> a(480, 0.1f), b(480, 0.1f);
    for (int i = 470; i < 480; ++i) a[static_cast<std::size_t>(i)] = 1.0f;
    for (int i = 0; i < 10; ++i) b[static_cast<std::size_t>(i)] = 1.0f;
    push(c, a);
    push(c, b);
    REQUIRE(c.events() == 1);
}

TEST_CASE("ClipCounter: reset zera contagem e pico") {
    vc::ClipCounter c;
    push(c, std::vector<float>(480, 1.0f));
    REQUIRE(c.events() == 1);
    c.reset();
    REQUIRE(c.events() == 0);
    REQUIRE_THAT(c.sessionPeak(), WithinAbs(0.0f, 1e-9));
}

TEST_CASE("ClipCounter: cada canal tem a sua propria sequencia") {
    vc::ClipCounter c;
    // dois canais, cada um com amostras isoladas no teto em posicoes alternadas: nenhum canal tem sequencia
    std::vector<float> l(480, 0.1f), r(480, 0.1f);
    for (int i = 0; i < 480; i += 2) { l[static_cast<std::size_t>(i)] = 1.0f; r[static_cast<std::size_t>(i + 1)] = 1.0f; }
    const float* ch[2] = {l.data(), r.data()};
    c.push(ch, 2, 480);
    REQUIRE(c.events() == 0);
}
