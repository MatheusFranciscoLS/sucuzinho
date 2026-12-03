#include <vc_dsp/Effects.h>

#include <algorithm>
#include <cmath>

namespace vc {

namespace {
constexpr ParamInfo kVolumeParams[] = {{"gain", "Volume", "dB", -60.0f, 12.0f, 0.0f}};
constexpr ParamInfo kGateParams[] = {
    {"threshold", "Limiar", "dB", -80.0f, 0.0f, -50.0f},
    {"attack", "Ataque", "ms", 0.1f, 50.0f, 1.0f},
    {"release", "Liberação", "ms", 5.0f, 500.0f, 100.0f},
    {"range", "Redução", "dB", -80.0f, 0.0f, -80.0f},
};
constexpr ParamInfo kCompParams[] = {
    {"threshold", "Limiar", "dB", -60.0f, 0.0f, -18.0f},
    {"ratio", "Razão", ":1", 1.0f, 20.0f, 4.0f},
    {"attack", "Ataque", "ms", 0.1f, 100.0f, 10.0f},
    {"release", "Liberação", "ms", 10.0f, 1000.0f, 120.0f},
    {"makeup", "Ganho final", "dB", 0.0f, 24.0f, 0.0f},
};

float gainFromDb(float db, float minDb) noexcept { return db <= minDb + 0.01f ? 0.0f : dbToGain(db); }
} // namespace

// ---------------------------------------------------------------- Volume
Volume::Volume() : Effect("volume", "Volume", kVolumeParams) {}

void Volume::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float g0 = gainFromDb(prev(0), -60.0f), g1 = gainFromDb(cur(0), -60.0f);
    const float step = (g1 - g0) / static_cast<float>(n);
    for (int c = 0; c < numCh; ++c) {
        float g = g0;
        for (int i = 0; i < n; ++i) {
            g += step;
            ch[c][i] *= g;
        }
    }
}

// ---------------------------------------------------------------- NoiseGate
NoiseGate::NoiseGate() : Effect("gate", "Redutor de ruído", kGateParams) {}

void NoiseGate::onReset() noexcept {
    env_ = gain_ = hold_ = 0.0f;
    open_ = false;
}

void NoiseGate::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float sr = static_cast<float>(spec_.sampleRate);
    const float openThr = dbToGain(cur(0)), closeThr = openThr * 0.7f; // histerese de 3 dB
    // Ataque: tempo para chegar a 90% da abertura. Liberação: tempo para o ganho cair 60 dB.
    const float aAtk = 1.0f - std::exp(-2.3f / (cur(1) * 0.001f * sr));
    const float aRel = 1.0f - std::exp(-6.9f / (cur(2) * 0.001f * sr));
    const float floorGain = gainFromDb(cur(3), -80.0f);
    const float envDecay = std::exp(-1.0f / (0.02f * sr));
    const float holdSamples = 0.02f * sr;

    for (int i = 0; i < n; ++i) {
        float level = 0.0f;
        for (int c = 0; c < numCh; ++c)
            level = std::max(level, std::abs(ch[c][i]));
        env_ = std::max(level, env_ * envDecay);

        if (!open_) {
            if (env_ > openThr) {
                open_ = true;
                hold_ = holdSamples;
            }
        } else if (env_ >= closeThr) {
            hold_ = holdSamples;
        } else if (hold_ > 0.0f) {
            hold_ -= 1.0f;
        } else {
            open_ = false;
        }

        const float target = open_ ? 1.0f : floorGain;
        gain_ += (target - gain_) * (open_ ? aAtk : aRel);
        for (int c = 0; c < numCh; ++c)
            ch[c][i] *= gain_;
    }
}

// ---------------------------------------------------------------- Compressor
Compressor::Compressor() : Effect("compressor", "Compressor", kCompParams) {}

void Compressor::onReset() noexcept { ms_ = gr_ = 0.0f; }

void Compressor::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float sr = static_cast<float>(spec_.sampleRate);
    const float thr = cur(0), ratio = cur(1), makeup = cur(4);
    const float aDet = 1.0f - std::exp(-1.0f / (0.005f * sr)); // detector RMS de 5 ms
    const float aAtk = 1.0f - std::exp(-1.0f / (cur(2) * 0.001f * sr));
    const float aRel = 1.0f - std::exp(-1.0f / (cur(3) * 0.001f * sr));
    constexpr float kKnee = 6.0f; // dB
    const float slope = 1.0f / ratio - 1.0f;

    for (int i = 0; i < n; ++i) {
        float p = 0.0f;
        for (int c = 0; c < numCh; ++c)
            p += ch[c][i] * ch[c][i];
        ms_ += (p / static_cast<float>(numCh) - ms_) * aDet;

        const float level = 10.0f * std::log10(ms_ + 1e-12f); // dB RMS
        const float over = level - thr;
        float reduction = 0.0f; // dB, >= 0
        if (2.0f * over > kKnee)
            reduction = -slope * over;
        else if (2.0f * over > -kKnee) {
            const float t = over + kKnee * 0.5f;
            reduction = -slope * t * t / (2.0f * kKnee);
        }
        gr_ += (reduction - gr_) * (reduction > gr_ ? aAtk : aRel);

        const float g = dbToGain(makeup - gr_);
        for (int c = 0; c < numCh; ++c)
            ch[c][i] *= g;
    }
}

} // namespace vc
