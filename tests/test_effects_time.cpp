#include "dsp_test_utils.h"

#include <vc_dsp/Effects.h>

#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace tu;

namespace {
std::vector<float> impulse(int n) {
    std::vector<float> x(static_cast<size_t>(n), 0.0f);
    x[0] = 1.0f;
    return x;
}
double energy(const std::vector<float>& x, int from, int to) {
    double s = 0;
    for (int i = from; i < to; ++i)
        s += static_cast<double>(x[static_cast<size_t>(i)]) * x[static_cast<size_t>(i)];
    return s;
}
} // namespace

TEST_CASE("Echo: um impulso volta no tempo certo e cai pela realimentacao") {
    vc::Echo e;
    set(e, "time", 100.0f);
    set(e, "feedback", 0.5f);
    set(e, "mix", 0.5f);
    set(e, "tone", 20000.0f);
    prepare(e);
    auto x = impulse(48000);
    run(e, x);
    REQUIRE_THAT(x[0], WithinAbs(1.0, 1e-6));    // som seco intacto
    REQUIRE_THAT(x[2400], WithinAbs(0.0, 1e-6)); // nada antes do tempo
    REQUIRE_THAT(x[4800], WithinAbs(0.5, 0.005));  // 1o eco = mistura
    REQUIRE_THAT(x[9600], WithinAbs(0.25, 0.005)); // 2o eco = mistura x realimentacao
    REQUIRE_THAT(x[14400], WithinAbs(0.125, 0.005));
}

TEST_CASE("Echo: sem realimentacao so existe um eco") {
    vc::Echo e;
    set(e, "time", 100.0f);
    set(e, "feedback", 0.0f);
    set(e, "mix", 0.5f);
    prepare(e);
    auto x = impulse(48000);
    run(e, x);
    REQUIRE(std::abs(x[9600]) < 1e-6f);
}

TEST_CASE("Echo: mistura zero nao altera o som") {
    vc::Echo e;
    set(e, "mix", 0.0f);
    prepare(e);
    auto x = noise(0.5f, 9600);
    const auto in = x;
    run(e, x);
    for (size_t i = 0; i < x.size(); ++i)
        REQUIRE(x[i] == in[i]);
}

TEST_CASE("Echo: 'tom' escurece os ecos seguintes (terceiro eco bem mais fraco)") {
    auto thirdEcho = [](float tone) {
        vc::Echo e;
        set(e, "time", 50.0f);
        set(e, "feedback", 0.6f);
        set(e, "mix", 1.0f);
        set(e, "tone", tone);
        prepare(e);
        auto x = impulse(24000);
        run(e, x);
        return energy(x, 7000, 8000); // 3o eco, em 3 x 50 ms = 7200 amostras
    };
    REQUIRE(thirdEcho(20000.0f) > 0.1);
    REQUIRE(thirdEcho(1500.0f) < 0.3 * thirdEcho(20000.0f));
}

TEST_CASE("Chorus: mistura zero nao altera o som") {
    vc::Chorus c;
    set(c, "mix", 0.0f);
    prepare(c);
    auto x = noise(0.5f, 9600);
    const auto in = x;
    run(c, x);
    for (size_t i = 0; i < x.size(); ++i)
        REQUIRE(x[i] == in[i]);
}

TEST_CASE("Chorus: sem profundidade e so um atraso fixo (amplitude preservada)") {
    vc::Chorus c;
    set(c, "depth", 0.0f);
    set(c, "mix", 1.0f);
    prepare(c);
    auto x = sine(0.5f, 1000, 48000);
    const auto in = x;
    run(c, x);
    REQUIRE_THAT(rms(x.data() + 24000, 24000) / rms(in.data() + 24000, 24000), WithinAbs(1.0, 0.02));
}

TEST_CASE("Chorus: com profundidade o som muda de verdade e continua estavel") {
    auto render = [](float depth) {
        vc::Chorus c;
        set(c, "depth", depth);
        set(c, "rate", 2.0f);
        set(c, "mix", 1.0f);
        prepare(c);
        auto x = sine(0.5f, 1000, 48000);
        run(c, x);
        return x;
    };
    const auto fixed = render(0.0f), moving = render(5.0f);
    double diff = 0;
    for (size_t i = 24000; i < fixed.size(); ++i)
        diff += std::pow(static_cast<double>(fixed[i]) - moving[i], 2);
    diff = std::sqrt(diff / 24000);
    REQUIRE(diff > 0.05);
    REQUIRE(allFinite(moving, 1.01f));
}

TEST_CASE("Flanger: com atraso fixo de 0,3 ms cria um vale (cancelamento) em 1666 Hz") {
    vc::Flanger f;
    set(f, "depth", 0.0f);
    set(f, "feedback", 0.0f);
    set(f, "mix", 0.5f);
    prepare(f);
    REQUIRE(gainDbAt(f, 1666.67) < -25.0);
    REQUIRE_THAT(gainDbAt(f, 3333.33), WithinAbs(0.0, 1.0)); // o pico do pente fica no dobro (+6 dB teorico menos interpolacao)
}

TEST_CASE("Flanger: mistura zero nao altera o som") {
    vc::Flanger f;
    set(f, "mix", 0.0f);
    prepare(f);
    auto x = noise(0.5f, 9600);
    const auto in = x;
    run(f, x);
    for (size_t i = 0; i < x.size(); ++i)
        REQUIRE(x[i] == in[i]);
}

TEST_CASE("Flanger: realimentacao no maximo continua estavel") {
    vc::Flanger f;
    set(f, "feedback", 0.9f);
    set(f, "depth", 1.0f);
    prepare(f);
    auto x = noise(0.5f, 96000);
    run(f, x);
    REQUIRE(allFinite(x, 20.0f));
}

TEST_CASE("Reverb: mistura zero nao altera o som") {
    vc::Reverb r;
    set(r, "mix", 0.0f);
    prepare(r);
    auto x = noise(0.5f, 9600);
    const auto in = x;
    run(r, x);
    for (size_t i = 0; i < x.size(); ++i)
        REQUIRE(x[i] == in[i]);
}

TEST_CASE("Reverb: impulso gera cauda que decai, e sala maior dura mais") {
    auto render = [](float size) {
        vc::Reverb r;
        set(r, "size", size);
        set(r, "mix", 1.0f);
        prepare(r);
        auto x = impulse(96000);
        run(r, x);
        return x;
    };
    const auto small = render(0.3f), big = render(0.9f);
    const double early = energy(big, 4800, 14400);    // 0,1 a 0,3 s
    const double late = energy(big, 57600, 67200);    // 1,2 a 1,4 s
    REQUIRE(early > 1e-6);
    REQUIRE(late < early);
    REQUIRE(energy(big, 48000, 96000) > 3.0 * energy(small, 48000, 96000)); // cauda depois de 1 s
}

TEST_CASE("Reverb: entrada continua nao explode com tudo no maximo") {
    vc::Reverb r;
    set(r, "size", 1.0f);
    set(r, "damping", 0.0f);
    set(r, "mix", 1.0f);
    prepare(r, 480, 2);
    auto l = noise(0.5f, 96000, 1), rr = noise(0.5f, 96000, 2);
    for (size_t pos = 0; pos < l.size(); pos += 480) {
        float* ch[2] = {l.data() + pos, rr.data() + pos};
        r.process(ch, 2, 480);
    }
    REQUIRE(allFinite(l, 10.0f));
    REQUIRE(allFinite(rr, 10.0f));
}
