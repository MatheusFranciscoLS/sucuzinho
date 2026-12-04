#include <vc_dsp/ClipCounter.h>

#include <algorithm>
#include <cmath>

namespace vc {

void ClipCounter::push(const float* const* channels, int numChannels, int numSamples) noexcept {
    float peak = 0.0f;
    std::uint32_t found = 0;
    const int nc = std::min(numChannels, kMaxChannels);
    for (int c = 0; c < nc; ++c) {
        const float* d = channels[c];
        if (d == nullptr)
            continue;
        int run = run_[c];
        for (int i = 0; i < numSamples; ++i) {
            const float a = std::abs(d[i]);
            peak = std::max(peak, a);
            if (a >= kThreshold) {
                if (++run == kMinRun)
                    ++found; // conta no momento em que a sequência vira estouro
            } else {
                run = 0;
            }
        }
        run_[c] = run;
    }
    if (found > 0)
        events_.fetch_add(found, std::memory_order_relaxed);
    float cur = peak_.load(std::memory_order_relaxed);
    while (peak > cur && !peak_.compare_exchange_weak(cur, peak, std::memory_order_relaxed)) {
    }
}

void ClipCounter::reset() noexcept {
    base_.store(events_.load(std::memory_order_relaxed), std::memory_order_relaxed);
    peak_.store(0.0f, std::memory_order_relaxed);
}

} // namespace vc
