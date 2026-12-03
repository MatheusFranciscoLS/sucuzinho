#pragma once
// Cadeia de efeitos com ordem configurável e liga/desliga sem estalo.
// Mudanças (ordem, liga/desliga, parâmetros) podem vir de qualquer thread; process() só lê atômicos.
#include <vc_dsp/Effects.h>
#include <vc_dsp/PitchFormant.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace vc {

enum EffectId : int { kGate, kPitchFormant, kDistortion, kModulation, kEqualizer, kCompressor, kChorus, kFlanger,
                      kEcho, kReverb, kVolume, kEffectCount };

class EffectChain final : public IVoiceProcessor {
public:
    EffectChain();
    ~EffectChain() override;

    Effect& effect(int id) noexcept { return *fx_[static_cast<size_t>(id)]; }
    const Effect& effect(int id) const noexcept { return *fx_[static_cast<size_t>(id)]; }

    void setEnabled(int id, bool on) noexcept;
    bool isEnabled(int id) const noexcept { return (mask_.load(std::memory_order_relaxed) >> id) & 1u; }

    // order: permutação de 0..kEffectCount-1. Devolve false (e não muda nada) se for inválida.
    bool setOrder(const std::array<int, kEffectCount>& order) noexcept;
    std::array<int, kEffectCount> order() const noexcept;
    static std::array<int, kEffectCount> defaultOrder() noexcept;

    void prepare(const ProcessSpec& spec) override;
    void process(float* const* ch, int numCh, int n) noexcept override;
    void reset() noexcept override;
    int latencySamples() const noexcept override; // soma dos efeitos ligados

private:
    std::array<std::unique_ptr<Effect>, kEffectCount> fx_;
    std::atomic<uint32_t> mask_{0};
    std::atomic<uint64_t> order_{0};
    std::array<bool, kEffectCount> active_{}; // só a thread de áudio mexe
    std::array<std::vector<float>, kMaxChannels> dry_;
    ProcessSpec spec_;
};

} // namespace vc
