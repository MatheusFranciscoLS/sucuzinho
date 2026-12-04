#include "SoundboardPage.h"

SoundboardPage::SoundboardPage(AppState& state, Hotkeys& hotkeys) : s_(state), hk_(hotkeys) {
    const auto lab = [this](juce::Label& l, const juce::String& t, float size, bool bold, juce::Colour c) {
        l.setText(t, juce::dontSendNotification);
        l.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
        l.setColour(juce::Label::textColourId, c);
        addAndMakeVisible(l);
    };
    lab(hint_,
        txt("Clique num quadro para tocar, ou arraste arquivos WAV, MP3, FLAC ou OGG para cá. O som vai para o Discord e o OBS "
            "junto com a sua voz, mesmo com o microfone mudo. Até 30 s por som."),
        13.0f, false, ui::kMuted);
    hint_.setJustificationType(juce::Justification::topLeft);
    hint_.setMinimumHorizontalScale(1.0f);
    lab(status_, {}, 12.0f, false, ui::kMuted);
    lab(selTitle_, {}, 19.0f, true, ui::kText);
    selTitle_.setMinimumHorizontalScale(0.8f);
    lab(volLabel_, "Volume do som", 13.0f, false, ui::kMuted);
    lab(masterLabel_, "Volume geral", 13.0f, false, ui::kMuted);
    lab(hotkeyLabel_, "Atalho", 13.0f, false, ui::kMuted);
    add_.setColour(juce::TextButton::buttonColourId, ui::kAccent);
    add_.setColour(juce::TextButton::textColourOffId, ui::kOnAccent);
    remove_.setColour(juce::TextButton::textColourOffId, ui::kDanger);
    clearKey_.setTooltip(txt("Remove o atalho deste som"));
    hotkey_.setTitle("Atalho do som");
    hotkey_.setTooltip(txt("Clique e aperte a combinação"));

    for (juce::Button* b : std::initializer_list<juce::Button*>{&add_, &stop_, &rename_, &replace_, &remove_, &preview_, &hotkey_, &clearKey_})
        addAndMakeVisible(*b);
    addAndMakeVisible(listen_);
    addAndMakeVisible(master_);
    addAndMakeVisible(gain_);
    for (int i = 0; i < Soundboard::kSlots; ++i) {
        auto& b = pads_[static_cast<std::size_t>(i)];
        b.setClickingTogglesState(false);
        b.slot = i;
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
        hotkey_.setWaiting(true);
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
        const auto c = hk_.combo(Hotkeys::kCount + i);
        b.used = p.used;
        b.selected = i == selected_;
        b.name = p.used ? p.name : juce::String();
        b.combo = p.used && c.valid() ? Hotkeys::describe(c) : juce::String();
        b.setButtonText(p.used ? p.name + (c.valid() ? ", " + b.combo : juce::String())
                               : txt("Posição ") + juce::String(i + 1) + txt(" vazia"));
        b.repaint();
    }
    const auto& p = sb().pad(selected_);
    selTitle_.setText(p.used ? p.name : txt("Posição ") + juce::String(selected_ + 1) + txt(" vazia"),
                      juce::dontSendNotification);
    for (juce::Button* b : std::initializer_list<juce::Button*>{&rename_, &replace_, &remove_, &preview_, &hotkey_, &clearKey_})
        b->setEnabled(p.used);
    replace_.setEnabled(true);
    replace_.setButtonText(p.used ? txt("Trocar arquivo…") : txt("Escolher arquivo…"));
    gain_.setEnabled(p.used);
    {
        const juce::ScopedValueSetter<bool> g(updating_, true);
        gain_.setValue(p.used ? p.gainDb : 0.0, juce::dontSendNotification);
    }
    const auto c = hk_.combo(Hotkeys::kCount + selected_);
    hotkey_.setWaiting(false);
    hotkey_.setButtonText(p.used ? Hotkeys::describe(c) : "-");
    repaint();
}

void SoundboardPage::timerCallback() {
    if (!isShowing())
        return;
    for (int i = 0; i < Soundboard::kSlots; ++i)
        if (auto& pad = pads_[static_cast<std::size_t>(i)]; pad.getToggleState() != sb().playing(i)) {
            pad.setToggleState(sb().playing(i), juce::dontSendNotification);
            pad.repaint();
        }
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

void SoundboardPage::Pad::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    const bool playing = getToggleState();
    const float radius = 10.0f;
    if (!used) {
        juce::Path outline;
        outline.addRoundedRectangle(r, radius);
        juce::Path dashed;
        const float dashes[] = {5.0f, 4.0f};
        juce::PathStrokeType(1.2f).createDashedStroke(dashed, outline, dashes, 2);
        g.setColour(selected ? ui::kAccent.withAlpha(0.8f) : (highlighted ? ui::kMuted : ui::kLine.brighter(0.15f)));
        g.fillPath(dashed);
        if (highlighted || selected) {
            g.setColour(ui::kAccent.withAlpha(0.05f));
            g.fillRoundedRectangle(r, radius);
        }
        g.setColour(highlighted || selected ? ui::kText : ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(txt("+ Adicionar"), r, juce::Justification::centred, false);
    } else {
        auto fill = playing ? ui::kAccent.withAlpha(0.22f) : ui::kRowB;
        if (highlighted && !playing)
            fill = fill.brighter(0.08f);
        if (down)
            fill = fill.darker(0.15f);
        g.setColour(fill);
        g.fillRoundedRectangle(r, radius);
        g.setColour(playing || selected ? ui::kAccent : ui::kLine);
        g.drawRoundedRectangle(r.reduced(0.5f), radius, playing ? 2.0f : (selected ? 1.5f : 1.0f));

        auto in = r.reduced(12.0f, 9.0f);
        auto top = in.removeFromTop(16.0f);
        if (playing) { // "tocando": três barrinhas
            g.setColour(ui::kAccent);
            for (int i = 0; i < 3; ++i) {
                const float bh = 6.0f + static_cast<float>((i * 5 + 3) % 9);
                g.fillRoundedRectangle(top.getRight() - 16.0f + static_cast<float>(i) * 6.0f, top.getBottom() - bh, 3.5f, bh, 1.5f);
            }
        }
        // atalho embaixo, nome no meio
        auto bottom = in.removeFromBottom(20.0f);
        if (combo.isNotEmpty() && ui::keycapsWidth(combo, 18.0f) <= bottom.getWidth())
            ui::drawKeycaps(g, bottom.getX(), bottom.getCentreY(), combo, 18.0f);
        g.setColour(ui::kText);
        g.setFont(juce::FontOptions(14.5f, juce::Font::bold));
        g.drawFittedText(name, in.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
    }
    // número da posição
    g.setColour(selected || playing ? ui::kAccent : ui::kMuted.withAlpha(0.8f));
    g.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 11.5f, juce::Font::plain));
    g.drawText(juce::String(slot + 1).paddedLeft('0', 2), juce::Rectangle<float>(r.getX() + 12.0f, r.getY() + 8.0f, 30.0f, 16.0f),
               juce::Justification::centredLeft, false);
    if (hasKeyboardFocus(true)) {
        g.setColour(ui::kAccent.withAlpha(0.8f));
        g.drawRoundedRectangle(r.expanded(0.5f), radius + 1.0f, 1.5f);
    }
}

void SoundboardPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    for (const auto& c : {topCard_, gridCard_, sideCard_})
        ui::drawCard(g, c.toFloat());
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold).withKerningFactor(0.08f));
    g.setColour(ui::kMuted);
    const auto caption = [&g](const juce::Rectangle<int>& card, const juce::String& text) {
        g.drawText(text, card.getX() + 18, card.getY() + 14, card.getWidth() - 36, 16, juce::Justification::centredLeft, false);
    };
    caption(topCard_, txt("SOUNDBOARD"));
    int used = 0;
    for (int i = 0; i < Soundboard::kSlots; ++i)
        used += s_.soundboard().pad(i).used ? 1 : 0;
    caption(gridCard_, txt("SONS  ·  ") + juce::String(used) + " de " + juce::String(Soundboard::kSlots));
    caption(sideCard_, txt("SOM SELECIONADO"));
}

void SoundboardPage::resized() {
    auto r = getLocalBounds().reduced(16);
    status_.setBounds(r.removeFromBottom(22));
    r.removeFromBottom(8);
    topCard_ = r.removeFromTop(124);
    r.removeFromTop(12);
    {
        auto t = topCard_.reduced(18, 14);
        t.removeFromTop(22);
        hint_.setBounds(t.removeFromTop(38));
        t.removeFromTop(6);
        auto bar = t.removeFromTop(32);
        add_.setBounds(bar.removeFromLeft(170));
        bar.removeFromLeft(8);
        stop_.setBounds(bar.removeFromLeft(140));
        bar.removeFromLeft(20);
        listen_.setBounds(bar.removeFromLeft(200));
        bar.removeFromLeft(12);
        masterLabel_.setBounds(bar.removeFromLeft(96));
        master_.setBounds(bar.removeFromLeft(std::min(320, bar.getWidth())));
    }

    sideCard_ = r.removeFromRight(r.getWidth() >= 1040 ? 320 : 290);
    r.removeFromRight(12);
    gridCard_ = r;
    {
        auto g = gridCard_.reduced(14, 12);
        g.removeFromTop(28);
        constexpr int cols = 4, rows = Soundboard::kSlots / cols;
        const int gap = 8;
        const int w = (g.getWidth() - gap * (cols - 1)) / cols, h = (g.getHeight() - gap * (rows - 1)) / rows;
        for (int i = 0; i < Soundboard::kSlots; ++i)
            pads_[static_cast<std::size_t>(i)].setBounds(g.getX() + (i % cols) * (w + gap), g.getY() + (i / cols) * (h + gap), w, h);
    }
    {
        auto s = sideCard_.reduced(18, 14);
        s.removeFromTop(26);
        selTitle_.setBounds(s.removeFromTop(34));
        s.removeFromTop(10);
        volLabel_.setBounds(s.removeFromTop(20));
        gain_.setBounds(s.removeFromTop(28));
        s.removeFromTop(14);
        hotkeyLabel_.setBounds(s.removeFromTop(20));
        auto k = s.removeFromTop(36);
        clearKey_.setBounds(k.removeFromRight(70).withSizeKeepingCentre(70, 32));
        k.removeFromRight(8);
        hotkey_.setBounds(k);
        s.removeFromTop(20);
        preview_.setBounds(s.removeFromTop(34));
        s.removeFromTop(8);
        auto two = s.removeFromTop(32);
        const int half = (two.getWidth() - 8) / 2;
        rename_.setBounds(two.removeFromLeft(half));
        replace_.setBounds(two.withTrimmedLeft(8));
        s.removeFromTop(8);
        remove_.setBounds(s.removeFromTop(32));
    }
}
