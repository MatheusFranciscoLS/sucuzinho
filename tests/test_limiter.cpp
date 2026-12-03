#include "dsp_test_utils.h"

#include <catch2/catch_approx.hpp>

#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <vc_dsp/Limiter.h>

#include <algorithm>
#include <cmath>

using namespace tu;

namespace {
float peakOf(const std::vector<float>& x, size_t from = 0) {
    float p = 0;
    for (size_t i = from; i < x.size(); ++i)
        p = std::max(p, std::abs(x[i]));
    return p;
}
} // namespace

TEST_CASE("Limitador: nenhum pico passa do teto, mesmo com ruido muito alto e rajadas") {
    vc::Limiter lim;
    lim.prepare(kSr);
    lim.setCeilingDb(-3.0f);
    const float ceiling = std::pow(10.0f, -3.0f / 20.0f);
    auto x = noise(4.0f, 48000);                      // pico ~ +12 dBFS
    auto burst = sine(8.0f, 440.0, 4800);             // rajada de +18 dBFS no meio de silencio
    x.insert(x.end(), 9600, 0.0f);
    x.insert(x.end(), burst.begin(), burst.end());
    lim.process(x.data(), static_cast<int>(x.size()));
    REQUIRE(peakOf(x) <= ceiling + 1e-5f);
}

TEST_CASE("Limitador: sinal abaixo do teto passa sem mudar de volume (so atrasa)") {
    vc::Limiter lim;
    lim.prepare(kSr);
    lim.setCeilingDb(-1.0f);
    auto x = sine(0.3f, 1000.0, 48000);
    const auto orig = x;
    lim.process(x.data(), static_cast<int>(x.size()));
    const int d = lim.latencySamples();
    REQUIRE(d > 0);
    for (size_t i = static_cast<size_t>(d) + 100; i < x.size(); ++i)
        REQUIRE(x[i] == Catch::Approx(orig[i - static_cast<size_t>(d)]).margin(1e-6));
}

TEST_CASE("Limitador: volta ao ganho 1 depois da rajada (release)") {
    vc::Limiter lim;
    lim.prepare(kSr);
    lim.setCeilingDb(-6.0f);
    auto x = sine(2.0f, 300.0, 4800);
    auto quiet = sine(0.1f, 300.0, 48000);
    x.insert(x.end(), quiet.begin(), quiet.end());
    lim.process(x.data(), static_cast<int>(x.size()));
    // 0,8 s depois da rajada a parte calma saiu com o mesmo volume de entrada (0,1 de pico)
    REQUIRE(peakOf(std::vector<float>(x.end() - 4800, x.end())) == Catch::Approx(0.1f).margin(0.002f));
}

TEST_CASE("Limitador: informa a reducao maxima e zera depois da leitura") {
    vc::Limiter lim;
    lim.prepare(kSr);
    lim.setCeilingDb(-6.0f);
    auto x = sine(1.0f, 440.0, 4800); // pico 0 dBFS: precisa baixar ~6 dB
    lim.process(x.data(), static_cast<int>(x.size()));
    REQUIRE(lim.takeReductionDb() == Catch::Approx(6.0f).margin(0.3f));
    REQUIRE(lim.takeReductionDb() == 0.0f);
}
