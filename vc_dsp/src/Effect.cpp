#include <vc_dsp/Effect.h>

#include <cstring>

namespace vc {

Effect::Effect(const char* id, const char* name, std::span<const ParamInfo> params)
    : id_(id), name_(name), infos_(params) {
    for (size_t i = 0; i < infos_.size() && i < kMaxParams; ++i)
        target_[i].store(infos_[i].def, std::memory_order_relaxed);
    snap();
}

int Effect::findParam(const char* paramId) const noexcept {
    for (int i = 0; i < numParams(); ++i)
        if (std::strcmp(infos_[static_cast<size_t>(i)].id, paramId) == 0)
            return i;
    return -1;
}

void Effect::setParam(int i, float v) noexcept {
    if (i < 0 || i >= numParams() || !std::isfinite(v))
        return;
    const auto& p = infos_[static_cast<size_t>(i)];
    target_[static_cast<size_t>(i)].store(std::clamp(v, p.min, p.max), std::memory_order_relaxed);
}

void Effect::resetParams() noexcept {
    for (int i = 0; i < numParams(); ++i)
        setParam(i, infos_[static_cast<size_t>(i)].def);
}

void Effect::snap() noexcept {
    for (size_t i = 0; i < infos_.size(); ++i)
        cur_[i] = prev_[i] = target_[i].load(std::memory_order_relaxed);
}

void Effect::prepare(const ProcessSpec& spec) {
    spec_ = spec;
    spec_.numChannels = std::clamp(spec.numChannels, 1, kMaxChannels);
    snap();
    onPrepare(spec_);
}

void Effect::reset() noexcept {
    snap();
    onReset();
}

void Effect::beginBlock(int numSamples) noexcept {
    const float a = 1.0f - std::exp(-static_cast<float>(numSamples) / (0.025f * static_cast<float>(spec_.sampleRate)));
    for (size_t i = 0; i < infos_.size(); ++i) {
        prev_[i] = cur_[i];
        const float t = target_[i].load(std::memory_order_relaxed);
        cur_[i] = infos_[i].smooth ? cur_[i] + (t - cur_[i]) * a : t;
        // Chegou perto o bastante: encosta no alvo (evita rastro infinito).
        if (infos_[i].smooth && std::abs(t - cur_[i]) < 1e-5f * std::max(1.0f, std::abs(t)))
            cur_[i] = t;
    }
}

} // namespace vc
