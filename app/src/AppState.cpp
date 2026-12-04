#include "AppState.h"
#include <algorithm>
#include <cstring>
#include <vc_core/FactoryPresets.h>
#include <vc_core/PresetSwap.h>

namespace {
constexpr const char* kUserFolder = "Meus presets";
constexpr const char* kWorkingId = "working-state";
} // namespace

juce::File AppState::dataDir() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Sucuzinho");
}

AppState::AppState(AudioEngine& engine)
    : engine_(engine), player_(engine), lib_(toPath(dataDir().getChildFile("Presets"))),
      workingFile_(dataDir().getChildFile("current.json")) {
    // Primeira execução: instala os presets de fábrica uma vez (se o usuário apagar algum, não recriamos sozinhos).
    // O marcador guarda a revisão do conjunto de fábrica: vazio = 1 (25 presets), "2" = 68 presets, "3" = Demônio refeito,
    // "4" = ajuste de inteligibilidade de 19 presets, "5" = 17 presets "Clássicos" novos, "6" = Demônio, Fantasma, Gigante, Monstro, Terror, Espacial e Catedral refeitos, "7" = 6 presets de voz feminina/grossa do Clownfish, "8" = ícones únicos. Só os presets revisados são reescritos (favorito mantido); o resto
    // da biblioteca do usuário fica como está.
    const auto marker = libraryDir().getChildFile(".fabrica-instalada");
    const std::vector<std::string> revised(std::begin(vc::kFactoryRevised), std::end(vc::kFactoryRevised));
    bool factoryUpdated = false; // presets de fábrica foram atualizados agora (o estado salvo pode ser da versão antiga)
    if (!marker.existsAsFile()) {
        if (lib_.installFactory(false))
            marker.replaceWithText("8");
    } else if (marker.loadFileAsString().trim() != "8") {
        const auto old = marker.loadFileAsString().trim();
        const bool fromV1 = old != "2" && old != "3" && old != "4" && old != "5" && old != "6" && old != "7";
        // Biblioteca antiga: instala só os presets novos (não recria os que o usuário apagou de propósito).
        if (lib_.installFactory(false, fromV1 ? vc::kFactoryV1Count : (old == "7" ? vc::factoryPresets().size() : (old == "5" || old == "6") ? vc::kFactoryV5Count : vc::kFactoryV4Count)) && lib_.refreshFactory(revised)) {
            marker.replaceWithText("8");
            factoryUpdated = true;
        }
    } else {
        lib_.scan();
    }
    // Backup automático da biblioteca inteira: no máximo um por dia, guardando os 10 últimos.
    std::error_code ec;
    std::filesystem::create_directories(toPath(backupsDir()), ec);
    if (!vc::PresetLibrary::hasRecentBackup(toPath(backupsDir()), std::chrono::hours(24)))
        lib_.createBackup(toPath(backupsDir()), 10);

    {
        juce::StringArray parts;
        parts.addTokens(engine_.settings().getValue("recentPresets"), "|", "");
        for (const auto& part : parts)
            if (part.isNotEmpty() && recent_.size() < kMaxRecent)
                recent_.push_back(part.toStdString());
    }
    restoreWorkingState();
    // Depois de atualizar os presets de fábrica, o estado salvo é o da versão antiga do preset: reaplica a versão nova
    // (senão o Painel mostra "modificado" sem o usuário ter mexido em nada).
    if (factoryUpdated)
        if (const auto* e = current(); e && e->preset.factory) {
            vc::applyPreset(e->preset, engine_.chain());
            ++applied_;
        }
    startTimerHz(1);
}

AppState::~AppState() {
    stopTimer();
    saveWorkingState();
}

bool AppState::apply(const std::string& id) {
    const auto* e = lib_.find(id);
    if (!e)
        return false;
    vc::applyPreset(e->preset, engine_.chain());
    currentId_ = id;
    // lista dos usados recentemente (o mais novo primeiro, sem repetir), guardada nas configurações
    recent_.erase(std::remove(recent_.begin(), recent_.end(), id), recent_.end());
    recent_.insert(recent_.begin(), id);
    if (recent_.size() > kMaxRecent)
        recent_.resize(kMaxRecent);
    {
        juce::StringArray parts;
        for (const auto& r : recent_)
            parts.add(fromUtf8(r));
        engine_.settings().setValue("recentPresets", parts.joinIntoString("|"));
        engine_.settings().saveIfNeeded();
    }
    ++applied_;
    saveWorkingState();
    sendChangeMessage();
    return true;
}

bool AppState::swapPreset() {
    const auto id = vc::swapTarget(recent_, currentId_, [this](const std::string& r) { return lib_.find(r) != nullptr; });
    return !id.empty() && apply(id);
}

void AppState::setEffectOn(int effectId, bool on) {
    if (effectId < 0 || effectId >= vc::kEffectCount)
        return;
    engine_.chain().setEnabled(effectId, on);
    ++applied_; // o Editor e o Painel reveem a cadeia
    saveWorkingState();
    sendChangeMessage();
}

void AppState::stepPreset(int direction) {
    std::vector<std::string> favs, all;
    for (const auto& e : lib_.presets()) {
        all.push_back(e.preset.id);
        if (e.preset.favorite)
            favs.push_back(e.preset.id);
    }
    const auto& ids = favs.empty() ? all : favs;
    if (ids.empty())
        return;
    const auto it = std::find(ids.begin(), ids.end(), currentId_);
    int idx = it == ids.end() ? (direction > 0 ? 0 : static_cast<int>(ids.size()) - 1)
                              : static_cast<int>(it - ids.begin()) + direction;
    idx = (idx + static_cast<int>(ids.size())) % static_cast<int>(ids.size());
    apply(ids[static_cast<std::size_t>(idx)]);
}

bool AppState::isModified() const {
    const auto* e = current();
    if (!e)
        return false;
    auto& scratch = const_cast<vc::EffectChain&>(scratch_);
    vc::applyPreset(e->preset, scratch);
    const auto want = vc::captureState(scratch);
    const auto have = vc::captureState(engine_.chain());
    if (want.effects.size() != have.effects.size())
        return true;
    for (std::size_t i = 0; i < want.effects.size(); ++i)
        if (want.effects[i].effect != have.effects[i].effect || want.effects[i].enabled != have.effects[i].enabled ||
            want.effects[i].params != have.effects[i].params)
            return true;
    return false;
}

vc::Status AppState::saveAsNew(const juce::String& name, const std::string& folder) {
    vc::Preset p = vc::captureState(engine_.chain());
    p.name = toUtf8(name.trim());
    p.category = toUtf8(fromUtf8(folder.empty() ? std::string(kUserFolder) : folder.substr(folder.rfind('/') == std::string::npos ? 0 : folder.rfind('/') + 1)).substring(0, vc::kMaxCategoryChars));
    if (const auto* base = current()) {
        p.icon = base->preset.icon;
        p.description = base->preset.description;
    }
    std::string newId;
    const auto st = lib_.saveAsNew(std::move(p), folder.empty() ? kUserFolder : folder, &newId);
    if (st) {
        currentId_ = newId;
        saveWorkingState();
        changed();
    }
    return st;
}

vc::Status AppState::overwriteCurrent() {
    const auto* e = current();
    if (!e)
        return vc::Status::fail("Nenhum preset escolhido.");
    if (e->preset.factory)
        return vc::Status::fail("Presets de fábrica não são sobrescritos. Use \"Salvar como novo\".");
    vc::Preset p = vc::captureState(engine_.chain());
    p.id = e->preset.id;
    p.name = e->preset.name;
    p.description = e->preset.description;
    p.category = e->preset.category;
    p.icon = e->preset.icon;
    const auto st = lib_.overwrite(std::move(p));
    if (st)
        changed();
    return st;
}

vc::Status AppState::restoreFactory() {
    const auto st = lib_.installFactory(true);
    if (st) {
        if (const auto* e = current(); e && e->preset.factory)
            vc::applyPreset(e->preset, engine_.chain()), ++applied_;
        changed();
    }
    return st;
}

vc::Status AppState::backupNow() { return lib_.createBackup(toPath(backupsDir()), 10); }

vc::Status AppState::setIcon(const std::string& id, const std::string& iconRef) {
    const auto* e = lib_.find(id);
    if (!e)
        return vc::Status::fail("Preset não encontrado.");
    vc::Preset p = e->preset;
    p.icon = iconRef;
    const auto st = lib_.overwrite(std::move(p));
    if (st)
        changed();
    return st;
}

void AppState::changed() {
    if (!currentId_.empty() && !lib_.find(currentId_))
        currentId_.clear();
    sendChangeMessage();
}

// ---- estado de trabalho (current.json): o que estava na tela volta quando o app abre
void AppState::saveWorkingState() {
    vc::Preset p = vc::captureState(engine_.chain());
    p.id = kWorkingId;
    p.name = "Estado atual";
    p.category = "Sistema";
    p.description = currentId_; // "baseado em": id do preset escolhido por último
    const auto text = vc::serializePreset(p);
    if (text == lastSavedState_)
        return;
    dataDir().createDirectory();
    if (vc::writeFileAtomic(toPath(workingFile_), text))
        lastSavedState_ = text;
}

void AppState::restoreWorkingState() {
    const auto text = vc::readFile(toPath(workingFile_), vc::kMaxPresetBytes);
    if (!text)
        return;
    const auto r = vc::parsePreset(*text);
    if (!r || r.preset->id != kWorkingId)
        return;
    vc::applyPreset(*r.preset, engine_.chain());
    ++applied_;
    lastSavedState_ = *text;
    if (!r.preset->description.empty() && lib_.find(r.preset->description))
        currentId_ = r.preset->description;
}

void AppState::timerCallback() { saveWorkingState(); } // só grava se algo mudou

juce::AudioBuffer<float> AppState::renderWithPreset(const vc::Preset& preset, const juce::AudioBuffer<float>& mono,
                                                    double sampleRate) {
    constexpr int kBlock = 480;
    auto chain = std::make_unique<vc::EffectChain>();
    chain->prepare({sampleRate, kBlock, 1});
    vc::applyPreset(preset, *chain);
    const int latency = chain->latencySamples();
    const int n = mono.getNumSamples();
    const int total = n + latency + static_cast<int>(sampleRate * 0.4); // sobra para o final do eco/reverb
    std::vector<float> buf(static_cast<std::size_t>(total), 0.0f);
    if (n > 0)
        std::memcpy(buf.data(), mono.getReadPointer(0), sizeof(float) * static_cast<std::size_t>(n));
    for (int pos = 0; pos < total; pos += kBlock) {
        float* ch[1] = {buf.data() + pos};
        chain->process(ch, 1, std::min(kBlock, total - pos));
    }
    juce::AudioBuffer<float> out(1, total - latency);
    for (int i = 0; i < out.getNumSamples(); ++i)
        out.setSample(0, i, juce::jlimit(-0.98f, 0.98f, buf[static_cast<std::size_t>(i + latency)]));
    return out;
}
