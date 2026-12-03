#include "PresetBar.h"

#include <vc_core/PresetApply.h>

namespace {
constexpr const char* kUserFolder = "Meus presets";
constexpr const char* kWorkingId = "working-state";

std::filesystem::path toPath(const juce::File& f) { return std::filesystem::path(f.getFullPathName().toWideCharPointer()); }
juce::String fromUtf8(const std::string& s) { return juce::String::fromUTF8(s.c_str(), static_cast<int>(s.size())); }
std::string toUtf8(const juce::String& s) { return std::string(s.toRawUTF8()); }
} // namespace

juce::File PresetBar::dataDir() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("VoiceChanger");
}

PresetBar::PresetBar(vc::EffectChain& chain, EffectsPanel& panel)
    : chain_(chain), panel_(panel), lib_(toPath(dataDir().getChildFile("Presets"))),
      workingFile_(dataDir().getChildFile("current.json")) {
    label_.setText("Preset", juce::dontSendNotification);
    label_.setFont(juce::FontOptions(14.0f));
    status_.setFont(juce::FontOptions(13.0f));
    for (auto* c : std::initializer_list<juce::Component*>{&label_, &box_, &saveNew_, &overwrite_, &restore_, &status_})
        addAndMakeVisible(*c);
    box_.onChange = [this] {
        if (!updating_)
            onPick();
    };
    saveNew_.onClick = [this] { saveAsNew(); };
    overwrite_.onClick = [this] { overwriteCurrent(); };
    restore_.onClick = [this] { restoreFactory(); };

    // Primeira execução: instala os presets de fábrica uma vez (se o usuário apagar algum, não voltamos a criar sozinhos).
    const auto marker = dataDir().getChildFile("Presets").getChildFile(".fabrica-instalada");
    if (!marker.existsAsFile()) {
        const auto st = lib_.installFactory(false);
        if (st)
            marker.create();
        else
            setStatus(fromUtf8(st.message), true);
    } else {
        lib_.scan();
    }
    // Backup automático da biblioteca inteira, no máximo um por dia (guarda os 10 últimos).
    const auto backups = toPath(dataDir().getChildFile("Backups"));
    std::error_code ec;
    std::filesystem::create_directories(backups, ec);
    if (!vc::PresetLibrary::hasRecentBackup(backups, std::chrono::hours(24)))
        lib_.createBackup(backups, 10);

    rebuildList({});
    restoreWorkingState();
    startTimerHz(1);
}

PresetBar::~PresetBar() {
    stopTimer();
    saveWorkingState();
}

void PresetBar::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(28);
    label_.setBounds(top.removeFromLeft(170));
    restore_.setBounds(top.removeFromRight(130));
    top.removeFromRight(6);
    overwrite_.setBounds(top.removeFromRight(100));
    top.removeFromRight(6);
    saveNew_.setBounds(top.removeFromRight(130));
    top.removeFromRight(6);
    box_.setBounds(top);
    r.removeFromTop(4);
    status_.setBounds(r.removeFromTop(20));
}

void PresetBar::setStatus(const juce::String& text, bool error) {
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, error ? juce::Colours::orange : juce::Colour(0xff35c46a));
    statusTicks_ = 8;
}

void PresetBar::updateButtons() {
    const auto* e = currentId_.empty() ? nullptr : lib_.find(currentId_);
    overwrite_.setEnabled(e != nullptr && !e->preset.factory); // os de fábrica só mudam via "Restaurar fábrica"
}

void PresetBar::rebuildList(const std::string& selectId) {
    const juce::ScopedValueSetter<bool> guard(updating_, true);
    box_.clear(juce::dontSendNotification);
    ids_.clear();
    std::string lastFolder = "\x01";
    // Pastas do usuário primeiro, a Fábrica por último; dentro de cada pasta, ordem alfabética (já vem da biblioteca).
    std::vector<const vc::PresetEntry*> ordered;
    for (const auto& e : lib_.presets())
        ordered.push_back(&e);
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto* a, const auto* b) {
        const bool fa = a->preset.factory, fb = b->preset.factory;
        if (fa != fb)
            return !fa;
        return a->folder < b->folder;
    });
    for (const auto* e : ordered) {
        if (e->folder != lastFolder) {
            box_.addSectionHeading(e->folder.empty() ? "(raiz)" : fromUtf8(e->folder));
            lastFolder = e->folder;
        }
        ids_.push_back(e->preset.id);
        box_.addItem(fromUtf8(e->preset.name), static_cast<int>(ids_.size()));
    }
    box_.setTextWhenNothingSelected(txt("Escolha um preset..."));
    for (std::size_t i = 0; i < ids_.size(); ++i)
        if (ids_[i] == selectId)
            box_.setSelectedId(static_cast<int>(i) + 1, juce::dontSendNotification);
    currentId_ = selectId;
    updateButtons();
}

void PresetBar::onPick() {
    const int idx = box_.getSelectedId() - 1;
    if (idx < 0 || idx >= static_cast<int>(ids_.size()))
        return;
    const auto* e = lib_.find(ids_[static_cast<std::size_t>(idx)]);
    if (!e)
        return;
    vc::applyPreset(e->preset, chain_);
    panel_.syncFromChain();
    currentId_ = e->preset.id;
    updateButtons();
    saveWorkingState();
    setStatus("Preset aplicado: " + fromUtf8(e->preset.name), false);
}

void PresetBar::saveAsNew() {
    auto* w = new juce::AlertWindow(txt("Salvar como novo preset"), txt("Nome do preset (guardado em \"Meus presets\"):"),
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", {}, {});
    w->addButton("Salvar", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int result) {
                           if (self == nullptr || result != 1)
                               return;
                           const auto name = toUtf8(w->getTextEditorContents("name").trim());
                           vc::Preset p = vc::captureState(self->chain_);
                           p.name = name;
                           p.category = kUserFolder;
                           if (const auto* base = self->currentId_.empty() ? nullptr : self->lib_.find(self->currentId_)) {
                               p.icon = base->preset.icon;
                               p.description = base->preset.description;
                           }
                           std::string newId;
                           const auto st = self->lib_.saveAsNew(std::move(p), kUserFolder, &newId);
                           if (!st) {
                               self->setStatus(fromUtf8(st.message), true);
                               return;
                           }
                           self->rebuildList(newId);
                           self->setStatus("Preset salvo: " + fromUtf8(name), false);
                       }),
                       true);
}

void PresetBar::overwriteCurrent() {
    const auto* e = currentId_.empty() ? nullptr : lib_.find(currentId_);
    if (!e || e->preset.factory)
        return;
    vc::Preset p = vc::captureState(chain_);
    p.id = e->preset.id;
    p.name = e->preset.name;
    p.description = e->preset.description;
    p.category = e->preset.category;
    p.icon = e->preset.icon;
    const auto name = e->preset.name;
    const auto id = e->preset.id;
    const auto st = lib_.overwrite(std::move(p));
    if (!st) {
        setStatus(fromUtf8(st.message), true);
        return;
    }
    rebuildList(id);
    setStatus(txt("Preset atualizado (a versão anterior ficou em backup): ") + fromUtf8(name), false);
}

void PresetBar::restoreFactory() {
    const auto st = lib_.installFactory(true);
    if (!st) {
        setStatus(fromUtf8(st.message), true);
        return;
    }
    rebuildList(currentId_);
    if (const auto* e = currentId_.empty() ? nullptr : lib_.find(currentId_); e && e->preset.factory) {
        vc::applyPreset(e->preset, chain_);
        panel_.syncFromChain();
    }
    setStatus(txt("Presets de fábrica restaurados."), false);
}

// ---- estado de trabalho (current.json): o que estava na tela volta quando o app abre
void PresetBar::saveWorkingState() {
    vc::Preset p = vc::captureState(chain_);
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

void PresetBar::restoreWorkingState() {
    const auto text = vc::readFile(toPath(workingFile_), vc::kMaxPresetBytes);
    if (!text)
        return;
    const auto r = vc::parsePreset(*text);
    if (!r || r.preset->id != kWorkingId)
        return;
    vc::applyPreset(*r.preset, chain_);
    panel_.syncFromChain();
    lastSavedState_ = *text;
    if (!r.preset->description.empty() && lib_.find(r.preset->description))
        rebuildList(r.preset->description);
}

void PresetBar::timerCallback() {
    saveWorkingState(); // só grava se algo mudou
    if (statusTicks_ > 0 && --statusTicks_ == 0)
        status_.setText({}, juce::dontSendNotification);
}
