#include "dsp_test_utils.h"

#include <vc_dsp/EffectChain.h>

#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <set>
#include <string>

using Catch::Matchers::WithinAbs;
using namespace tu;

namespace {
void runChain(vc::EffectChain& c, std::vector<float>& x, int block = 480) {
    for (size_t pos = 0; pos < x.size(); pos += static_cast<size_t>(block)) {
        const int n = static_cast<int>(std::min<size_t>(static_cast<size_t>(block), x.size() - pos));
        float* ch[1] = {x.data() + pos};
        c.process(ch, 1, n);
    }
}
float peakOf(const std::vector<float>& x, size_t from) {
    float p = 0;
    for (size_t i = from; i < x.size(); ++i)
        p = std::max(p, std::abs(x[i]));
    return p;
}
} // namespace

TEST_CASE("Chain: tudo desligado e passagem exata") {
    vc::EffectChain c;
    c.prepare({kSr, 480, 1});
    auto x = noise(0.7f, 9600);
    const auto in = x;
    runChain(c, x);
    REQUIRE(x == in);
    REQUIRE(c.latencySamples() == 0);
}

TEST_CASE("Chain: ligar o volume em -6 dB reduz pela metade, sem estalo, e desligar volta ao original") {
    vc::EffectChain c;
    c.prepare({kSr, 480, 1});
    set(c.effect(vc::kVolume), "gain", -6.0206f);
    c.effect(vc::kVolume).reset(); // sem rampa de parametro: este teste e do liga/desliga

    auto x = sine(0.5f, 440, 48000);
    c.setEnabled(vc::kVolume, true);
    runChain(c, x);
    REQUIRE_THAT(peakOf(x, 24000), WithinAbs(0.25, 0.005));
    float maxStep = 0; // sem salto brusco (seno de 0.5 em 440 Hz tem passo maximo ~0.03)
    for (size_t i = 1; i < x.size(); ++i)
        maxStep = std::max(maxStep, std::abs(x[i] - x[i - 1]));
    REQUIRE(maxStep < 0.06f);

    c.setEnabled(vc::kVolume, false);
    auto y = sine(0.5f, 440, 4800);
    const auto yIn = y;
    runChain(c, y);
    for (size_t i = 960; i < y.size(); ++i) // depois do cruzamento, passagem exata
        REQUIRE(y[i] == yIn[i]);
}

TEST_CASE("Chain: a ordem importa (volume antes ou depois da distorcao dura)") {
    auto render = [](bool volumeFirst) {
        vc::EffectChain c;
        c.prepare({kSr, 480, 1});
        auto& d = c.effect(vc::kDistortion);
        set(d, "type", 1.0f);
        set(d, "drive", 20.0f);
        set(d, "tone", 12000.0f);
        set(d, "level", 0.0f);
        set(c.effect(vc::kVolume), "gain", -20.0f);
        c.effect(vc::kDistortion).reset();
        c.effect(vc::kVolume).reset();
        auto order = vc::EffectChain::defaultOrder();
        std::array<int, vc::kEffectCount> o{};
        int k = 0;
        o[static_cast<size_t>(k++)] = volumeFirst ? vc::kVolume : vc::kDistortion;
        o[static_cast<size_t>(k++)] = volumeFirst ? vc::kDistortion : vc::kVolume;
        for (int id : order)
            if (id != vc::kVolume && id != vc::kDistortion)
                o[static_cast<size_t>(k++)] = id;
        REQUIRE(c.setOrder(o));
        c.setEnabled(vc::kVolume, true);
        c.setEnabled(vc::kDistortion, true);
        auto x = sine(0.8f, 200, 48000);
        runChain(c, x);
        return peakOf(x, 24000);
    };
    REQUIRE_THAT(render(true), WithinAbs(0.8, 0.04));   // 0.8 x 0.1 x 10 = 0.8, sem cortar
    REQUIRE_THAT(render(false), WithinAbs(0.1, 0.01));  // corta em 1.0 e depois x 0.1
}

TEST_CASE("Chain: ordem invalida e rejeitada, valida e devolvida igual") {
    vc::EffectChain c;
    auto bad = vc::EffectChain::defaultOrder();
    bad[1] = bad[0]; // repetido
    REQUIRE_FALSE(c.setOrder(bad));
    REQUIRE(c.order() == vc::EffectChain::defaultOrder());
    auto rev = vc::EffectChain::defaultOrder();
    std::reverse(rev.begin(), rev.end());
    REQUIRE(c.setOrder(rev));
    REQUIRE(c.order() == rev);
    auto out = vc::EffectChain::defaultOrder();
    out[0] = 99;
    REQUIRE_FALSE(c.setOrder(out));
}

TEST_CASE("Chain: latencia soma so os efeitos ligados") {
    vc::EffectChain c;
    c.prepare({kSr, 480, 1});
    REQUIRE(c.latencySamples() == 0);
    c.setEnabled(vc::kPitchFormant, true);
    const int l = c.latencySamples();
    REQUIRE(l > 0);
    c.setEnabled(vc::kVolume, true);
    REQUIRE(c.latencySamples() == l);
    c.setEnabled(vc::kPitchFormant, false);
    REQUIRE(c.latencySamples() == 0);
}

TEST_CASE("Chain: bloco maior que o previsto e processado em pedacos") {
    vc::EffectChain a, b;
    for (auto* c : {&a, &b}) {
        c->prepare({kSr, 256, 1});
        set(c->effect(vc::kVolume), "gain", -12.0f);
        c->effect(vc::kVolume).reset();
        c->setEnabled(vc::kVolume, true);
    }
    auto x = noise(0.5f, 2000), y = x;
    runChain(a, x, 2000); // um bloco de 2000 com maximo de 256
    runChain(b, y, 100);
    REQUIRE(x.size() == y.size());
    for (size_t i = 300; i < x.size(); ++i) // depois da rampa inicial do liga/desliga (256 amostras)
        REQUIRE_THAT(x[i], WithinAbs(y[i], 1e-6));
}

TEST_CASE("Chain: dois canais com todos os efeitos ligados nao estoura") {
    vc::EffectChain c;
    c.prepare({kSr, 480, 2});
    for (int i = 0; i < vc::kEffectCount; ++i)
        c.setEnabled(i, true);
    auto l = noise(0.5f, 96000, 7), r = noise(0.5f, 96000, 8);
    for (size_t pos = 0; pos < l.size(); pos += 480) {
        float* ch[2] = {l.data() + pos, r.data() + pos};
        c.process(ch, 2, 480);
    }
    REQUIRE(allFinite(l, 20.0f));
    REQUIRE(allFinite(r, 20.0f));
}

TEST_CASE("Parametros: todos os efeitos tem ids unicos, padrao dentro da faixa e limitam valores") {
    vc::EffectChain c;
    std::set<std::string> effectIds;
    for (int e = 0; e < vc::kEffectCount; ++e) {
        auto& fx = c.effect(e);
        REQUIRE(effectIds.insert(fx.id()).second);
        REQUIRE(fx.numParams() >= 1);
        REQUIRE(fx.numParams() <= vc::kMaxParams);
        std::set<std::string> ids;
        for (int p = 0; p < fx.numParams(); ++p) {
            const auto& info = fx.paramInfo(p);
            INFO(fx.id() << "." << info.id);
            REQUIRE(ids.insert(info.id).second);
            REQUIRE(info.min < info.max);
            REQUIRE(info.def >= info.min);
            REQUIRE(info.def <= info.max);
            REQUIRE(fx.getParam(p) == info.def);
            REQUIRE(fx.findParam(info.id) == p);
            fx.setParam(p, info.max + 1000.0f);
            REQUIRE(fx.getParam(p) == info.max);
            fx.setParam(p, info.min - 1000.0f);
            REQUIRE(fx.getParam(p) == info.min);
            fx.setParam(p, std::nanf(""));
            REQUIRE(fx.getParam(p) == info.min); // NaN ignorado
        }
        fx.resetParams();
        for (int p = 0; p < fx.numParams(); ++p)
            REQUIRE(fx.getParam(p) == fx.paramInfo(p).def);
        REQUIRE(fx.findParam("nao_existe") == -1);
    }
}

TEST_CASE("Parametros extremos: cada efeito com tudo no minimo e no maximo continua estavel") {
    for (int e = 0; e < vc::kEffectCount; ++e) {
        for (int extreme = 0; extreme < 2; ++extreme) {
            vc::EffectChain c;
            auto& fx = c.effect(e);
            for (int p = 0; p < fx.numParams(); ++p)
                fx.setParam(p, extreme ? fx.paramInfo(p).max : fx.paramInfo(p).min);
            c.prepare({kSr, 480, 1});
            c.setEnabled(e, true);
            auto x = noise(0.7f, 48000, 99);
            runChain(c, x);
            INFO("efeito " << fx.id() << (extreme ? " no maximo" : " no minimo"));
            REQUIRE(allFinite(x, 50.0f));
        }
    }
}
