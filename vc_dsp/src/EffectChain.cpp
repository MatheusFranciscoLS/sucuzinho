#include <vc_dsp/EffectChain.h>

#include <algorithm>

namespace vc {

namespace {
uint64_t pack(const std::array<int, kEffectCount>& o) noexcept {
    uint64_t v = 0;
    for (size_t i = 0; i < o.size(); ++i)
        v |= static_cast<uint64_t>(o[i]) << (4 * i);
    return v;
}
} // namespace

EffectChain::EffectChain() {
    fx_[kGate] = std::make_unique<NoiseGate>();
    fx_[kPitchFormant] = std::make_unique<PitchFormant>();
    fx_[kDistortion] = std::make_unique<Distortion>();
    fx_[kModulation] = std::make_unique<Modulation>();
    fx_[kEqualizer] = std::make_unique<Equalizer>();
    fx_[kCompressor] = std::make_unique<Compressor>();
    fx_[kChorus] = std::make_unique<Chorus>();
    fx_[kFlanger] = std::make_unique<Flanger>();
    fx_[kEcho] = std::make_unique<Echo>();
    fx_[kReverb] = std::make_unique<Reverb>();
    fx_[kVolume] = std::make_unique<Volume>();
    order_.store(pack(defaultOrder()));
}

EffectChain::~EffectChain() = default;

std::array<int, kEffectCount> EffectChain::defaultOrder() noexcept {
    return {kGate, kPitchFormant, kDistortion, kModulation, kEqualizer, kCompressor,
            kChorus, kFlanger, kEcho, kReverb, kVolume};
}

void EffectChain::setEnabled(int id, bool on) noexcept {
    if (id < 0 || id >= kEffectCount)
        return;
    if (on)
        mask_.fetch_or(1u << id);
    else
        mask_.fetch_and(~(1u << id));
}

bool EffectChain::setOrder(const std::array<int, kEffectCount>& order) noexcept {
    uint32_t seen = 0;
    for (int id : order) {
        if (id < 0 || id >= kEffectCount || (seen >> id & 1u))
            return false;
        seen |= 1u << id;
    }
    order_.store(pack(order));
    return true;
}

std::array<int, kEffectCount> EffectChain::order() const noexcept {
    std::array<int, kEffectCount> o{};
    const uint64_t v = order_.load();
    for (size_t i = 0; i < o.size(); ++i)
        o[i] = static_cast<int>((v >> (4 * i)) & 15u);
    return o;
}

void EffectChain::prepare(const ProcessSpec& spec) {
    spec_ = spec;
    spec_.numChannels = std::clamp(spec.numChannels, 1, kMaxChannels);
    spec_.maxBlockSize = std::max(1, spec.maxBlockSize);
    for (auto& d : dry_)
        d.assign(static_cast<size_t>(spec_.maxBlockSize), 0.0f);
    for (auto& f : fx_)
        f->prepare(spec_);
    active_ = {};
}

void EffectChain::reset() noexcept {
    for (auto& f : fx_)
        f->reset();
    active_ = {};
}

int EffectChain::latencySamples() const noexcept {
    const uint32_t mask = mask_.load(std::memory_order_relaxed);
    int total = 0;
    for (int i = 0; i < kEffectCount; ++i)
        if (mask >> i & 1u)
            total += fx_[static_cast<size_t>(i)]->latencySamples();
    return total;
}

void EffectChain::process(float* const* ch, int numCh, int n) noexcept {
    numCh = std::clamp(numCh, 1, spec_.numChannels);
    const uint32_t mask = mask_.load(std::memory_order_relaxed);
    const uint64_t order = order_.load(std::memory_order_relaxed);

    for (int done = 0; done < n; done += spec_.maxBlockSize) {
        const int m = std::min(spec_.maxBlockSize, n - done);
        std::array<float*, kMaxChannels> p{};
        for (int c = 0; c < numCh; ++c)
            p[static_cast<size_t>(c)] = ch[c] + done;

        for (int slot = 0; slot < kEffectCount; ++slot) {
            const int id = static_cast<int>((order >> (4 * slot)) & 15u);
            const bool enabled = mask >> id & 1u;
            auto& wasActive = active_[static_cast<size_t>(id)];
            if (!enabled && !wasActive)
                continue;

            const bool fadeIn = enabled && !wasActive, fadeOut = !enabled && wasActive;
            auto& fx = *fx_[static_cast<size_t>(id)];
            if (fadeIn) {
                fx.reset(); // começa limpo (sem eco de antes) e já no valor dos parâmetros
                wasActive = true;
            }
            const bool fade = fadeIn || fadeOut;
            if (fade)
                for (int c = 0; c < numCh; ++c)
                    std::copy_n(p[static_cast<size_t>(c)], m, dry_[static_cast<size_t>(c)].data());

            fx.process(p.data(), numCh, m);

            if (fade) { // cruza o som sem efeito com o som com efeito ao longo do bloco
                for (int c = 0; c < numCh; ++c) {
                    float* wet = p[static_cast<size_t>(c)];
                    const float* dry = dry_[static_cast<size_t>(c)].data();
                    for (int i = 0; i < m; ++i) {
                        const float w = static_cast<float>(i + 1) / static_cast<float>(m);
                        const float amount = fadeIn ? w : 1.0f - w;
                        wet[i] = dry[i] + (wet[i] - dry[i]) * amount;
                    }
                }
            }
            if (fadeOut)
                wasActive = false;
        }
    }
}

} // namespace vc
