#include <vc_dsp/Effects.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace vc {

namespace {
constexpr ParamInfo kEchoParams[] = {
    {"time", "Tempo", "ms", 20.0f, 1500.0f, 350.0f},
    {"feedback", "Repetições", "", 0.0f, 0.95f, 0.35f},
    {"mix", "Mistura", "", 0.0f, 1.0f, 0.35f},
    {"tone", "Tom dos ecos", "Hz", 1000.0f, 20000.0f, 6000.0f},
};
constexpr ParamInfo kChorusParams[] = {
    {"rate", "Velocidade", "Hz", 0.1f, 5.0f, 0.8f},
    {"depth", "Profundidade", "ms", 0.0f, 8.0f, 3.0f},
    {"mix", "Mistura", "", 0.0f, 1.0f, 0.5f},
};
constexpr ParamInfo kFlangerParams[] = {
    {"rate", "Velocidade", "Hz", 0.05f, 5.0f, 0.25f},
    {"depth", "Profundidade", "", 0.0f, 1.0f, 0.7f},
    {"feedback", "Realimentação", "", -0.9f, 0.9f, 0.4f},
    {"mix", "Mistura", "", 0.0f, 1.0f, 0.5f},
};
constexpr ParamInfo kReverbParams[] = {
    {"size", "Tamanho", "", 0.0f, 1.0f, 0.5f},
    {"damping", "Abafamento", "", 0.0f, 1.0f, 0.5f},
    {"mix", "Mistura", "", 0.0f, 1.0f, 0.3f},
};
constexpr double kTwoPi = 2.0 * std::numbers::pi;
} // namespace

// ---------------------------------------------------------------- Echo
Echo::Echo() : Effect("echo", "Eco", kEchoParams) {}

void Echo::onPrepare(const ProcessSpec& s) {
    for (auto& d : dl_)
        d.init(static_cast<int>(1.5 * s.sampleRate) + 16);
    lp_ = {};
}

void Echo::onReset() noexcept {
    for (auto& d : dl_)
        d.clear();
    lp_ = {};
}

void Echo::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float sr = static_cast<float>(spec_.sampleRate);
    const float d0 = prev(0) * 0.001f * sr, d1 = cur(0) * 0.001f * sr; // o tempo desliza dentro do bloco
    const float fb = cur(1), m0 = prev(2), m1 = cur(2);
    const bool toneOn = cur(3) < 0.45f * sr && cur(3) < 19000.0f;
    const float a = 1.0f - std::exp(-2.0f * static_cast<float>(std::numbers::pi) * cur(3) / sr);

    for (int c = 0; c < numCh; ++c) {
        auto& dl = dl_[static_cast<size_t>(c)];
        float& lp = lp_[static_cast<size_t>(c)];
        for (int i = 0; i < n; ++i) {
            const float t = static_cast<float>(i + 1) / static_cast<float>(n);
            const float wet = dl.tap(std::max(1.0f, d0 + (d1 - d0) * t));
            lp = toneOn ? lp + a * (wet - lp) : wet;
            const float x = ch[c][i];
            dl.write(x + fb * lp);
            ch[c][i] = x + (m0 + (m1 - m0) * t) * wet;
        }
    }
}

// ---------------------------------------------------------------- Chorus
Chorus::Chorus() : Effect("chorus", "Coro", kChorusParams) {}

void Chorus::onPrepare(const ProcessSpec& s) {
    for (auto& d : dl_)
        d.init(static_cast<int>(0.05 * s.sampleRate));
    phase_ = 0;
}

void Chorus::onReset() noexcept {
    for (auto& d : dl_)
        d.clear();
    phase_ = 0;
}

void Chorus::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float sr = static_cast<float>(spec_.sampleRate);
    const double inc = kTwoPi * cur(0) / spec_.sampleRate;
    const float base = 0.014f * sr; // 14 ms
    const float dep0 = prev(1) * 0.001f * sr, dep1 = cur(1) * 0.001f * sr;
    const float m0 = prev(2), m1 = cur(2);

    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i + 1) / static_cast<float>(n);
        const float depth = dep0 + (dep1 - dep0) * t, mix = m0 + (m1 - m0) * t;
        const float l1 = static_cast<float>(std::sin(phase_));
        const float l2 = static_cast<float>(std::sin(phase_ + 0.5 * std::numbers::pi)); // segunda voz, defasada
        phase_ += inc;
        if (phase_ > kTwoPi)
            phase_ -= kTwoPi;
        for (int c = 0; c < numCh; ++c) {
            auto& dl = dl_[static_cast<size_t>(c)];
            const float wet = 0.5f * (dl.tap(base + depth * l1) + dl.tap(base + depth * l2));
            const float x = ch[c][i];
            dl.write(x);
            ch[c][i] = x * (1.0f - mix) + wet * mix;
        }
    }
}

// ---------------------------------------------------------------- Flanger
Flanger::Flanger() : Effect("flanger", "Flanger", kFlangerParams) {}

void Flanger::onPrepare(const ProcessSpec& s) {
    for (auto& d : dl_)
        d.init(static_cast<int>(0.01 * s.sampleRate));
    phase_ = 0;
}

void Flanger::onReset() noexcept {
    for (auto& d : dl_)
        d.clear();
    phase_ = 0;
}

void Flanger::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float sr = static_cast<float>(spec_.sampleRate);
    const double inc = kTwoPi * cur(0) / spec_.sampleRate;
    const float dMin = 0.0003f * sr, dSpan = (0.004f - 0.0003f) * sr; // 0,3 ms a 4 ms
    const float dep0 = prev(1), dep1 = cur(1);
    const float fb = cur(2), m0 = prev(3), m1 = cur(3);

    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i + 1) / static_cast<float>(n);
        const float depth = dep0 + (dep1 - dep0) * t, mix = m0 + (m1 - m0) * t;
        const float delay = dMin + depth * dSpan * (0.5f + 0.5f * static_cast<float>(std::sin(phase_)));
        phase_ += inc;
        if (phase_ > kTwoPi)
            phase_ -= kTwoPi;
        for (int c = 0; c < numCh; ++c) {
            auto& dl = dl_[static_cast<size_t>(c)];
            const float wet = dl.tap(delay);
            const float x = ch[c][i];
            dl.write(x + fb * wet);
            ch[c][i] = x * (1.0f - mix) + wet * mix;
        }
    }
}

// ---------------------------------------------------------------- Reverb (Schroeder/Freeverb)
Reverb::Reverb() : Effect("reverb", "Reverberação", kReverbParams) {}

void Reverb::onPrepare(const ProcessSpec& s) {
    static constexpr int kCombLen[kCombs] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    static constexpr int kAllpassLen[kAllpass] = {556, 441, 341, 225};
    const double scale = s.sampleRate / 44100.0;
    for (int c = 0; c < kMaxChannels; ++c) {
        const int spread = c * 23; // canais com tamanhos levemente diferentes
        for (int k = 0; k < kCombs; ++k)
            combs_[static_cast<size_t>(c)][static_cast<size_t>(k)] =
                Comb{std::vector<float>(static_cast<size_t>(std::lround((kCombLen[k] + spread) * scale)), 0.0f), 0, 0.0f};
        for (int k = 0; k < kAllpass; ++k)
            aps_[static_cast<size_t>(c)][static_cast<size_t>(k)] =
                Allpass{std::vector<float>(static_cast<size_t>(std::lround((kAllpassLen[k] + spread) * scale)), 0.0f), 0};
    }
}

void Reverb::onReset() noexcept {
    for (auto& ch : combs_)
        for (auto& cb : ch) {
            std::fill(cb.buf.begin(), cb.buf.end(), 0.0f);
            cb.pos = 0;
            cb.store = 0.0f;
        }
    for (auto& ch : aps_)
        for (auto& ap : ch) {
            std::fill(ap.buf.begin(), ap.buf.end(), 0.0f);
            ap.pos = 0;
        }
}

void Reverb::process(float* const* ch, int numCh, int n) noexcept {
    beginBlock(n);
    const float feedback = 0.7f + 0.28f * cur(0);
    const float damp = 0.4f * cur(1);
    const float m0 = prev(2), m1 = cur(2);
    constexpr float kInGain = 0.015f, kWetGain = 3.0f, kApFeedback = 0.5f;

    for (int c = 0; c < numCh; ++c) {
        auto& combs = combs_[static_cast<size_t>(c)];
        auto& aps = aps_[static_cast<size_t>(c)];
        for (int i = 0; i < n; ++i) {
            const float x = ch[c][i];
            const float in = x * kInGain;
            float sum = 0.0f;
            for (auto& cb : combs) {
                const float out = cb.buf[static_cast<size_t>(cb.pos)];
                cb.store = out * (1.0f - damp) + cb.store * damp;
                cb.buf[static_cast<size_t>(cb.pos)] = in + cb.store * feedback;
                if (++cb.pos >= static_cast<int>(cb.buf.size()))
                    cb.pos = 0;
                sum += out;
            }
            for (auto& ap : aps) {
                const float bufOut = ap.buf[static_cast<size_t>(ap.pos)];
                ap.buf[static_cast<size_t>(ap.pos)] = sum + bufOut * kApFeedback;
                sum = -sum + bufOut;
                if (++ap.pos >= static_cast<int>(ap.buf.size()))
                    ap.pos = 0;
            }
            const float mix = m0 + (m1 - m0) * static_cast<float>(i + 1) / static_cast<float>(n);
            ch[c][i] = x * (1.0f - mix) + sum * kWetGain * mix;
        }
    }
}

} // namespace vc
