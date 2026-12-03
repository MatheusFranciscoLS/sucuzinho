#include "LiveMonitor.h"
#include "TestPlayer.h"

namespace {
bool isCable(const juce::String& name) { return name.containsIgnoreCase("cable"); }
} // namespace

LiveMonitor::LiveMonitor(AudioEngine& engine) : engine_(engine) {
    volume_.store(static_cast<float>(engine.settings().getDoubleValue("monitorVolume", 0.7)));
}

LiveMonitor::~LiveMonitor() { stop(); }

juce::String LiveMonitor::deviceName() const {
    auto* d = const_cast<juce::AudioDeviceManager&>(dm_).getCurrentAudioDevice();
    return d ? d->getName() : juce::String();
}

juce::String LiveMonitor::start() {
    stop();
    if (!engine_.status().running)
        return txt("O áudio ainda não está ligado (microfone -> cabo). Confira em Configurações.");

    const auto wanted = engine_.settings().getValue(TestPlayer::kSettingKey); // mesma saída escolhida para o teste
    juce::String error;
    if (wanted.isEmpty()) {
        error = dm_.initialise(0, 2, nullptr, true);
    } else {
        juce::XmlElement xml("DEVICESETUP");
        xml.setAttribute("deviceType", kModeShared);
        xml.setAttribute("audioInputDeviceName", "");
        xml.setAttribute("audioOutputDeviceName", wanted);
        error = dm_.initialise(0, 2, &xml, false);
    }
    auto* dev = dm_.getCurrentAudioDevice();
    if (error.isNotEmpty() || dev == nullptr) {
        dm_.closeAudioDevice();
        return txt("Não foi possível abrir o fone. Escolha a saída em Configurações (\"Fone do teste\"). ") + error;
    }
    const auto name = dev->getName();
    if (isCable(name) || name == engine_.choice().output || (wanted.isNotEmpty() && name != wanted)) {
        dm_.closeAudioDevice();
        return txt("A saída do retorno (\"") + name +
               txt("\") é o cabo virtual ou a saída do aplicativo. Escolha o seu fone em Configurações (\"Fone do teste\"), "
                   "para a sua voz não ir duas vezes para o Discord/OBS.");
    }
    engine_.setMonitorTap(true);
    dm_.addAudioCallback(this);
    running_ = true;
    return {};
}

void LiveMonitor::stop() {
    engine_.setMonitorTap(false);
    if (!running_ && dm_.getCurrentAudioDevice() == nullptr)
        return;
    dm_.removeAudioCallback(this);
    dm_.closeAudioDevice();
    running_ = false;
}

void LiveMonitor::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    const double dst = device->getCurrentSampleRate();
    dstRate_.store(dst);
    const double src = engine_.sampleRate();
    // alvo: um buffer do motor + um buffer do fone (em amostras do motor) + folga de 3 ms
    const double engineBuf = std::max(1, engine_.status().bufferSize);
    target_.store(engineBuf + device->getCurrentBufferSizeSamples() * src / dst + 0.003 * src);
    tmp_.assign(static_cast<size_t>(std::max(1, device->getCurrentBufferSizeSamples())) * 4, 0.0f);
    gain_ = 0.0f;
}

void LiveMonitor::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* out, int numOut,
                                                   int numSamples, const juce::AudioIODeviceCallbackContext&) {
    const juce::ScopedNoDenormals noDenormals;
    int done = 0;
    while (done < numSamples) {
        const int m = std::min(numSamples - done, static_cast<int>(tmp_.size()));
        if (m <= 0)
            break;
        engine_.monitorBuffer().read(tmp_.data(), m, engine_.sampleRate(), dstRate_.load(std::memory_order_relaxed),
                                     target_.load(std::memory_order_relaxed));
        const float g = std::clamp(volume_.load(std::memory_order_relaxed), 0.0f, 1.0f);
        const float dg = (g - gain_) / static_cast<float>(m);
        for (int i = 0; i < m; ++i) {
            gain_ += dg;
            tmp_[static_cast<size_t>(i)] = std::clamp(tmp_[static_cast<size_t>(i)] * gain_, -1.0f, 1.0f);
        }
        gain_ = g;
        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr)
                std::memcpy(out[c] + done, tmp_.data(), sizeof(float) * static_cast<size_t>(m));
        done += m;
    }
}
