#pragma once
// Pitch (tom) e formant (timbre) com signalsmith-stretch (MIT). Os dois juntos porque usam a mesma análise.
#include <vc_dsp/Effect.h>

#include <memory>
#include <vector>

namespace vc {

class PitchFormant final : public Effect { // 0 tom (st), 1 formant (st), 2 manter timbre (0/1)
public:
    PitchFormant();
    ~PitchFormant() override;
    void process(float* const* ch, int numCh, int n) noexcept override;
    int latencySamples() const noexcept override { return latency_; }

private:
    struct Impl;
    void onPrepare(const ProcessSpec&) override;
    void onReset() noexcept override;
    std::unique_ptr<Impl> impl_;
    int latency_ = 0;
};

} // namespace vc
