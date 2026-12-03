#include <vc_dsp/LevelMeter.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;

namespace {
std::vector<float> sine(float amplitude, float freqHz, float sampleRate, int n) {
    std::vector<float> out(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        out[static_cast<size_t>(i)] =
            amplitude * std::sin(2.0f * std::numbers::pi_v<float> * freqHz * static_cast<float>(i) / sampleRate);
    return out;
}
} // namespace

TEST_CASE("measureBlock: silencio da pico e RMS zero") {
    std::vector<float> zeros(480, 0.0f);
    auto lv = vc::measureBlock(zeros.data(), static_cast<int>(zeros.size()));
    REQUIRE(lv.peak == 0.0f);
    REQUIRE(lv.rms == 0.0f);
}

TEST_CASE("measureBlock: senoide de amplitude 0.5 tem pico 0.5 e RMS 0.5/sqrt(2)") {
    // 1000 Hz a 48 kHz, 4800 amostras = 100 ciclos inteiros
    auto s = sine(0.5f, 1000.0f, 48000.0f, 4800);
    auto lv = vc::measureBlock(s.data(), static_cast<int>(s.size()));
    REQUIRE_THAT(lv.peak, WithinAbs(0.5, 1e-3));
    REQUIRE_THAT(lv.rms, WithinAbs(0.5 / std::sqrt(2.0), 1e-3));
}

TEST_CASE("measureBlock: pico usa valor absoluto") {
    std::vector<float> v{0.1f, -0.9f, 0.3f};
    REQUIRE_THAT(vc::measureBlock(v.data(), 3).peak, WithinAbs(0.9, 1e-6));
}

TEST_CASE("gainToDecibels: 1.0 = 0 dB, 0.5 ~ -6 dB, zero vira o piso") {
    REQUIRE_THAT(vc::gainToDecibels(1.0f), WithinAbs(0.0, 1e-4));
    REQUIRE_THAT(vc::gainToDecibels(0.5f), WithinAbs(-6.0206, 1e-3));
    REQUIRE(vc::gainToDecibels(0.0f) == vc::kMinDecibels);
}

TEST_CASE("LevelMeter: guarda o maior pico ate alguem ler (leitura zera)") {
    vc::LevelMeter m;
    std::vector<float> a{0.2f, -0.4f};
    std::vector<float> b{0.1f, 0.3f};
    const float* chA[] = {a.data()};
    const float* chB[] = {b.data()};
    m.push(chA, 1, 2);
    m.push(chB, 1, 2);
    auto r = m.read();
    REQUIRE_THAT(r.peak, WithinAbs(0.4, 1e-6));
    auto r2 = m.read();
    REQUIRE(r2.peak == 0.0f);
}

TEST_CASE("LevelMeter: com dois canais usa o maior") {
    vc::LevelMeter m;
    std::vector<float> l{0.2f, 0.2f};
    std::vector<float> r{0.7f, -0.7f};
    const float* ch[] = {l.data(), r.data()};
    m.push(ch, 2, 2);
    auto lv = m.read();
    REQUIRE_THAT(lv.peak, WithinAbs(0.7, 1e-6));
    REQUIRE_THAT(lv.rms, WithinAbs(0.7, 1e-6));
}
