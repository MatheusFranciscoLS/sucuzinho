#include <vc_core/PresetApply.h>

#include <algorithm>

namespace vc {

void applyPreset(const Preset& p, EffectChain& chain) {
    std::array<int, kEffectCount> order{};
    std::array<bool, kEffectCount> listed{};
    int n = 0;

    for (const auto& es : p.effects) {
        const auto* schema = findEffectSchema(es.effect);
        if (schema == nullptr || listed[static_cast<size_t>(schema->chainIndex)])
            continue;
        const int id = schema->chainIndex;
        listed[static_cast<size_t>(id)] = true;
        order[static_cast<size_t>(n++)] = id;
        auto& fx = chain.effect(id);
        fx.resetParams();
        for (const auto& [pid, value] : es.params)
            fx.setParam(fx.findParam(pid.c_str()), value);
        chain.setEnabled(id, es.enabled);
    }
    for (int id : EffectChain::defaultOrder()) {
        if (listed[static_cast<size_t>(id)])
            continue;
        chain.effect(id).resetParams();
        chain.setEnabled(id, false);
        order[static_cast<size_t>(n++)] = id;
    }
    chain.setOrder(order);
}

Preset captureState(const EffectChain& chain) {
    Preset p;
    for (int id : chain.order()) {
        const auto& fx = chain.effect(id);
        EffectState es;
        es.effect = fx.id();
        es.enabled = chain.isEnabled(id);
        for (int i = 0; i < fx.numParams(); ++i)
            es.params.emplace_back(fx.paramInfo(i).id, fx.getParam(i));
        p.effects.push_back(std::move(es));
    }
    return p;
}

} // namespace vc
