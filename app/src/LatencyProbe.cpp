#include "LatencyProbe.h"
#include "Text.h"

#include <vc_core/DeviceNames.h>
#include <vc_dsp/ClickProbe.h>

#include <algorithm>

namespace {
constexpr int kListenMs = 700; // tempo de captura por clique
constexpr int kTickMs = 50;
} // namespace

LatencyProbe::LatencyProbe(AudioEngine& engine) : engine_(engine) {}

LatencyProbe::~LatencyProbe() {
    stopTimer();
    dm_.removeAudioCallback(this);
    dm_.closeAudioDevice();
}

void LatencyProbe::finish(const Result& r) {
    stopTimer();
    capturing_.store(false, std::memory_order_release);
    dm_.removeAudioCallback(this);
    dm_.closeAudioDevice();
    phase_ = Phase::Idle;
    if (auto cb = std::move(done_))
        cb(r);
}

bool LatencyProbe::start(std::function<void(const Result&)> done) {
    if (busy())
        return false;
    done_ = std::move(done);
    const auto fail = [this](const juce::String& msg) {
        Result r;
        r.message = msg;
        if (auto cb = std::move(done_))
            cb(r);
        return true;
    };

    const auto st = engine_.status();
    const auto choice = engine_.choice();
    if (!st.running || st.sampleRate <= 0)
        return fail(txt("O áudio precisa estar ligado para medir."));
    if (!choice.output.startsWithIgnoreCase(juce::String(vc::kCableInputPrefix.data(), vc::kCableInputPrefix.size())))
        return fail(txt("A saída do Sucuzinho precisa ser o CABLE Input para medir pelo cabo."));
    juce::String capture;
    for (const auto& n : engine_.inputNames())
        if (n.startsWithIgnoreCase(juce::String(vc::kCableOutputPrefix.data(), vc::kCableOutputPrefix.size()))) {
            capture = n;
            break;
        }
    if (capture.isEmpty())
        return fail(txt("O CABLE Output não foi encontrado. Instale o VB-Cable."));

    juce::XmlElement xml("DEVICESETUP");
    xml.setAttribute("deviceType", choice.mode);
    xml.setAttribute("audioInputDeviceName", capture);
    xml.setAttribute("audioOutputDeviceName", juce::String());
    xml.setAttribute("audioDeviceRate", st.sampleRate);
    dm_.closeAudioDevice();
    const auto err = dm_.initialise(1, 0, &xml, false);
    auto* dev = dm_.getCurrentAudioDevice();
    if (err.isNotEmpty() || dev == nullptr)
        return fail(txt("Não consegui abrir o CABLE Output: ") + err);
    rate_ = dev->getCurrentSampleRate();
    if (std::abs(rate_ - st.sampleRate) > 1.0) {
        dm_.closeAudioDevice();
        return fail(txt("O CABLE Output usa ") + juce::String(rate_, 0) + txt(" Hz e o Sucuzinho ") + juce::String(st.sampleRate, 0) +
                    txt(" Hz. Deixe os dois na mesma taxa para medir."));
    }

    click_ = vc::makeClick(rate_);
    cap_.assign(static_cast<std::size_t>(rate_ * (kListenMs + 400) / 1000.0), 0.0f);
    capSize_.store(0);
    capturing_.store(false);
    latenciesMs_.clear();
    round_ = 0;
    ticksInPhase_ = 0;
    phase_ = Phase::Warmup; // meio segundo para o dispositivo de captura estabilizar
    dm_.addAudioCallback(this);
    startTimer(kTickMs);
    return true;
}

void LatencyProbe::audioDeviceIOCallbackWithContext(const float* const* in, int numIn, float* const*, int, int numSamples,
                                                    const juce::AudioIODeviceCallbackContext&) {
    if (!capturing_.load(std::memory_order_acquire) || numIn < 1 || in[0] == nullptr)
        return;
    const int have = capSize_.load(std::memory_order_relaxed);
    if (have == 0) // o bloco termina agora: a primeira amostra foi capturada numSamples/taxa antes
        capFirstTicks_.store(juce::Time::getHighResolutionTicks() -
                                 juce::Time::secondsToHighResolutionTicks(static_cast<double>(numSamples) / rate_),
                             std::memory_order_relaxed);
    const int room = static_cast<int>(cap_.size()) - have;
    const int n = std::min(room, numSamples);
    if (n > 0)
        std::memcpy(cap_.data() + have, in[0], sizeof(float) * static_cast<std::size_t>(n));
    capSize_.store(have + std::max(n, 0), std::memory_order_release);
}

void LatencyProbe::timerCallback() {
    ++ticksInPhase_;
    if (phase_ == Phase::Warmup) {
        if (ticksInPhase_ * kTickMs < 500)
            return;
        capSize_.store(0);
        capturing_.store(true, std::memory_order_release);
        engine_.armLatencyProbe();
        phase_ = Phase::Listening;
        ticksInPhase_ = 0;
        return;
    }
    if (ticksInPhase_ * kTickMs < kListenMs)
        return;
    capturing_.store(false, std::memory_order_release);
    const int n = capSize_.load(std::memory_order_acquire);
    const auto hit = vc::findClick(cap_.data(), n, click_);
    if (hit.index >= 0 && engine_.probeCount() > 0) {
        const double emit = juce::Time::highResolutionTicksToSeconds(engine_.probeEmitTicks());
        const double seen = juce::Time::highResolutionTicksToSeconds(capFirstTicks_.load()) + static_cast<double>(hit.index) / rate_;
        const double ms = (seen - emit) * 1000.0;
        if (ms > 0.0 && ms < kListenMs)
            latenciesMs_.push_back(ms);
    }
    if (++round_ < kRounds) {
        capSize_.store(0);
        capturing_.store(true, std::memory_order_release);
        engine_.armLatencyProbe();
        ticksInPhase_ = 0;
        return;
    }

    Result r;
    r.hits = static_cast<int>(latenciesMs_.size());
    if (r.hits == 0) {
        r.message = txt("Não ouvi o clique no CABLE Output. Confira se a saída é o CABLE Input e se o cabo está funcionando.");
    } else {
        auto v = latenciesMs_;
        std::sort(v.begin(), v.end());
        r.ok = true;
        r.minMs = v.front();
        r.maxMs = v.back();
        r.medianMs = v[v.size() / 2];
    }
    finish(r);
}
