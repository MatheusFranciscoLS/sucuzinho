#include "AudioEngine.h"

#include <vc_core/DeviceNames.h>
#include <vc_dsp/ClickProbe.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace {
std::vector<std::string> toStd(const juce::StringArray& a) {
    std::vector<std::string> v;
    for (auto& s : a)
        v.push_back(s.toStdString());
    return v;
}
} // namespace

AudioEngine::AudioEngine() {
    juce::PropertiesFile::Options o;
    o.applicationName = "Sucuzinho";
    o.filenameSuffix = ".settings";
    o.folderName = "Sucuzinho";
    o.osxLibrarySubFolder = "Application Support";
    settings_ = std::make_unique<juce::PropertiesFile>(o);
    log_ = std::make_unique<juce::FileLogger>(settings_->getFile().getSiblingFile("engine.log"), "Sucuzinho iniciado",
                                              256 * 1024);

    dm_.addChangeListener(this);
    dm_.addAudioCallback(this);
    loadSettings();
    tryOpen();
    startTimer(1000);
}

AudioEngine::~AudioEngine() {
    stopTimer();
    dm_.removeAudioCallback(this);
    dm_.removeChangeListener(this);
    dm_.closeAudioDevice();
}

juce::AudioIODeviceType* AudioEngine::deviceType(const juce::String& name) {
    for (auto* t : dm_.getAvailableDeviceTypes())
        if (t->getTypeName() == name)
            return t;
    return nullptr;
}

juce::StringArray AudioEngine::inputNames() {
    auto* t = deviceType(desired_.mode);
    if (t == nullptr)
        return {};
    t->scanForDevices();
    return t->getDeviceNames(true);
}

juce::StringArray AudioEngine::outputNames() {
    auto* t = deviceType(desired_.mode);
    if (t == nullptr)
        return {};
    t->scanForDevices();
    return t->getDeviceNames(false);
}

bool AudioEngine::cableInstalled() { return vc::findDevice(toStd(outputNames()), vc::kCableInputPrefix) >= 0; }

void AudioEngine::loadSettings() {
    limiterOn_.store(settings_->getBoolValue("limiter", true));
    setOutputPitch(static_cast<float>(settings_->getDoubleValue("outputPitch", 0.0)));
    noiseOn_.store(settings_->getBoolValue("noise", false));
    noiseAmount_.store(static_cast<float>(settings_->getDoubleValue("noiseAmount", 1.0)));
    desired_.mode = settings_->getValue("mode", kModeShared);
    if (desired_.mode != kModeShared && desired_.mode != kModeLowLatency)
        desired_.mode = kModeShared;
    desired_.input = settings_->getValue("input");
    desired_.output = settings_->getValue("output");
    desired_.sampleRate = settings_->getDoubleValue("sampleRate", 0.0);
    desired_.bufferSize = settings_->getIntValue("bufferSize", 0);

    // Primeira vez (ou dispositivo salvo sumiu): sugere microfone e CABLE Input.
    const auto ins = toStd(inputNames());
    const auto outs = toStd(outputNames());
    if (desired_.input.isEmpty()) {
        const int i = vc::pickInputDevice(ins, {});
        if (i >= 0)
            desired_.input = ins[static_cast<size_t>(i)];
    }
    if (desired_.output.isEmpty()) {
        const int o = vc::findDevice(outs, vc::kCableInputPrefix);
        if (o >= 0)
            desired_.output = outs[static_cast<size_t>(o)];
    }
}

void AudioEngine::saveSettings() {
    settings_->setValue("mode", desired_.mode);
    settings_->setValue("input", desired_.input);
    settings_->setValue("output", desired_.output);
    settings_->setValue("sampleRate", desired_.sampleRate);
    settings_->setValue("bufferSize", desired_.bufferSize);
    settings_->saveIfNeeded();
}

void AudioEngine::setChoice(const DeviceChoice& c) {
    desired_ = c;
    failedDevicesSnapshot_.clear();
    saveSettings();
    tryOpen();
}

void AudioEngine::tryOpen() {
    passAudio_.store(false, std::memory_order_release);
    stall_.reset();
    silence_.reset();
    silenceWarn_ = false;

    if (desired_.input.isEmpty() || desired_.output.isEmpty()) {
        dm_.closeAudioDevice();
        message_ = desired_.output.isEmpty() && !cableInstalled()
                       ? txt("VB-Cable não encontrado. Instale o VB-Cable (vb-audio.com/Cable) e reinicie o app.")
                       : txt("Escolha o microfone e a saída.");
        notify();
        return;
    }

    const auto ins = inputNames();
    const auto outs = outputNames();
    if (!ins.contains(desired_.input) || !outs.contains(desired_.output)) {
        dm_.closeAudioDevice();
        message_ = "Aguardando dispositivo: " + (!ins.contains(desired_.input) ? desired_.input : desired_.output);
        notify();
        return;
    }

    juce::String err;
    if (!initialised_ || dm_.getCurrentAudioDeviceType() != desired_.mode) {
        // initialise() com XML abre exatamente este par, neste modo, sem cair no padrão do Windows
        // (selectDefaultDeviceOnFailure = false). Evita setCurrentAudioDeviceType(), que abre os padrões.
        juce::XmlElement xml("DEVICESETUP");
        xml.setAttribute("deviceType", desired_.mode);
        xml.setAttribute("audioInputDeviceName", desired_.input);
        xml.setAttribute("audioOutputDeviceName", desired_.output);
        if (desired_.sampleRate > 0)
            xml.setAttribute("audioDeviceRate", desired_.sampleRate);
        if (desired_.bufferSize > 0)
            xml.setAttribute("audioDeviceBufferSize", desired_.bufferSize);
        dm_.closeAudioDevice();
        err = dm_.initialise(2, 2, &xml, false);
        initialised_ = true;
    } else {
        auto s = dm_.getAudioDeviceSetup();
        s.inputDeviceName = desired_.input;
        s.outputDeviceName = desired_.output;
        s.sampleRate = desired_.sampleRate;
        s.bufferSize = desired_.bufferSize;
        s.useDefaultInputChannels = true;
        s.useDefaultOutputChannels = true;
        err = dm_.setAudioDeviceSetup(s, true);
    }
    deviceError_.store(false);
    if (err.containsIgnoreCase("common sample rate"))
        err = txt("o microfone e a saída estão com taxas diferentes no Windows. Use o modo Normal, ou deixe os "
                  "dois com a mesma taxa (ex.: 48000 Hz) em Configurações de som > Propriedades.");
    message_ = err.isNotEmpty() ? "Erro ao abrir: " + err : juce::String();
    // Erro de configuração não se resolve sozinho: só tenta de novo se a lista de dispositivos mudar.
    failedDevicesSnapshot_ = err.isNotEmpty() ? deviceSnapshot() : juce::String();
    verifyRoute();
}

void AudioEngine::verifyRoute() {
    auto* dev = dm_.getCurrentAudioDevice();
    const auto s = dm_.getAudioDeviceSetup();
    const bool sameDevices = s.inputDeviceName == desired_.input && s.outputDeviceName == desired_.output;
    const bool ok = dev != nullptr && dev->isOpen() && dev->isPlaying() && sameDevices &&
                    dm_.getCurrentAudioDeviceType() == desired_.mode && !deviceError_.load();

    if (dev != nullptr && !sameDevices) {
        // O JUCE trocou para outro dispositivo sozinho: fecha para não vazar áudio (ex.: para as caixas de som).
        dm_.closeAudioDevice();
        message_ = "Dispositivo desconectado. Tentando reconectar...";
    } else if (!ok && message_.isEmpty()) {
        message_ = "Dispositivo parado. Tentando reconectar...";
    }
    if (ok) {
        message_.clear();
        if (!settings_->containsKey("input")) // primeira conexão: guarda a escolha automática
            saveSettings();
    }
    passAudio_.store(ok, std::memory_order_release);
    notify();
}

void AudioEngine::changeListenerCallback(juce::ChangeBroadcaster*) { verifyRoute(); }

juce::String AudioEngine::deviceSnapshot() {
    return inputNames().joinIntoString("|") + "#" + outputNames().joinIntoString("|");
}

void AudioEngine::timerCallback() {
    // Aviso de silêncio total na entrada (headset mudo, privacidade do Windows, microfone errado).
    {
        const bool was = silenceWarn_;
        silenceWarn_ = silence_.update(inPeak_.exchange(0.0f, std::memory_order_relaxed), passAudio_.load(std::memory_order_acquire));
        if (silenceWarn_ != was) {
            if (silenceWarn_) {
                ++diag_.silenceAlerts;
                addEvent(txt("Aviso: o microfone está mandando silêncio total."));
            } else {
                addEvent(txt("O microfone voltou a mandar sinal."));
            }
            notify();
        }
    }
    if (failedDevicesSnapshot_.isNotEmpty() && failedDevicesSnapshot_ == deviceSnapshot())
        return;
    auto* dev = dm_.getCurrentAudioDevice();
    const bool healthy = dev != nullptr && dev->isPlaying() && !deviceError_.load();
    if (!healthy) {
        ++diag_.reopens;
        tryOpen();
        return;
    }
    // Aberto e "tocando", mas sem processar blocos (ex.: o serviço de áudio do Windows foi reiniciado e o
    // dispositivo antigo sumiu sem avisar): reabre.
    if (stall_.update(callbacks_.load(std::memory_order_acquire))) {
        ++diag_.stalls;
        ++diag_.reopens;
        message_ = txt("Áudio parado. Reconectando...");
        notify();
        tryOpen();
        return;
    }
    // Um dos dois sumiu sem o JUCE fechar (ex.: só o microfone foi desplugado)?
    if (!inputNames().contains(desired_.input) || !outputNames().contains(desired_.output)) {
        ++diag_.missingDevice;
        ++diag_.reopens;
        tryOpen();
    }
}

juce::Array<double> AudioEngine::sampleRates() const {
    if (auto* d = dm_.getCurrentAudioDevice())
        return d->getAvailableSampleRates();
    return {};
}

juce::Array<int> AudioEngine::bufferSizes() const {
    if (auto* d = dm_.getCurrentAudioDevice())
        return d->getAvailableBufferSizes();
    return {};
}

EngineStatus AudioEngine::status() const {
    EngineStatus st;
    st.running = passAudio_.load();
    st.message = message_;
    st.silentSeconds = silence_.silentSeconds();
    if (silenceWarn_ && st.running)
        st.warning = txt("O microfone está mandando silêncio total há ") + juce::String(st.silentSeconds) +
                     txt(" s. Confira o botão de mudo do headset, a permissão de microfone do Windows e se é o microfone certo.");
    if (auto* d = dm_.getCurrentAudioDevice()) {
        st.sampleRate = d->getCurrentSampleRate();
        st.bufferSize = d->getCurrentBufferSizeSamples();
        st.inputLatency = d->getInputLatencyInSamples();
        st.outputLatency = d->getOutputLatencyInSamples();
        st.xruns = d->getXRunCount();
        st.numInputChannels = d->getActiveInputChannels().countNumberOfSetBits();
        st.numOutputChannels = d->getActiveOutputChannels().countNumberOfSetBits();
        st.effectsLatency = chain_.latencySamples() + outPitchChain_.latencySamples() + limiter_.latencySamples() + (noiseOn_.load() ? ns_.latencySamples() : 0);
    }
    return st;
}

void AudioEngine::notify() {
    const auto st = status();
    const auto line = st.running ? "LIGADO " + desired_.input + " -> " + desired_.output + " (" + desired_.mode + ", " +
                                       juce::String(st.sampleRate, 0) + " Hz, buffer " + juce::String(st.bufferSize) + ")"
                                 : "PARADO " + st.message;
    if (line != lastLogged_) {
        lastLogged_ = line;
        addEvent(line);
        log_->logMessage(juce::Time::getCurrentTime().formatted("%H:%M:%S ") + line);
    }
    if (onStateChanged)
        onStateChanged();
}

// ---------------- thread de áudio: sem alocação, sem lock, sem I/O ----------------

void AudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    passAudio_.store(false, std::memory_order_release); // só libera depois de verifyRoute()
    sampleRate_.store(device->getCurrentSampleRate());
    const int block = std::max(64, device->getCurrentBufferSizeSamples());
    mono_.assign(static_cast<size_t>(block), 0.0f);
    dry_.assign(static_cast<size_t>(block), 0.0f);
    raw_.assign(static_cast<size_t>(block), 0.0f);
    ns_.prepare(device->getCurrentSampleRate());
    nsGain_ = 0.0f;
    nsWarm_ = 0;
    nsRunning_ = false;
    const auto recSamples = static_cast<size_t>(kMaxTestSeconds * device->getCurrentSampleRate()) + 1;
    recOrig_.assign(recSamples, 0.0f);
    recProc_.assign(recSamples, 0.0f);
    recState_.store(0);
    wetGain_ = effectsOn_.load() ? 1.0f : 0.0f;
    muteGain_ = muted_.load() ? 0.0f : 1.0f;
    chain_.prepare({device->getCurrentSampleRate(), block, 1}); // microfone em mono
    outPitchChain_.prepare({device->getCurrentSampleRate(), block, 1});
    limiter_.prepare(device->getCurrentSampleRate());
    probeClick_ = vc::makeClick(device->getCurrentSampleRate());
    probePos_ = -1;
    limiterWasOn_ = limiterOn_.load();
    limiter_.setCeilingDb(limiterWasOn_ ? -1.0f : 24.0f);
}

void AudioEngine::audioDeviceStopped() { passAudio_.store(false, std::memory_order_release); }

void AudioEngine::audioDeviceError(const juce::String&) {
    // Pode vir de qualquer thread: só marca; o timer reabre.
    deviceError_.store(true);
    passAudio_.store(false, std::memory_order_release);
}

void AudioEngine::audioDeviceIOCallbackWithContext(const float* const* in, int numIn, float* const* out, int numOut,
                                                   int numSamples, const juce::AudioIODeviceCallbackContext&) {
    const juce::ScopedNoDenormals noDenormals;
    const auto t0 = juce::Time::getHighResolutionTicks();
    callbacks_.fetch_add(1, std::memory_order_relaxed);
    {
        float pk = 0.0f;
        for (int c = 0; c < numIn; ++c)
            for (int i = 0; i < numSamples; ++i)
                pk = std::max(pk, std::abs(in[c][i]));
        if (pk > inPeak_.load(std::memory_order_relaxed))
            inPeak_.store(pk, std::memory_order_relaxed);
    }
    inMeter_.push(in, numIn, numSamples);
    inClips_.push(in, numIn, numSamples);

    const int cap = static_cast<int>(mono_.size());
    const bool pass = passAudio_.load(std::memory_order_acquire) && numIn > 0 && cap > 0;
    if (pass) {
        const float wetTarget = effectsOn_.load(std::memory_order_relaxed) ? 1.0f : 0.0f;
        const float muteTarget = muted_.load(std::memory_order_relaxed) ? 0.0f : 1.0f;
        const bool recording = recState_.load(std::memory_order_acquire) == 1;
        for (int pos = 0; pos < numSamples; pos += cap) {
            const int m = std::min(cap, numSamples - pos);
            float* mono = mono_.data();
            float* dry = dry_.data();
            for (int i = 0; i < m; ++i) {
                float sum = 0.0f;
                for (int c = 0; c < numIn; ++c)
                    sum += in[c][pos + i];
                mono[i] = sum / static_cast<float>(numIn);
                raw_[static_cast<size_t>(i)] = mono[i];
            }
            // Redução de ruído (antes da cadeia de efeitos). Ligar/desligar tem rampa de ~20 ms: só mistura o sinal tratado
            // depois que a rede já "encheu" (atraso), senão haveria um buraco de silêncio no começo.
            const bool nsOn = noiseOn_.load(std::memory_order_relaxed);
            if (nsOn && !nsRunning_) {
                ns_.reset();
                nsRunning_ = true;
                nsWarm_ = 0;
            }
            if (nsRunning_) {
                ns_.setAmount(noiseAmount_.load(std::memory_order_relaxed));
                ns_.process(mono, m);
                nsWarm_ += m;
                const float step = 1.0f / static_cast<float>(0.02 * sampleRate_.load(std::memory_order_relaxed));
                const float target = (nsOn && nsWarm_ >= ns_.latencySamples()) ? 1.0f : 0.0f;
                for (int i = 0; i < m; ++i) {
                    nsGain_ = nsGain_ < target ? std::min(target, nsGain_ + step) : std::max(target, nsGain_ - step);
                    mono[i] = raw_[static_cast<size_t>(i)] + (mono[i] - raw_[static_cast<size_t>(i)]) * nsGain_;
                }
                if (!nsOn && nsGain_ <= 0.0f)
                    nsRunning_ = false;
            }
            const int longSrc = longSource_.load(std::memory_order_acquire);
            if (longSrc == kRecOriginal)
                longRec_.write(raw_.data(), m);
            for (int i = 0; i < m; ++i)
                dry[i] = mono[i];
            float* chans[1] = {mono};
            chain_.process(chans, 1, m); // a cadeia roda sempre (mantém o estado interno); a mistura abaixo decide o que sai

            // rampa linear dentro do bloco: ligar/desligar efeitos e mudo sem estalo
            const float dWet = (wetTarget - wetGain_) / static_cast<float>(m);
            const float dMute = (muteTarget - muteGain_) / static_cast<float>(m);
            const int recPos = recording ? recPos_.load(std::memory_order_relaxed) : 0;
            const int recLen = recording ? recLen_.load(std::memory_order_relaxed) : 0;
            int written = 0;
            for (int i = 0; i < m; ++i) {
                wetGain_ += dWet;
                muteGain_ += dMute;
                const float mix = dry[i] + (mono[i] - dry[i]) * wetGain_;
                if (recording && recPos + i < recLen) {
                    recOrig_[static_cast<size_t>(recPos + i)] = raw_[static_cast<size_t>(i)];
                    recProc_[static_cast<size_t>(recPos + i)] = mix;
                    written = i + 1;
                }
                mono[i] = mix * muteGain_;
            }
            wetGain_ = wetTarget;
            muteGain_ = muteTarget;
            if (recording && written > 0) {
                const int newPos = recPos + written;
                recPos_.store(newPos, std::memory_order_relaxed);
                if (newPos >= recLen)
                    recState_.store(2, std::memory_order_release);
            }
            {
                float* oc[1] = {mono};
                outPitchChain_.process(oc, 1, m); // pitch de saída (desligado = não faz nada)
            }
            clips_.mixInto(mono, m); // soundboard: independe do mudo do microfone e dos efeitos
            // limitador por último: nada passa de -1 dBFS (desligado = teto em +24 dB, mantém o mesmo atraso)
            if (const bool lim = limiterOn_.load(std::memory_order_relaxed); lim != limiterWasOn_) {
                limiterWasOn_ = lim;
                limiter_.setCeilingDb(lim ? -1.0f : 24.0f);
            }
            limiter_.process(mono, m);
            if (const float red = limiter_.takeReductionDb(); red > limiterReduction_.load(std::memory_order_relaxed))
                limiterReduction_.store(red, std::memory_order_relaxed);
            if (longSrc == kRecOutput)
                longRec_.write(mono, m);
            if (monitorTap_.load(std::memory_order_acquire))
                monitor_.write(mono, m); // retorno no fone
            for (int c = 0; c < numOut; ++c)
                if (out[c] != nullptr)
                    std::memcpy(out[c] + pos, mono, sizeof(float) * static_cast<size_t>(m));
        }
    } else {
        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr)
                std::memset(out[c], 0, sizeof(float) * static_cast<size_t>(numSamples));
    }

    // clique de teste da medida de latência (somado depois de tudo: não passa pelos efeitos nem pelo limitador)
    if (probePos_ < 0 && !probeClick_.empty() && probeArm_.exchange(false, std::memory_order_acq_rel)) {
        probePos_ = 0;
        probeTicks_.store(t0, std::memory_order_release);
        probeCount_.fetch_add(1, std::memory_order_release);
    }
    if (probePos_ >= 0) {
        const int n = std::min(numSamples, static_cast<int>(probeClick_.size()) - probePos_);
        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr)
                for (int i = 0; i < n; ++i)
                    out[c][i] += probeClick_[static_cast<std::size_t>(probePos_ + i)];
        probePos_ += n;
        if (probePos_ >= static_cast<int>(probeClick_.size()))
            probePos_ = -1;
    }
    outMeter_.push(out, numOut, numSamples);
    outClips_.push(out, numOut, numSamples);
    const auto t1 = juce::Time::getHighResolutionTicks();
    load_.record(juce::Time::highResolutionTicksToSeconds(t1 - t0), numSamples, sampleRate_.load());
}

void AudioEngine::setOutputPitch(float semitones) noexcept {
    const float v = std::clamp(std::round(semitones * 20.0f) / 20.0f, kOutPitchMin, kOutPitchMax);
    outPitch_.store(v, std::memory_order_relaxed);
    auto& fx = outPitchChain_.effect(vc::kPitchFormant);
    fx.setParam(fx.findParam("pitch"), v);
    fx.setParam(fx.findParam("formant"), v);
    outPitchChain_.setEnabled(vc::kPitchFormant, v != 0.0f);
}

// ---------------- gravação de teste (thread de mensagens) ----------------

bool AudioEngine::startTestRecording(double seconds) {
    if (!passAudio_.load(std::memory_order_acquire) || recOrig_.empty())
        return false;
    const double sr = sampleRate_.load();
    const int len = std::min(static_cast<int>(recOrig_.size()) - 1,
                             static_cast<int>(std::clamp(seconds, 0.5, kMaxTestSeconds) * sr));
    recPos_.store(0, std::memory_order_relaxed);
    recLen_.store(len, std::memory_order_relaxed);
    recState_.store(1, std::memory_order_release);
    return true;
}

bool AudioEngine::startLongRecording(int source) noexcept {
    if (!passAudio_.load(std::memory_order_acquire) || (source != kRecOriginal && source != kRecOutput))
        return false;
    longSource_.store(0, std::memory_order_release);
    longRec_.clear();
    longSource_.store(source, std::memory_order_release);
    return true;
}

double AudioEngine::testRecordingProgress() const noexcept {
    const int len = recLen_.load(std::memory_order_relaxed);
    return len > 0 ? std::min(1.0, static_cast<double>(recPos_.load(std::memory_order_relaxed)) / len) : 0.0;
}

bool AudioEngine::takeTestClip(TestClip& out) const {
    if (recState_.load(std::memory_order_acquire) != 2)
        return false;
    const int n = recLen_.load(std::memory_order_relaxed);
    out.sampleRate = sampleRate_.load();
    out.original.setSize(1, n);
    out.processed.setSize(1, n);
    std::memcpy(out.original.getWritePointer(0), recOrig_.data(), sizeof(float) * static_cast<size_t>(n));
    std::memcpy(out.processed.getWritePointer(0), recProc_.data(), sizeof(float) * static_cast<size_t>(n));
    return true;
}

void AudioEngine::addEvent(const juce::String& text) {
    diag_.recentEvents.add(juce::Time::getCurrentTime().formatted("%H:%M:%S ") + text);
    while (diag_.recentEvents.size() > 40)
        diag_.recentEvents.remove(0);
}

EngineDiagnostics AudioEngine::diagnostics() const { return diag_; }
