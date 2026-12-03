#include "dsp_test_utils.h"

#include <vc_core/FactoryPresets.h>
#include <vc_core/PresetApply.h>
#include <vc_dsp/EffectChain.h>

using namespace tu;

namespace {
float paramOf(const vc::Preset& state, const std::string& effect, const std::string& param) {
    for (const auto& e : state.effects)
        if (e.effect == effect)
            for (const auto& [k, v] : e.params)
                if (k == param)
                    return v;
    FAIL("parametro nao encontrado: " << effect << "." << param);
    return 0;
}
const vc::EffectState* stateOf(const vc::Preset& s, const std::string& effect) {
    for (const auto& e : s.effects)
        if (e.effect == effect)
            return &e;
    return nullptr;
}
} // namespace

TEST_CASE("Apply: preset liga so os efeitos listados, na ordem do preset") {
    vc::Preset p;
    p.id = "teste";
    p.name = "T";
    p.effects.push_back({"echo", true, {{"time", 200.0f}}});
    p.effects.push_back({"pitch", true, {{"pitch", 4.0f}}});

    vc::EffectChain chain;
    chain.setEnabled(vc::kVolume, true); // estava ligado antes: deve ser desligado
    vc::applyPreset(p, chain);

    const auto order = chain.order();
    REQUIRE(order[0] == vc::kEcho);
    REQUIRE(order[1] == vc::kPitchFormant);
    REQUIRE(chain.isEnabled(vc::kEcho));
    REQUIRE(chain.isEnabled(vc::kPitchFormant));
    REQUIRE_FALSE(chain.isEnabled(vc::kVolume));
    REQUIRE_FALSE(chain.isEnabled(vc::kReverb));

    const auto st = vc::captureState(chain);
    REQUIRE(paramOf(st, "echo", "time") == 200.0f);
    REQUIRE(paramOf(st, "echo", "feedback") == 0.35f); // faltou no preset: volta ao padrao
    REQUIRE(paramOf(st, "pitch", "pitch") == 4.0f);
}

TEST_CASE("Apply: capturar e reaplicar da o mesmo estado") {
    vc::EffectChain a;
    vc::applyPreset(vc::factoryPresets()[7], a); // monstro
    const auto s1 = vc::captureState(a);

    vc::Preset p = s1;
    p.id = "x";
    p.name = "x";
    vc::EffectChain b;
    vc::applyPreset(p, b);
    const auto s2 = vc::captureState(b);
    REQUIRE(s1.effects.size() == s2.effects.size());
    for (size_t i = 0; i < s1.effects.size(); ++i) {
        REQUIRE(s1.effects[i].effect == s2.effects[i].effect);
        REQUIRE(s1.effects[i].enabled == s2.effects[i].enabled);
        REQUIRE(s1.effects[i].params == s2.effects[i].params);
    }
    REQUIRE(a.order() == b.order());
}

TEST_CASE("Apply: captureState traz os 11 efeitos") {
    vc::EffectChain c;
    const auto s = vc::captureState(c);
    REQUIRE(s.effects.size() == 11);
    REQUIRE(stateOf(s, "gate") != nullptr);
    REQUIRE_FALSE(stateOf(s, "gate")->enabled);
}

TEST_CASE("Apply: trocar de preset em pleno audio nao gera estalo") {
    vc::EffectChain chain;
    chain.prepare({kSr, 480, 1});
    // Voz sintetica estavel: seno de 220 Hz. Troca entre dois presets de volume diferente a cada 0,2 s.
    vc::Preset quiet, loud;
    quiet.id = "q";
    quiet.name = "q";
    quiet.effects.push_back({"volume", true, {{"gain", -12.0f}}});
    loud.id = "l";
    loud.name = "l";
    loud.effects.push_back({"volume", true, {{"gain", 0.0f}}});

    auto x = sine(0.4f, 220.0, 48000 * 2);
    float maxStep = 0;
    float prev = 0;
    for (size_t pos = 0, blk = 0; pos < x.size(); pos += 480, ++blk) {
        if (blk % 20 == 0)
            vc::applyPreset(blk % 40 == 0 ? quiet : loud, chain);
        float* ch[1] = {x.data() + pos};
        chain.process(ch, 1, 480);
        for (size_t i = 0; i < 480; ++i) {
            if (pos > 0 || i > 0)
                maxStep = std::max(maxStep, std::abs(x[pos + i] - prev));
            prev = x[pos + i];
        }
    }
    // um seno de 0.4 a 220 Hz tem passo maximo ~0.023; com a troca suavizada fica abaixo de 0.05
    REQUIRE(maxStep < 0.05f);
    REQUIRE(allFinite(x, 2.0f));
}
