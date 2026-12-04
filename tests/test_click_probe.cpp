#include <vc_dsp/ClickProbe.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

namespace {
constexpr double kRate = 48000.0;

std::vector<float> silence(int n) { return std::vector<float>(static_cast<std::size_t>(n), 0.0f); }

void addAt(std::vector<float>& x, const std::vector<float>& c, int at, float gain = 1.0f) {
    for (std::size_t i = 0; i < c.size(); ++i)
        x[static_cast<std::size_t>(at) + i] += c[i] * gain;
}
} // namespace

TEST_CASE("makeClick: tem 3 ms, termina em zero e tem energia") {
    const auto c = vc::makeClick(kRate);
    REQUIRE(c.size() == 144);
    REQUIRE(std::abs(c.front()) < 1e-6f);
    REQUIRE(std::abs(c.back()) < 1e-3f);
    float peak = 0;
    for (float v : c) peak = std::max(peak, std::abs(v));
    REQUIRE(peak > 0.2f);
}

TEST_CASE("findClick: acha o clique no silencio, na posicao certa") {
    const auto c = vc::makeClick(kRate);
    auto x = silence(48000);
    addAt(x, c, 12345);
    const auto r = vc::findClick(x.data(), static_cast<int>(x.size()), c);
    REQUIRE(r.index == 12345);
    REQUIRE(r.score > 0.9f);
}

TEST_CASE("findClick: nao acha nada quando so ha silencio") {
    const auto c = vc::makeClick(kRate);
    const auto x = silence(48000);
    REQUIRE(vc::findClick(x.data(), static_cast<int>(x.size()), c).index == -1);
}

TEST_CASE("findClick: acha o clique mesmo com uma voz (tom grave forte) tocando junto") {
    const auto c = vc::makeClick(kRate);
    std::vector<float> x(48000);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.6f * std::sin(2.0f * std::numbers::pi_v<float> * 180.0f * static_cast<float>(i) / 48000.0f);
    addAt(x, c, 20000, 0.5f);
    const auto r = vc::findClick(x.data(), static_cast<int>(x.size()), c);
    REQUIRE(std::abs(r.index - 20000) <= 1);
}

TEST_CASE("findClick: uma voz sem clique nao e confundida com o clique") {
    const auto c = vc::makeClick(kRate);
    std::vector<float> x(48000);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.5f * std::sin(2.0f * std::numbers::pi_v<float> * 440.0f * static_cast<float>(i) / 48000.0f);
    REQUIRE(vc::findClick(x.data(), static_cast<int>(x.size()), c).index == -1);
}

TEST_CASE("findClick: clique cortado no fim do buffer nao e aceito") {
    const auto c = vc::makeClick(kRate);
    auto x = silence(1000);
    // so os primeiros 50 pontos do clique cabem
    for (int i = 0; i < 50; ++i)
        x[static_cast<std::size_t>(950 + i)] = c[static_cast<std::size_t>(i)];
    REQUIRE(vc::findClick(x.data(), 1000, c).index == -1);
}
