#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <vc_core/AudioTools.h>

#include <cmath>
#include <numbers>
#include <random>

using namespace vc;

namespace {
std::vector<float> sine(double freq, double amp, double sr, double seconds) {
    std::vector<float> v(static_cast<std::size_t>(sr * seconds));
    for (std::size_t i = 0; i < v.size(); ++i)
        v[i] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * freq * static_cast<double>(i) / sr));
    return v;
}
double rms(const float* x, std::size_t a, std::size_t b) {
    double s = 0;
    for (std::size_t i = a; i < b; ++i)
        s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / static_cast<double>(b - a));
}
} // namespace

TEST_CASE("Loudness: seno de 1 kHz a -20 dBFS de pico mede cerca de -23 LUFS", "[audiotools]") {
    const auto x = sine(1000.0, 0.1, 48000.0, 6.0);
    const auto m = measureLoudness(x.data(), x.size(), 48000.0);
    REQUIRE(m.valid);
    CHECK(m.integratedLufs == Catch::Approx(-23.0).margin(0.15));
    CHECK(m.samplePeakDb == Catch::Approx(-20.0).margin(0.05));
    CHECK(m.truePeakDb >= m.samplePeakDb - 0.01);
    CHECK(m.truePeakDb < -19.5);
}

TEST_CASE("Loudness: dobrar a amplitude soma 6 dB, também em 44,1 kHz", "[audiotools]") {
    for (double sr : {48000.0, 44100.0}) {
        const auto a = measureLoudness(sine(1000.0, 0.05, sr, 5.0).data(), static_cast<std::size_t>(sr * 5.0), sr);
        const auto b = measureLoudness(sine(1000.0, 0.10, sr, 5.0).data(), static_cast<std::size_t>(sr * 5.0), sr);
        REQUIRE(a.valid);
        REQUIRE(b.valid);
        CHECK(b.integratedLufs - a.integratedLufs == Catch::Approx(6.02).margin(0.05));
    }
}

TEST_CASE("Loudness: a porta ignora o silêncio entre as falas", "[audiotools]") {
    auto x = sine(1000.0, 0.1, 48000.0, 4.0);
    const auto onlyTone = measureLoudness(x.data(), x.size(), 48000.0);
    x.insert(x.end(), 48000 * 6, 0.0f); // 6 s de silêncio no fim
    const auto withSilence = measureLoudness(x.data(), x.size(), 48000.0);
    REQUIRE(withSilence.valid);
    CHECK(withSilence.integratedLufs == Catch::Approx(onlyTone.integratedLufs).margin(0.3)); // sobra só o efeito dos blocos da borda
}

TEST_CASE("Loudness: áudio curto ou mudo não é válido", "[audiotools]") {
    std::vector<float> shortClip(4800, 0.1f);
    CHECK_FALSE(measureLoudness(shortClip.data(), shortClip.size(), 48000.0).valid);
    std::vector<float> silent(48000, 0.0f);
    CHECK_FALSE(measureLoudness(silent.data(), silent.size(), 48000.0).valid);
    CHECK_FALSE(measureLoudness(nullptr, 0, 48000.0).valid);
}

TEST_CASE("Loudness: ganho para o alvo respeita o teto de pico verdadeiro", "[audiotools]") {
    LoudnessResult m;
    m.valid = true;
    m.integratedLufs = -23.0;
    m.truePeakDb = -12.0;
    bool limited = true;
    CHECK(loudnessGainDb(m, -16.0, -1.0, limited) == Catch::Approx(7.0));
    CHECK_FALSE(limited);
    m.truePeakDb = -3.0; // só cabem +2 dB
    CHECK(loudnessGainDb(m, -16.0, -1.0, limited) == Catch::Approx(2.0));
    CHECK(limited);
    m.valid = false;
    CHECK(loudnessGainDb(m, -16.0, -1.0, limited) == 0.0);
}

TEST_CASE("Reamostragem: mantém duração, frequência e amplitude", "[audiotools]") {
    const auto x = sine(1000.0, 0.5, 44100.0, 2.0);
    const auto y = resample(x, 44100.0, 48000.0);
    CHECK(y.size() == 96000);
    // sem o início e o fim (bordas do filtro) o seno continua com a mesma amplitude
    CHECK(rms(y.data(), 4800, y.size() - 4800) == Catch::Approx(0.5 / std::sqrt(2.0)).epsilon(0.005));
    // frequência: conta cruzamentos por zero entre 0,5 s e 1,5 s (1000 Hz = 2000 cruzamentos por segundo)
    int crossings = 0;
    for (std::size_t i = 24000; i < 72000; ++i)
        crossings += ((y[i - 1] < 0) != (y[i] < 0)) ? 1 : 0;
    CHECK(crossings == 2000);
}

TEST_CASE("Reamostragem: ida e volta quase não muda o sinal", "[audiotools]") {
    // três tons dentro da banda (0,5 / 5 / 15 kHz): o erro de reamostrar e voltar deve ficar bem abaixo de -60 dB
    std::vector<float> x(44100);
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = static_cast<double>(i) / 44100.0;
        x[i] = static_cast<float>(0.3 * std::sin(2 * std::numbers::pi * 500 * t) + 0.2 * std::sin(2 * std::numbers::pi * 5000 * t) +
                                  0.2 * std::sin(2 * std::numbers::pi * 15000 * t));
    }
    const auto up = resample(x, 44100.0, 48000.0);
    const auto back = resample(up, 48000.0, 44100.0);
    REQUIRE(back.size() == x.size());
    double err = 0, sig = 0;
    for (std::size_t i = 2000; i < x.size() - 2000; ++i) {
        err += (back[i] - x[i]) * (back[i] - x[i]);
        sig += x[i] * x[i];
    }
    CHECK(10.0 * std::log10(err / sig) < -60.0);
}

TEST_CASE("Reamostragem: um tom acima da nova banda é cortado, não dobra", "[audiotools]") {
    const auto x = sine(20000.0, 0.5, 48000.0, 1.0); // acima de 16 kHz, a Nyquist de 32 kHz
    const auto y = resample(x, 48000.0, 32000.0);
    CHECK(rms(y.data(), 4000, y.size() - 4000) < 0.5 / std::sqrt(2.0) * 0.003); // mais de 50 dB abaixo
}

TEST_CASE("Reamostragem: mesma taxa e entrada vazia", "[audiotools]") {
    const std::vector<float> x(10, 0.3f);
    CHECK(resample(x, 48000.0, 48000.0) == x);
    CHECK(resample({}, 44100.0, 48000.0).empty());
}

TEST_CASE("Silêncios: acha pausas longas e deixa folga", "[audiotools]") {
    const double sr = 48000.0;
    std::vector<float> x;
    const auto tone = sine(300.0, 0.3, sr, 1.0);
    x.insert(x.end(), 48000, 0.0f);                    // 1 s de silêncio no início (protegido)
    x.insert(x.end(), tone.begin(), tone.end());       // fala 1: 1 a 2 s
    x.insert(x.end(), 48000 * 2, 0.0f);                // pausa 2 a 4 s
    x.insert(x.end(), tone.begin(), tone.end());       // fala 2: 4 a 5 s
    x.insert(x.end(), 12000, 0.0f);                    // pausa curta de 0,25 s: fica
    x.insert(x.end(), tone.begin(), tone.end());       // fala 3: 5,25 a 6,25 s
    x.insert(x.end(), 48000 * 2, 0.0f);                // silêncio final 6,25 a 8,25 s
    SilenceOptions o;
    o.minSeconds = 0.6;
    o.keepSeconds = 0.25;
    const auto r = findSilences(x.data(), x.size(), sr, o);
    REQUIRE(r.size() == 2);
    CHECK(r[0].first == 2 * 48000 + 12000);  // 2,25 s
    CHECK(r[0].second == 4 * 48000 - 12000); // 3,75 s
    CHECK(r[1].first == 6 * 48000 + 12000 + 12000); // 0,25 s depois do fim da fala 3 (6,25 s)
    CHECK(r[1].second == static_cast<std::int64_t>(x.size()));
    o.protectStart = false;
    const auto r2 = findSilences(x.data(), x.size(), sr, o);
    REQUIRE(r2.size() == 3);
    CHECK(r2[0].first == 0);
    CHECK(r2[0].second == 48000 - 12000);
}

TEST_CASE("Silêncios: nada a cortar quando não há pausa longa", "[audiotools]") {
    const auto x = sine(300.0, 0.3, 48000.0, 2.0);
    CHECK(findSilences(x.data(), x.size(), 48000.0, {}).empty());
    CHECK(findSilences(nullptr, 0, 48000.0, {}).empty());
}

TEST_CASE("Redução de ruído: mesmo tamanho e baixa o chiado", "[audiotools]") {
    std::mt19937 rng(7);
    std::normal_distribution<float> g(0.0f, 0.02f);
    std::vector<float> noise(48000 * 3);
    for (auto& v : noise)
        v = g(rng);
    const auto out = denoise(noise, 48000.0, 1.0f);
    REQUIRE(out.size() == noise.size());
    // depois de aquecer (0,5 s), o chiado puro deve cair bastante
    CHECK(rms(out.data(), 24000, out.size()) < rms(noise.data(), 24000, noise.size()) * 0.7);
    CHECK(denoise({}, 48000.0, 1.0f).empty());
}

namespace {
std::vector<float> speechLike(double sr, double seconds) {
    std::vector<float> v(static_cast<std::size_t>(sr * seconds));
    for (std::size_t i = 0; i < v.size(); ++i) {
        const double t = static_cast<double>(i) / sr;
        const double env = 0.5 + 0.5 * std::sin(2.0 * std::numbers::pi * 3.0 * t); // sílabas
        double s = 0.0;
        for (int h = 1; h <= 8; ++h)
            s += std::sin(2.0 * std::numbers::pi * 140.0 * h * t) / h;
        v[i] = static_cast<float>(0.25 * env * s);
    }
    return v;
}
} // namespace

TEST_CASE("Remover cliques: tira um estalo curto e deixa o resto igual", "[audiotools]") {
    const double sr = 48000.0;
    const auto clean = speechLike(sr, 2.0);
    auto x = clean;
    x[40000] += 0.8f;            // estalo de 1 amostra
    x[70000] -= 0.7f;            // estalo de 3 amostras
    x[70001] -= 0.6f;
    x[70002] -= 0.5f;
    int found = 0;
    const auto y = declick(x, sr, 1.0f, &found);
    REQUIRE(y.size() == x.size());
    CHECK(found == 2);
    double worst = 0.0;
    for (std::size_t i = 39990; i < 40010; ++i)
        worst = std::max(worst, static_cast<double>(std::abs(y[i] - clean[i])));
    for (std::size_t i = 69990; i < 70010; ++i)
        worst = std::max(worst, static_cast<double>(std::abs(y[i] - clean[i])));
    CHECK(worst < 0.02);
    // longe dos estalos nada muda
    for (std::size_t i = 0; i < 39000; ++i)
        REQUIRE(y[i] == x[i]);
    for (std::size_t i = 80000; i < y.size(); ++i)
        REQUIRE(y[i] == x[i]);
}

TEST_CASE("Remover cliques: fala limpa e chiado não são mexidos", "[audiotools]") {
    const auto clean = speechLike(48000.0, 3.0);
    int found = -1;
    const auto y = declick(clean, 48000.0, 1.0f, &found);
    CHECK(found == 0);
    CHECK(y == clean);
    std::mt19937 rng(11);
    std::normal_distribution<float> g(0.0f, 0.01f);
    std::vector<float> noise(48000 * 3);
    for (auto& v : noise)
        v = g(rng);
    found = -1;
    const auto z = declick(noise, 48000.0, 1.0f, &found);
    CHECK(found == 0);
    CHECK(z == noise);
}

TEST_CASE("Remover cliques: um trecho comprido e alto é som de verdade, não estalo", "[audiotools]") {
    auto x = speechLike(48000.0, 2.0);
    for (std::size_t i = 50000; i < 50000 + 960; ++i) // 20 ms de rajada
        x[i] += ((i % 2) ? 0.6f : -0.6f);
    int found = -1;
    const auto y = declick(x, 48000.0, 1.0f, &found);
    CHECK(found == 0);
    CHECK(y == x);
    CHECK(declick({}, 48000.0, 1.0f).empty());
}

TEST_CASE("Tempo digitado: aceita segundos, minutos e horas, com vírgula ou ponto", "[audiotools]") {
    double s = -1;
    REQUIRE(parseTimeText("12.5", s));
    CHECK(s == Catch::Approx(12.5));
    REQUIRE(parseTimeText(" 12,5 ", s));
    CHECK(s == Catch::Approx(12.5));
    REQUIRE(parseTimeText("1:05.230", s));
    CHECK(s == Catch::Approx(65.23));
    REQUIRE(parseTimeText("1:02:03", s));
    CHECK(s == Catch::Approx(3723.0));
    REQUIRE(parseTimeText("0:00", s));
    CHECK(s == 0.0);
    CHECK_FALSE(parseTimeText("", s));
    CHECK_FALSE(parseTimeText("abc", s));
    CHECK_FALSE(parseTimeText("-3", s));
    CHECK_FALSE(parseTimeText("1:75", s)); // segundos até 59,999
    CHECK_FALSE(parseTimeText("1:2:3:4", s));
    CHECK_FALSE(parseTimeText("1..5", s));
}

TEST_CASE("Tempo digitado: início e fim na mesma linha", "[audiotools]") {
    double a = -1, b = -1;
    REQUIRE(parseTimeRange("0:12,5 0:20", a, b));
    CHECK(a == Catch::Approx(12.5));
    CHECK(b == Catch::Approx(20.0));
    REQUIRE(parseTimeRange("5 - 9", a, b));
    CHECK(a == 5.0);
    CHECK(b == 9.0);
    REQUIRE(parseTimeRange("7", a, b)); // um valor só: posiciona o cursor
    CHECK(a == 7.0);
    CHECK(b < 0.0);
    REQUIRE(parseTimeRange("9 5", a, b)); // fora de ordem: troca
    CHECK(a == 5.0);
    CHECK(b == 9.0);
    CHECK_FALSE(parseTimeRange("", a, b));
    CHECK_FALSE(parseTimeRange("1 2 3", a, b));
    CHECK_FALSE(parseTimeRange("x y", a, b));
}

TEST_CASE("Emenda de regravação: as pontas se misturam e o meio fica do trecho novo", "[audiotools]") {
    std::vector<float> fresh(100, 1.0f), old(100, 0.0f);
    crossfadeEdges(fresh, old, 10, true);
    CHECK(fresh[0] < 0.2f);       // começa quase no som antigo
    CHECK(fresh[9] > 0.8f);       // e chega ao novo
    CHECK(fresh[50] == 1.0f);     // meio intacto
    CHECK(fresh[99] < 0.2f);      // termina quase no som antigo
    CHECK(fresh[90] > 0.8f);
    for (std::size_t i = 1; i < 10; ++i)
        CHECK(fresh[i] > fresh[i - 1]); // sobe sem degrau
    std::vector<float> f2(100, 1.0f);
    crossfadeEdges(f2, old, 10, false); // sem casar o fim
    CHECK(f2[99] == 1.0f);
    CHECK(f2[0] < 0.2f);
    std::vector<float> tiny(6, 1.0f), o2(6, 0.0f);
    crossfadeEdges(tiny, o2, 50, true); // curto: reduz n, não passa do tamanho
    CHECK(tiny.size() == 6);
    std::vector<float> empty;
    crossfadeEdges(empty, o2, 10, true);
    CHECK(empty.empty());
}

TEST_CASE("Remover cliques: pulsos repetidos da voz não contam, só o que se destaca", "[audiotools]") {
    const double sr = 48000.0;
    std::vector<float> x(static_cast<std::size_t>(sr * 2.0), 0.0f);
    for (std::size_t i = 0; i + 4 < x.size(); i += 300) { // pulsos agudos a cada 6,25 ms (voz aguda), cada um com d bem acima do piso
        x[i] = 0.12f;
        x[i + 1] = 0.05f;
    }
    int found = -1;
    declick(x, sr, 1.0f, &found);
    CHECK(found == 0);
    x[48000] += 0.9f; // um estalo bem maior no meio
    found = -1;
    const auto y = declick(x, sr, 1.0f, &found);
    CHECK(found == 1);
    CHECK(std::abs(y[48000]) < 0.2f);
}
