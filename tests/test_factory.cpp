#include "dsp_test_utils.h"
#include <catch2/catch_approx.hpp>

#include <vc_core/FactoryPresets.h>
#include <vc_core/PresetApply.h>
#include <vc_dsp/EffectChain.h>

#include <map>
#include <set>

using namespace tu;

namespace {
// Vogal sintetica: f0 = 125 Hz com harmonicos decaindo (tem pitch claro e energia suficiente nos formantes).
std::vector<float> vowel(double f0, int n) {
    std::vector<float> x(static_cast<size_t>(n), 0.0f);
    for (int h = 1; h <= 30; ++h) {
        const double f = f0 * h;
        if (f > 5000)
            break;
        const double amp = 0.12 / h;
        for (int i = 0; i < n; ++i)
            x[static_cast<size_t>(i)] += static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * f * i / kSr));
    }
    return x;
}

void process(vc::EffectChain& c, std::vector<float>& x) {
    for (size_t pos = 0; pos < x.size(); pos += 480) {
        const int n = static_cast<int>(std::min<size_t>(480, x.size() - pos));
        float* ch[1] = {x.data() + pos};
        c.process(ch, 1, n);
    }
}

// f0 estimada por autocorrelacao normalizada na faixa 60-400 Hz.
double estimateF0(const float* x, int n) {
    int bestLag = 0;
    double best = -1;
    for (int lag = static_cast<int>(kSr / 400); lag <= static_cast<int>(kSr / 60); ++lag) {
        double s = 0, e1 = 0, e2 = 0;
        for (int i = 0; i + lag < n; ++i) {
            s += static_cast<double>(x[i]) * x[i + lag];
            e1 += static_cast<double>(x[i]) * x[i];
            e2 += static_cast<double>(x[i + lag]) * x[i + lag];
        }
        const double r = s / std::sqrt(e1 * e2 + 1e-20);
        if (r > best) {
            best = r;
            bestLag = lag;
        }
    }
    return kSr / bestLag;
}
} // namespace

TEST_CASE("Fabrica: 91 presets em 9 categorias com ids unicos e validos") {
    const auto& list = vc::factoryPresets();
    REQUIRE(list.size() == 91);
    std::set<std::string> ids, names;
    std::map<std::string, int> perCategory;
    for (const auto& p : list) {
        REQUIRE(ids.insert(p.id).second);
        REQUIRE(names.insert(p.name).second);
        ++perCategory[p.category];
        REQUIRE(p.factory);
        REQUIRE_FALSE(p.description.empty());
        // passa pela mesma validacao de qualquer preset, sem nenhum valor corrigido (nada fora da faixa)
        std::vector<std::string> warnings;
        vc::Preset copy = p;
        INFO(p.name);
        REQUIRE(vc::validatePreset(copy, &warnings));
        REQUIRE(warnings.empty());
        REQUIRE(vc::parsePreset(vc::serializePreset(p)));
    }
    const std::map<std::string, int> expected = {{"Vozes", 17},     {"Efeitos", 12}, {"Streaming", 6}, {"Cinema", 6},
                                                 {"Jogos", 9},     {"Diversão", 6}, {"Ambientes", 7}, {"Retrô", 5},    {"Clássicos", 23}};
    REQUIRE(perCategory == expected);
}

TEST_CASE("Fabrica: todo preset gera audio finito, audivel e sem estourar") {
    const auto in = vowel(125.0, 48000 * 2);
    for (const auto& p : vc::factoryPresets()) {
        INFO(p.name);
        vc::EffectChain chain;
        chain.prepare({kSr, 480, 1});
        vc::applyPreset(p, chain);
        auto x = in;
        process(chain, x);
        REQUIRE(allFinite(x, 4.0f));
        const double level = rms(x.data() + 48000, 48000); // ultimo segundo, depois da latencia do pitch
        INFO("rms " << level);
        REQUIRE(level > 0.003);  // nao ficou mudo (entrada tem rms ~0.1)
        REQUIRE(level < 1.0);    // nao esta absurdamente alto
        float peak = 0;
        for (size_t i = 48000; i < x.size(); ++i)
            peak = std::max(peak, std::abs(x[i]));
        REQUIRE(peak < 3.0f);
    }
}

TEST_CASE("Fabrica: presets so de tom mudam a frequencia na direcao e no tamanho certos") {
    struct Case {
        const char* id;
        double semitones;
    };
    const Case cases[] = {{"factory.voz.masculina-grave", -3}, {"factory.voz.masculina-profunda", -6},
                          {"factory.voz.masculina-aguda", 2},  {"factory.voz.feminina", 4},
                          {"factory.voz.infantil", 7}};
    const auto in = vowel(125.0, 48000 * 2);
    for (const auto& c : cases) {
        const vc::Preset* preset = nullptr;
        for (const auto& p : vc::factoryPresets())
            if (p.id == c.id)
                preset = &p;
        REQUIRE(preset != nullptr);
        INFO(preset->name);
        vc::EffectChain chain;
        chain.prepare({kSr, 480, 1});
        vc::applyPreset(*preset, chain);
        auto x = in;
        process(chain, x);
        const double f0 = estimateF0(x.data() + 60000, 24000);
        const double expected = 125.0 * std::pow(2.0, c.semitones / 12.0);
        INFO("f0 medida " << f0 << " esperada " << expected);
        REQUIRE(std::abs(f0 - expected) < expected * 0.04); // ate 4% (~0,7 semitom)
    }
}

TEST_CASE("Fabrica: filtros de banda (telefone, radio) cortam graves e agudos de verdade") {
    for (const char* id : {"factory.efeito.telefone", "factory.efeito.radio-comunicador"}) {
        const vc::Preset* preset = nullptr;
        for (const auto& p : vc::factoryPresets())
            if (p.id == id)
                preset = &p;
        REQUIRE(preset != nullptr);
        const auto level = [&](double freq) {
            vc::EffectChain chain;
            chain.prepare({kSr, 480, 1});
            vc::applyPreset(*preset, chain);
            auto x = sine(0.1f, freq, 48000);
            process(chain, x);
            return rms(x.data() + 24000, 24000);
        };
        INFO(preset->name);
        REQUIRE(level(1000) > 3.0 * level(80));    // graves cortados
        REQUIRE(level(1000) > 3.0 * level(9000));  // agudos cortados
    }
}

// Medicao (nao roda por padrao): vc_tests "[.medicao]" imprime o ganho medio (RMS) de cada preset com duas vogais
// sinteticas (125 Hz e 210 Hz), sem o ajuste de nivel final. Usado para calcular a tabela de nivelamento.
TEST_CASE("Fabrica: tabela de ganho por preset", "[.medicao]") {
    const auto lo = vowel(125.0, 48000 * 2);
    const auto hi = vowel(210.0, 48000 * 2);
    for (const auto& p : vc::factoryPresets()) {
        double sumDb = 0, peakDb = -200;
        for (const auto* in : {&lo, &hi}) {
            vc::EffectChain chain;
            chain.prepare({kSr, 480, 1});
            vc::applyPreset(p, chain);
            auto x = *in;
            process(chain, x);
            float peak = 0;
            for (size_t i = 48000; i < x.size(); ++i)
                peak = std::max(peak, std::abs(x[i]));
            sumDb += 20.0 * std::log10(rms(x.data() + 48000, 48000) / rms(in->data() + 48000, 48000));
            peakDb = std::max(peakDb, 20.0 * std::log10(std::max(peak, 1e-6f)));
        }
        std::printf("MED %-32s %+7.2f dB  pico %+6.1f dBFS  %s\n", p.id.c_str(), sumDb / 2.0, peakDb, p.name.c_str());
    }
}

TEST_CASE("Fabrica: todos os presets ficam com o volume medio da entrada (+-0,6 dB)") {
    const auto lo = vowel(125.0, 48000 * 2);
    const auto hi = vowel(210.0, 48000 * 2);
    for (const auto& p : vc::factoryPresets()) {
        double sumDb = 0;
        for (const auto* in : {&lo, &hi}) {
            vc::EffectChain chain;
            chain.prepare({kSr, 480, 1});
            vc::applyPreset(p, chain);
            auto x = *in;
            process(chain, x);
            sumDb += 20.0 * std::log10(rms(x.data() + 48000, 48000) / rms(in->data() + 48000, 48000));
        }
        INFO(p.name << " ganho medio " << sumDb / 2.0 << " dB");
        REQUIRE(std::abs(sumDb / 2.0) <= 0.6);
    }
}

TEST_CASE("Fabrica: classicos de eco repetem no tempo e no nivel medidos no Clownfish") {
    struct Case {
        const char* id;
        double ms;       // atraso do primeiro eco
        double ratio;    // altura do primeiro eco / som direto
        double ratio2;   // segundo eco / primeiro (0 = nao tem)
    };
    const Case cases[] = {{"factory.classico.salao", 62.5, 0.5, 0},       {"factory.classico.caverna", 250, 0.25, 0},
                          {"factory.classico.fantasma", 500, 0.5, 0},     {"factory.classico.eco-longo", 250, 0.5, 0.7}};
    for (const auto& c : cases) {
        INFO(c.id);
        const vc::Preset* preset = nullptr;
        for (const auto& p : vc::factoryPresets())
            if (p.id == c.id)
                preset = &p;
        REQUIRE(preset != nullptr);
        vc::EffectChain chain;
        chain.prepare({kSr, 480, 1});
        vc::applyPreset(*preset, chain);
        std::vector<float> x(static_cast<size_t>(kSr * 2), 0.0f);
        x[24000] = 0.5f;
        process(chain, x);
        const auto at = [&](double ms) { // maior valor absoluto perto de ms depois do impulso
            const int center = 24000 + static_cast<int>(ms * kSr / 1000.0);
            float m = 0;
            for (int i = center - 8; i <= center + 8; ++i)
                m = std::max(m, std::abs(x[static_cast<size_t>(i)]));
            return static_cast<double>(m);
        };
        const double direct = at(0), first = at(c.ms);
        REQUIRE(first / direct == Catch::Approx(c.ratio).epsilon(0.05));
        if (c.ratio2 > 0)
            REQUIRE(at(2 * c.ms) / first == Catch::Approx(c.ratio2).epsilon(0.05));
    }
}

TEST_CASE("Fabrica: robo classico tem bandas laterais a 25 Hz do tom (anel)") {
    const vc::Preset* preset = nullptr;
    for (const auto& p : vc::factoryPresets())
        if (p.id == "factory.classico.robo-25")
            preset = &p;
    REQUIRE(preset != nullptr);
    vc::EffectChain chain;
    chain.prepare({kSr, 480, 1});
    vc::applyPreset(*preset, chain);
    std::vector<float> x(static_cast<size_t>(kSr * 2));
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = 0.1f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 440.0 * static_cast<double>(i) / kSr));
    process(chain, x);
    // potencia nas frequencias 415, 440 e 465 Hz no ultimo segundo (DFT direta)
    const auto power = [&](double f) {
        double re = 0, im = 0;
        for (size_t i = static_cast<size_t>(kSr); i < x.size(); ++i) {
            const double ph = 2.0 * 3.14159265358979 * f * static_cast<double>(i) / kSr;
            re += x[i] * std::cos(ph);
            im += x[i] * std::sin(ph);
        }
        return std::sqrt(re * re + im * im);
    };
    REQUIRE(power(415) > 20.0 * power(440));
    REQUIRE(power(465) > 20.0 * power(440));
    REQUIRE(power(415) == Catch::Approx(power(465)).epsilon(0.1));
}
