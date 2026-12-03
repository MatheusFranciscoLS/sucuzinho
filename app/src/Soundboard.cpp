#include "Soundboard.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <vc_core/OggOpus.h>

namespace {
constexpr const char* kFile = "soundboard.json";
}

juce::File Soundboard::dataDir() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("VoiceChanger");
}

Soundboard::Soundboard(AudioEngine& engine, TestPlayer& player) : engine_(engine), player_(player) {
    load();
    builtRate_ = engine_.sampleRate();
    for (int i = 0; i < kSlots; ++i)
        if (pads_[static_cast<std::size_t>(i)].used)
            install(i);
    engine_.clips().setMasterGain(juce::Decibels::decibelsToGain(masterDb_));
    startTimerHz(1);
}

Soundboard::~Soundboard() { stopTimer(); }

int Soundboard::firstFreeSlot() const {
    for (int i = 0; i < kSlots; ++i)
        if (!pads_[static_cast<std::size_t>(i)].used)
            return i;
    return -1;
}

namespace {
// OGG Opus (áudio do WhatsApp/Discord): o JUCE só lê OGG Vorbis, então tentamos o decodificador próprio.
bool tryOpus(const juce::File& file, vc::DecodedAudio& audio, std::string& error) {
    juce::MemoryBlock bytes;
    if (file.getSize() > 64 * 1024 * 1024 || !file.loadFileAsData(bytes))
        return false;
    const auto* data = static_cast<const std::uint8_t*>(bytes.getData());
    if (!vc::looksLikeOggOpus(data, bytes.getSize()))
        return false;
    return vc::decodeOggOpus(data, bytes.getSize(), vc::ClipPlayer::kMaxSeconds, audio, error);
}
} // namespace

vc::Status Soundboard::decode(int slot, const juce::File& file) {
    const auto s = static_cast<std::size_t>(slot);
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0 || reader->sampleRate <= 0) {
        vc::DecodedAudio audio;
        std::string opusError;
        if (tryOpus(file, audio, opusError)) {
            auto& mono = decoded_[s];
            mono.setSize(1, static_cast<int>(audio.mono.size()));
            mono.copyFrom(0, 0, audio.mono.data(), static_cast<int>(audio.mono.size()));
            decodedRate_[s] = audio.sampleRate;
            pads_[s].seconds = static_cast<double>(audio.mono.size()) / audio.sampleRate;
            return vc::Status::success();
        }
        if (!opusError.empty())
            return vc::Status::fail(opusError);
        return vc::Status::fail("Não consegui abrir esse arquivo de áudio (use WAV, MP3, FLAC, OGG ou AIFF).");
    }
    // Cabeçalho de arquivo pode mentir: confere a taxa e o tamanho em amostras ANTES de converter para int e alocar.
    constexpr double kMinRate = 8000.0, kMaxRate = 384000.0;
    if (reader->sampleRate < kMinRate || reader->sampleRate > kMaxRate)
        return vc::Status::fail("Taxa de amostragem fora do aceito (8 kHz a 384 kHz).");
    if (reader->lengthInSamples > static_cast<juce::int64>(vc::ClipPlayer::kMaxSeconds * kMaxRate))
        return vc::Status::fail("O som é longo demais (máximo " +
                                std::to_string(static_cast<int>(vc::ClipPlayer::kMaxSeconds)) + " s).");
    const double seconds = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
    if (seconds > vc::ClipPlayer::kMaxSeconds)
        return vc::Status::fail("O som tem " + std::to_string(static_cast<int>(seconds)) + " s; o máximo é " +
                                std::to_string(static_cast<int>(vc::ClipPlayer::kMaxSeconds)) + " s.");
    const auto n = static_cast<int>(reader->lengthInSamples);
    const int chans = static_cast<int>(std::min<unsigned>(reader->numChannels, 2));
    juce::AudioBuffer<float> raw(std::max(1, chans), n);
    if (!reader->read(&raw, 0, n, 0, true, chans > 1))
        return vc::Status::fail("Falha ao ler o arquivo de áudio.");
    auto& mono = decoded_[static_cast<std::size_t>(slot)];
    mono.setSize(1, n);
    mono.copyFrom(0, 0, raw, 0, 0, n);
    if (chans > 1) {
        mono.addFrom(0, 0, raw, 1, 0, n);
        mono.applyGain(0.5f);
    }
    decodedRate_[static_cast<std::size_t>(slot)] = reader->sampleRate;
    pads_[static_cast<std::size_t>(slot)].seconds = seconds;
    return vc::Status::success();
}

// Cria o trecho na taxa do motor a partir do áudio decodificado e entrega ao tocador.
void Soundboard::install(int slot) {
    const auto s = static_cast<std::size_t>(slot);
    if (decoded_[s].getNumSamples() == 0) {
        if (!decode(slot, soundsDir().getChildFile(pads_[s].fileName))) {
            pads_[s] = {};
            engine_.clips().setClip(slot, nullptr);
            return;
        }
    }
    const double dst = engine_.sampleRate() > 0 ? engine_.sampleRate() : 48000.0;
    const double src = decodedRate_[s];
    const int nIn = decoded_[s].getNumSamples();
    auto clip = std::make_unique<vc::Clip>();
    if (std::abs(src - dst) < 1.0) {
        clip->samples.assign(decoded_[s].getReadPointer(0), decoded_[s].getReadPointer(0) + nIn);
    } else {
        const int nOut = static_cast<int>(static_cast<double>(nIn) * dst / src);
        clip->samples.assign(static_cast<std::size_t>(nOut), 0.0f);
        juce::LagrangeInterpolator interp;
        interp.process(src / dst, decoded_[s].getReadPointer(0), clip->samples.data(), nOut);
    }
    clip->gain = juce::Decibels::decibelsToGain(pads_[s].gainDb);
    engine_.clips().setClip(slot, std::move(clip));
}

vc::Status Soundboard::addFile(int slot, const juce::File& source) {
    if (slot < 0 || slot >= kSlots)
        return vc::Status::fail("Posição inválida.");
    const auto s = static_cast<std::size_t>(slot);
    // 1) decodifica primeiro: se o arquivo não presta, nada muda
    auto backupBuf = std::move(decoded_[s]);
    const auto backupRate = decodedRate_[s];
    const auto backupSeconds = pads_[s].seconds;
    decoded_[s] = {};
    if (auto st = decode(slot, source); !st) {
        decoded_[s] = std::move(backupBuf);
        decodedRate_[s] = backupRate;
        pads_[s].seconds = backupSeconds;
        return st;
    }
    // 2) copia para a pasta do app (o original pode sumir depois)
    soundsDir().createDirectory();
    juce::File dest = source;
    if (source.getParentDirectory() != soundsDir()) {
        dest = soundsDir().getNonexistentChildFile(source.getFileNameWithoutExtension(), source.getFileExtension());
        if (!source.copyFileTo(dest))
            return vc::Status::fail("Não consegui copiar o arquivo para a pasta de sons do app.");
    }
    const auto oldFile = pads_[s].used ? pads_[s].fileName : juce::String();
    pads_[s].used = true;
    pads_[s].fileName = dest.getFileName();
    if (pads_[s].name.isEmpty() || !oldFile.isNotEmpty())
        pads_[s].name = source.getFileNameWithoutExtension().substring(0, 40);
    install(slot);
    if (oldFile.isNotEmpty() && oldFile != pads_[s].fileName)
        soundsDir().getChildFile(oldFile).deleteFile();
    save();
    if (onChanged)
        onChanged();
    return vc::Status::success();
}

void Soundboard::remove(int slot) {
    if (slot < 0 || slot >= kSlots)
        return;
    const auto s = static_cast<std::size_t>(slot);
    if (!pads_[s].used)
        return;
    engine_.clips().setClip(slot, nullptr);
    soundsDir().getChildFile(pads_[s].fileName).deleteFile();
    pads_[s] = {};
    decoded_[s] = {};
    save();
    if (onChanged)
        onChanged();
}

void Soundboard::rename(int slot, const juce::String& name) {
    if (slot < 0 || slot >= kSlots || !pads_[static_cast<std::size_t>(slot)].used)
        return;
    pads_[static_cast<std::size_t>(slot)].name = name.trim().substring(0, 40);
    save();
    if (onChanged)
        onChanged();
}

void Soundboard::setGainDb(int slot, float db) {
    if (slot < 0 || slot >= kSlots || !pads_[static_cast<std::size_t>(slot)].used)
        return;
    pads_[static_cast<std::size_t>(slot)].gainDb = juce::jlimit(-30.0f, 12.0f, db);
    install(slot);
    save();
}

void Soundboard::play(int slot) {
    if (slot < 0 || slot >= kSlots || !pads_[static_cast<std::size_t>(slot)].used)
        return;
    engine_.clips().trigger(slot);
    if (listen_)
        preview(slot);
}

void Soundboard::preview(int slot) {
    const auto s = static_cast<std::size_t>(slot);
    if (slot < 0 || slot >= kSlots || !pads_[s].used || decoded_[s].getNumSamples() == 0)
        return;
    juce::AudioBuffer<float> b;
    b.makeCopyOf(decoded_[s]);
    b.applyGain(juce::Decibels::decibelsToGain(pads_[s].gainDb + masterDb_));
    lastError = player_.playBuffer(b, decodedRate_[s]);
}

void Soundboard::stopAll() {
    engine_.clips().stopAll();
    player_.stop();
}

void Soundboard::setListenAlso(bool on) {
    listen_ = on;
    save();
}

void Soundboard::setMasterDb(float db) {
    masterDb_ = juce::jlimit(-30.0f, 6.0f, db);
    engine_.clips().setMasterGain(juce::Decibels::decibelsToGain(masterDb_));
    save();
}

void Soundboard::timerCallback() {
    engine_.clips().collectGarbage();
    // o dispositivo de áudio mudou de taxa: refaz os trechos na taxa nova (sem reler do disco)
    const double sr = engine_.sampleRate();
    if (sr > 0 && std::abs(sr - builtRate_) > 1.0) {
        builtRate_ = sr;
        for (int i = 0; i < kSlots; ++i)
            if (pads_[static_cast<std::size_t>(i)].used)
                install(i);
    }
}

void Soundboard::load() {
    const auto f = dataDir().getChildFile(kFile);
    if (!f.existsAsFile() || f.getSize() > 1024 * 1024)
        return;
    const auto root = juce::JSON::parse(f.loadFileAsString());
    if (!root.isObject())
        return;
    listen_ = static_cast<bool>(root.getProperty("listen", true));
    masterDb_ = juce::jlimit(-30.0f, 6.0f, static_cast<float>(root.getProperty("masterDb", 0.0)));
    if (const auto* arr = root.getProperty("pads", {}).getArray())
        for (const auto& p : *arr) {
            const int slot = static_cast<int>(p.getProperty("slot", -1));
            const auto file = p.getProperty("file", "").toString();
            // nome de arquivo simples, dentro da pasta Sounds (nunca caminho vindo do JSON)
            if (slot < 0 || slot >= kSlots || file.isEmpty() || file != juce::File::createLegalFileName(file) ||
                !soundsDir().getChildFile(file).existsAsFile())
                continue;
            auto& pad = pads_[static_cast<std::size_t>(slot)];
            pad.used = true;
            pad.fileName = file;
            pad.name = p.getProperty("name", file).toString().substring(0, 40);
            pad.gainDb = juce::jlimit(-30.0f, 12.0f, static_cast<float>(p.getProperty("gainDb", 0.0)));
        }
}

void Soundboard::save() const {
    auto* root = new juce::DynamicObject();
    root->setProperty("listen", listen_);
    root->setProperty("masterDb", masterDb_);
    juce::Array<juce::var> arr;
    for (int i = 0; i < kSlots; ++i) {
        const auto& p = pads_[static_cast<std::size_t>(i)];
        if (!p.used)
            continue;
        auto* o = new juce::DynamicObject();
        o->setProperty("slot", i);
        o->setProperty("name", p.name);
        o->setProperty("file", p.fileName);
        o->setProperty("gainDb", p.gainDb);
        arr.add(juce::var(o));
    }
    root->setProperty("pads", arr);
    dataDir().createDirectory();
    dataDir().getChildFile(kFile).replaceWithText(juce::JSON::toString(juce::var(root)));
}
