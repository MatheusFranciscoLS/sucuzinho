#include "TestPlayer.h"

namespace {
bool isCable(const juce::String& name) { return name.containsIgnoreCase("cable"); }
} // namespace

TestPlayer::TestPlayer(AudioEngine& engine) : engine_(engine) {}

TestPlayer::~TestPlayer() { stop(); }

juce::StringArray TestPlayer::monitorChoices() {
    juce::StringArray out;
    juce::AudioDeviceManager probe;
    for (auto* t : probe.getAvailableDeviceTypes())
        if (t->getTypeName() == kModeShared) {
            t->scanForDevices();
            for (auto& n : t->getDeviceNames(false))
                if (!isCable(n))
                    out.add(n);
        }
    return out;
}

juce::String TestPlayer::chosenName() const { return engine_.settings().getValue(kSettingKey); }

void TestPlayer::setChosenName(const juce::String& name) {
    engine_.settings().setValue(kSettingKey, name);
    engine_.settings().saveIfNeeded();
}

void TestPlayer::setClip(AudioEngine::TestClip clip) {
    stop();
    clip_ = std::move(clip);
}

double TestPlayer::clipSeconds() const noexcept {
    return clip_.sampleRate > 0.0 ? clip_.original.getNumSamples() / clip_.sampleRate : 0.0;
}

juce::String TestPlayer::play(bool processed) {
    if (!hasClip())
        return txt("Ainda não há gravação. Grave um teste primeiro.");
    return playBuffer(processed ? clip_.processed : clip_.original, clip_.sampleRate);
}

juce::String TestPlayer::playBuffer(const juce::AudioBuffer<float>& src, double srcRate, bool loop) {
    stop();

    const auto wanted = chosenName();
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
        return txt("Não foi possível abrir o fone para o teste. Escolha a saída em Configurações. ") + error;
    }
    const auto name = dev->getName();
    if (isCable(name) || name == engine_.choice().output || (wanted.isNotEmpty() && name != wanted)) {
        dm_.closeAudioDevice();
        return txt("A saída do teste (\"") + name +
               txt("\") é o cabo virtual ou a saída do aplicativo. Escolha o seu fone em Configurações, "
                   "para o teste não ir para o Discord/OBS.");
    }

    const int n = src.getNumSamples();
    stereo_.setSize(2, n);
    stereo_.copyFrom(0, 0, src, 0, 0, n);
    stereo_.copyFrom(1, 0, src, 0, 0, n);
    memory_ = std::make_unique<juce::MemoryAudioSource>(stereo_, false, false);
    memory_->setLooping(loop); // em repetição o som volta ao início sem pausa e o "fim" nunca chega
    transport_.setSource(memory_.get(), 0, nullptr, srcRate, 2);
    transport_.setPosition(0.0);
    player_.setSource(&transport_);
    dm_.addAudioCallback(&player_);
    transport_.start();
    playing_ = true;
    startTimerHz(10);
    return {};
}

void TestPlayer::stop() {
    stopTimer();
    if (!playing_ && dm_.getCurrentAudioDevice() == nullptr)
        return;
    transport_.stop();
    dm_.removeAudioCallback(&player_);
    player_.setSource(nullptr);
    transport_.setSource(nullptr);
    memory_.reset();
    dm_.closeAudioDevice();
    playing_ = false;
}

double TestPlayer::progress() const {
    const double len = transport_.getLengthInSeconds();
    return playing_ && len > 0.0 ? std::min(1.0, transport_.getCurrentPosition() / len) : 0.0;
}

void TestPlayer::timerCallback() {
    if (playing_ && transport_.hasStreamFinished()) {
        stop();
        if (onFinished)
            onFinished();
    }
}
