#include <vc_dsp/LevelMeter.h>

#include <algorithm>
#include <cmath>

namespace vc {

Levels measureBlock(const float* data, int numSamples) noexcept {
    if (data == nullptr || numSamples <= 0)
        return {};
    float peak = 0.0f;
    double sumSq = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        const float s = data[i];
        peak = std::max(peak, std::abs(s));
        sumSq += static_cast<double>(s) * s;
    }
    return {peak, static_cast<float>(std::sqrt(sumSq / numSamples))};
}

float gainToDecibels(float gain) noexcept {
    if (gain <= 0.0f)
        return kMinDecibels;
    return std::max(kMinDecibels, 20.0f * std::log10(gain));
}

namespace {
// Guarda o maior valor; só um escritor, então load/store relaxados bastam para o valor em si,
// e compare_exchange protege contra a corrida com read() zerando ao mesmo tempo.
void storeMax(std::atomic<float>& target, float value) noexcept {
    float cur = target.load(std::memory_order_relaxed);
    while (value > cur && !target.compare_exchange_weak(cur, value, std::memory_order_relaxed)) {
    }
}
} // namespace

void LevelMeter::push(const float* const* channels, int numChannels, int numSamples) noexcept {
    float peak = 0.0f;
    float rms = 0.0f;
    for (int c = 0; c < numChannels; ++c) {
        const auto lv = measureBlock(channels[c], numSamples);
        peak = std::max(peak, lv.peak);
        rms = std::max(rms, lv.rms);
    }
    storeMax(peak_, peak);
    storeMax(rms_, rms);
}

Levels LevelMeter::read() noexcept {
    return {peak_.exchange(0.0f, std::memory_order_relaxed), rms_.exchange(0.0f, std::memory_order_relaxed)};
}

} // namespace vc
