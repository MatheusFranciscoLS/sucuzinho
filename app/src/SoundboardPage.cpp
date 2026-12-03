#include "SoundboardPage.h"

SoundboardPage::SoundboardPage(AppState& state, Hotkeys& hotkeys) : s_(state), hk_(hotkeys) {
    const auto lab = [this](juce::Label& l, const juce::String& t, float size, bool bold, juce::Colour c) {
        l.setText(t, juce::dontSendNotification);
        l.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
        l.setColour(juce::Label::textColourId, c);
        addAndMakeVisible(l);
    };
    lab(title_, txt("Soundboard: efeitos sonoros no seu microfone"), 16.0f, true, juce::Colours::white);
    lab(hint_,
        txt("Clique num quadro para tocar (ou arraste arquivos WAV, MP3, FLAC, OGG/Opus para cá). O som vai para o Discord/OBS "
            "junto com a sua voz, mesmo com o microfone mudo. Até 30 s por som."),
        12.0f, false, ui::kMuted);
    hint_.setJustificationType(juce::Justification::topLeft);
    lab(status_, {}, 12.0f, false, ui::kMuted);
    lab(selTitle_, {}, 15.0f, true, juce::Colours::white);
    lab(volLabel_, "Volume do som", 13.0f, false, juce::Colours::white);
    lab(masterLabel_, "Volume geral", 13.0f, false, juce::Colours::white);
    lab(hotkeyLabel_, "Atalho", 13.0f, false, juce::Colours::white);

    for (auto* b : {&add_, &stop_, &rename_, &replace_, &remove_, &preview_, &hotkey_, &clearKey_})
        addAndMakeVisible(*b);
    addAndMakeVisible(listen_);
    addAndMakeVisible(master_);
    addAndMakeVisible(gain_);
    for (int i = 0; i < Soundboard::kSlots; ++i) {
        auto& b = pads_[static_cast<std::size_t>(i)];
        b.setClickingTogglesState(false);
        b.setColour(juce::TextButton::buttonOnColourId, ui::kAccent);
        b.onClick = [this, i] {
            select(i);
            if (sb().pad(i).used)
                sb().play(i);
            else
                pickFile(i);
        };
        addAndMakeVisible(b);
    }

    master_.setRange(-30.0, 6.0, 0.5);
    master_.setTextValueSuffix(" dB");
    master_.setDoubleClickReturnValue(true, 0.0);
    master_.setValue(sb().masterDb(), juce::dontSendNotification);
    master_.onValueChange = [this] { sb().setMasterDb(static_cast<float>(master_.getValue())); };
    gain_.setRange(-30.0, 12.0, 0.5);
    gain_.setTextValueSuffix(" dB");
    gain_.setDoubleClickReturnValue(true, 0.0);
    gain_.onDragEnd = [this] { sb().setGainDb(selected_, static_cast<float>(gain_.getValue())); };
    gain_.onValueChange = [this] {
        if (!updating_ && !gain_.isMouseButtonDown())
            sb().setGainDb(selected_, static_cast<float>(gain_.getValue()));
    };
    listen_.setToggleState(sb().listenAlso(), juce::dontSendNotification);
    listen_.onClick = [this] { sb().setListenAlso(listen_.getToggleState()); };

    add_.onClick = [this] {
        const int slot = sb().firstFreeSlot();
        if (slot < 0)
            setStatus(txt("Todas as 24 posições estão ocupadas. Remova algum som."), true);
        else
            pickFile(slot);
    };
    stop_.onClick = [this] { sb().stopAll(); };
    replace_.onClick = [this] { pickFile(selected_); };
    remove_.onClick = [this] {
        if (!sb().pad(selected_).used)
            return;
        const int slot = selected_;
        ui::confirm("Remover som", txt("Remover \"") + sb().pad(slot).name + txt("\" do soundboard?"), [this, slot] {
            sb().remove(slot);
            juce::String err;
            hk_.setCombo(Hotkeys::kCount + slot, {}, err);
        });
    };
    preview_.onClick = [this] {
        sb().preview(selected_);
        if (sb().lastError.isNotEmpty())
            setStatus(sb().lastError, true);
    };
    rename_.onClick = [this] {
        if (!sb().pad(selected_).used)
            return;
        const int slot = selected_;
        ui::askText(this, "Renomear som", "Novo nome:", sb().pad(slot).name,
                    [this, slot](juce::String n) { sb().rename(slot, n); });
    };
    hotkey_.onClick = [this] {
        if (hk_.capturing() || !sb().pad(selected_).used)
            return;
        hotkey_.setButtonText(txt("Aperte a combinação..."));
        setStatus(txt("Aperte as teclas do atalho (Esc cancela)..."), false);
        juce::Component::SafePointer<SoundboardPage> self(this);
        hk_.beginCapture(Hotkeys::kCount + selected_, [self](const juce::String& error) {
            if (self == nullptr)
                return;
            self->refresh();
            self->setStatus(error.isEmpty() ? txt("Atalho salvo.") : error, error.isNotEmpty());
        });
    };
    clearKey_.onClick = [this] {
        juce::String err;
        hk_.setCombo(Hotkeys::kCount + selected_, {}, err);
        refresh();
    };

    sb().onChanged = [this] { refresh(); };
    refresh();
    startTimerHz(10);
}

SoundboardPage::~SoundboardPage() {
    stopTimer();
    sb().onChanged = nullptr;
}

void SoundboardPage::setStatus(const juce::String& text, bool error) {
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, error ? ui::kWarn : ui::kGood);
}

void SoundboardPage::select(int slot) {
    selected_ = slot;
    refresh();
}

void SoundboardPage::refresh() {
    for (int i = 0; i < Soundboard::kSlots; ++i) {
        const auto& p = sb().pad(i);
        auto& b = pads_[static_cast<std::size_t>(i)];
        if (p.used) {
            const auto c = hk_.combo(Hotkeys::kCount + i);
            b.setButtonText(p.name + (c.valid() ? "\n" + Hotkeys::describe(c) : juce::String()));
        } else {
            b.setButtonText(txt("+ vazio"));
        }
        b.setColour(juce::TextButton::buttonColourId, i == selected_ ? ui::kAccent.withAlpha(0.28f) : juce::Colour(0xff23282e));
    }
    const auto& p = sb().pad(selected_);
    selTitle_.setText(p.used ? txt("Som selecionado: ") + p.name : txt("Posição ") + juce::String(selected_ + 1) + txt(" (vazia)"),
                      juce::dontSendNotification);
    for (auto* b : {&rename_, &replace_, &remove_, &preview_, &hotkey_, &clearKey_})
        b->setEnabled(p.used);
    replace_.setEnabled(true);
    replace_.setButtonText(p.used ? txt("Trocar arquivo...") : txt("Escolher arquivo..."));
    gain_.setEnabled(p.used);
    {
        const juce::ScopedValueSetter<bool> g(updating_, true);
        gain_.setValue(p.used ? p.gainDb : 0.0, juce::dontSendNotification);
    }
    const auto c = hk_.combo(Hotkeys::kCount + selected_);
    hotkey_.setButtonText(p.used ? Hotkeys::describe(c) : "-");
    repaint();
}

void SoundboardPage::timerCallback() {
    if (!isShowing())
        return;
    for (int i = 0; i < Soundboard::kSlots; ++i)
        pads_[static_cast<std::size_t>(i)].setToggleState(sb().playing(i), juce::dontSendNotification);
}

void SoundboardPage::pickFile(int slot) {
    select(slot);
    chooser_ = std::make_unique<juce::FileChooser>(
        txt("Escolha um arquivo de áudio"), juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff;*.m4a;*.wma");
    juce::Component::SafePointer<SoundboardPage> self(this);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self, slot](const juce::FileChooser& fc) {
                              if (self == nullptr || fc.getResult() == juce::File())
                                  return;
                              const auto st = self->sb().addFile(slot, fc.getResult());
                              self->setStatus(st ? txt("Som adicionado.") : AppState::fromUtf8(st.message), !st);
                          });
}

void SoundboardPage::addFiles(const juce::StringArray& paths, int firstSlot) {
    int slot = firstSlot;
    int added = 0;
    juce::String err;
    for (const auto& p : paths) {
        if (slot < 0 || sb().pad(slot).used)
            slot = sb().firstFreeSlot();
        if (slot < 0) {
            err = txt("Sem posições livres para todos os arquivos.");
            break;
        }
        if (const auto st = sb().addFile(slot, juce::File(p)); !st)
            err = AppState::fromUtf8(st.message);
        else
            ++added;
        slot = -1;
    }
    setStatus(err.isNotEmpty() ? err : juce::String(added) + txt(" som(ns) adicionado(s)."), err.isNotEmpty());
}

void SoundboardPage::filesDropped(const juce::StringArray& files, int, int) { addFiles(files, -1); }

void SoundboardPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (const auto& c : {topCard_, gridCard_, sideCard_})
        ui::drawCard(g, c.toFloat());
}

void SoundboardPage::resized() {
    auto r = getLocalBounds().reduced(14);
    topCard_ = r.removeFromTop(150);
    r.removeFromTop(12);
    auto t = topCard_.reduced(14, 10);
    title_.setBounds(t.removeFromTop(26));
    hint_.setBounds(t.removeFromTop(36));
    auto bar = t.removeFromTop(32);
    add_.setBounds(bar.removeFromLeft(160));
    bar.removeFromLeft(8);
    stop_.setBounds(bar.removeFromLeft(130));
    bar.removeFromLeft(16);
    listen_.setBounds(bar.removeFromLeft(240));
    t.removeFromTop(6);
    auto mrow = t.removeFromTop(28);
    masterLabel_.setBounds(mrow.removeFromLeft(110));
    master_.setBounds(mrow.removeFromLeft(320));
    status_.setBounds(t);

    sideCard_ = r.removeFromRight(310);
    r.removeFromRight(12);
    gridCard_ = r;
    auto g = gridCard_.reduced(12);
    constexpr int cols = 4, rows = Soundboard::kSlots / cols;
    const int gap = 8;
    const int w = (g.getWidth() - gap * (cols - 1)) / cols, h = (g.getHeight() - gap * (rows - 1)) / rows;
    for (int i = 0; i < Soundboard::kSlots; ++i)
        pads_[static_cast<std::size_t>(i)].setBounds(g.getX() + (i % cols) * (w + gap), g.getY() + (i / cols) * (h + gap), w, h);

    auto s = sideCard_.reduced(14, 10);
    selTitle_.setBounds(s.removeFromTop(48));
    volLabel_.setBounds(s.removeFromTop(22));
    gain_.setBounds(s.removeFromTop(28));
    s.removeFromTop(10);
    hotkeyLabel_.setBounds(s.removeFromTop(22));
    auto k = s.removeFromTop(30);
    clearKey_.setBounds(k.removeFromRight(100));
    k.removeFromRight(6);
    hotkey_.setBounds(k);
    s.removeFromTop(16);
    for (auto* b : {&preview_, &rename_, &replace_, &remove_}) {
        b->setBounds(s.removeFromTop(32));
        s.removeFromTop(8);
    }
}
