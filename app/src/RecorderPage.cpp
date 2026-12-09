#include "RecorderPage.h"
#include "Text.h"

#include "AudioExport.h"
#include "ClipboardImage.h"

#include <vc_core/AudioTools.h>
#include <vc_core/ResolveExport.h>

#include <vc_core/OggOpus.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <tuple>
#include <cmath>

namespace {
constexpr double kMaxSeconds = 120.0 * 60.0; // limite de segurança (memória): 2 horas (1,4 GB a 48 kHz)
const juce::String kMarkKeys = "1234567890qwerty";

juce::Colour catColour(int c) { return juce::Colour(0xff000000u | vc::markerCategory(c).rgb); }

juce::String secs(double s) { return juce::String(s, 1).replaceCharacter('.', ',') + " s"; }

double parseTime(const juce::String& in, bool& ok) {
    auto s = in.trim().replaceCharacter(',', '.');
    ok = s.isNotEmpty() && s.containsOnly("0123456789.:");
    if (!ok)
        return 0.0;
    double total = 0.0;
    juce::StringArray parts;
    parts.addTokens(s, ":", "");
    for (const auto& p : parts)
        total = total * 60.0 + p.getDoubleValue();
    return total;
}
} // namespace

// ---------------------------------------------------------------------------------------------------------------
struct RecorderPage::LabelList final : juce::ListBoxModel {
    explicit LabelList(RecorderPage& page) : p(page) {}
    int getNumRows() override { return static_cast<int>(p.markerRows_.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= getNumRows())
            return;
        const auto& l = p.rec_.labels()[static_cast<std::size_t>(p.markerRows_[static_cast<std::size_t>(row)])];
        if (selected) {
            g.setColour(juce::Colours::white.withAlpha(0.10f));
            g.fillRect(0, 0, w, h);
        }
        g.setColour(catColour(l.category));
        g.fillRoundedRectangle(4.0f, 4.0f, 7.0f, static_cast<float>(h - 8), 3.0f);
        const double sr = p.rec_.sampleRate();
        auto t = WaveformView::formatTime(static_cast<double>(l.start) / sr);
        if (l.end > l.start)
            t << " – " << WaveformView::formatTime(static_cast<double>(l.end) / sr);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(t, 18, 2, w - 22, h / 2 - 1, juce::Justification::centredLeft, true);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(juce::String(vc::markerCategory(l.category).name) + (l.text.empty() ? "" : ": ") +
                       juce::String::fromUTF8(l.text.c_str()),
                   18, h / 2 - 1, w - 22, h / 2, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged(int last) override {
        if (last >= 0 && last < getNumRows())
            p.pickLabel(p.markerRows_[static_cast<std::size_t>(last)]);
    }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override {
        if (row >= 0 && row < getNumRows())
            p.editLabel(p.markerRows_[static_cast<std::size_t>(row)]);
    }
    void deleteKeyPressed(int) override { p.removeSelectedLabel(); }
    RecorderPage& p;
};

// Lista dos takes (vozes gravadas): número grande, trecho e duração.
struct RecorderPage::TakeList final : juce::ListBoxModel {
    explicit TakeList(RecorderPage& page) : p(page) {}
    int getNumRows() override { return p.rec_.takeCount(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        const auto tk = p.rec_.takes();
        if (row < 0 || row >= static_cast<int>(tk.size()))
            return;
        const auto& t = tk[static_cast<std::size_t>(row)];
        if (selected) {
            g.setColour(juce::Colours::white.withAlpha(0.10f));
            g.fillRect(0, 0, w, h);
        }
        const double sr = p.rec_.sampleRate();
        g.setColour(juce::Colour(ui::kAccent));
        g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
        g.drawText(juce::String::fromUTF8(t.text.c_str()), 8, 0, 44, h, juce::Justification::centred, false);
        const auto cs = p.mode_ == Mode::Recording ? vc::ClipStats{} : p.takeClipStats(row);
        constexpr int kBadgeW = 92;
        const bool hasBadge = cs.peak > 0.0f;
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(txt("Voz ") + juce::String::fromUTF8(t.text.c_str()) + (t.name.empty() ? juce::String() : "  " + juce::String::fromUTF8(t.name.c_str())), 58, 3, w - 64 - (hasBadge ? kBadgeW : 0), h / 2 - 2, juce::Justification::centredLeft, true);
        if (hasBadge) {
            const bool clipped = cs.events > 0;
            g.setColour(clipped ? juce::Colour(ui::kDanger) : juce::Colour(ui::kMuted));
            g.setFont(juce::FontOptions(12.0f, clipped ? juce::Font::bold : juce::Font::plain));
            g.drawText(clipped ? txt("estourou ") + juce::String(static_cast<int>(cs.events)) + "x"
                               : txt("pico ") + juce::String(juce::Decibels::gainToDecibels(cs.peak), 1) + " dB",
                       w - kBadgeW - 6, 3, kBadgeW, h / 2 - 2, juce::Justification::centredRight, false);
        }
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(WaveformView::formatTime(static_cast<double>(t.start) / sr, false) + " a " +
                       WaveformView::formatTime(static_cast<double>(t.end) / sr, false) + "   " +
                       secs(static_cast<double>(t.end - t.start) / sr),
                   58, h / 2, w - 64, h / 2 - 3, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged(int last) override {
        if (last >= 0)
            p.pickTake(last);
    }
    void deleteKeyPressed(int) override { p.deleteSelectedTake(); }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override {
        p.takeList_.selectRow(row);
        p.renameSelectedTake();
    }
    juce::var getDragSourceDescription(const juce::SparseSet<int>& rows) override {
        return rows.isEmpty() || p.mode_ != Mode::Idle ? juce::var() : juce::var("voz:" + juce::String(rows[0]));
    }
    RecorderPage& p;
};

// ---------------------------------------------------------------------------------------------------------------
RecorderPage::RecorderPage(AppState& state, Hotkeys& hotkeys) : s_(state), rec_(state.engine().sampleRate()), hk_(hotkeys) {
    labelModel_ = std::make_unique<LabelList>(*this);
    labelList_.setModel(labelModel_.get());
    labelList_.setRowHeight(36);
    labelList_.setColour(juce::ListBox::backgroundColourId, ui::kCard);
    labelList_.setColour(juce::ListBox::outlineColourId, ui::kLine);
    labelList_.setOutlineThickness(1);
    takeModel_ = std::make_unique<TakeList>(*this);
    takeList_.setModel(takeModel_.get());
    takeList_.setRowHeight(42);
    voiceView_.setViewedComponent(&voiceGrid_, false);
    voiceView_.setScrollBarsShown(true, false);
    voiceGrid_.onPick = [this](const std::string& id) {
        if (const auto* e = s_.lib().find(id); e && s_.apply(id)) {
            setStatus(txt("Voz ativa: ") + AppState::fromUtf8(e->preset.name) + txt(". Vale para o que você gravar daqui em diante."));
            voiceGrid_.setCurrent(id);
        }
    };
    voiceGrid_.onMenu = [this](const std::string& id, juce::Point<int> p) { voiceMenu(id, p); };
    voiceGrid_.onPaste = [this](const std::string& id) { pasteVoiceImage(id); };
    voiceFolder_.onChange = [this] {
        const int i = voiceFolder_.getSelectedId() - 10;
        voiceFolderFilter_ = i >= 0 && i < static_cast<int>(voiceFolders_.size()) ? voiceFolders_[static_cast<std::size_t>(i)] : std::string();
        refreshVoices();
    };
    voiceNewFolder_.onClick = [this] { newVoiceFolder(); };
    voiceSaveHere_.onClick = [this] { saveVoiceHere(); };
    voiceNewFolder_.setTooltip(txt("Cria uma pasta de vozes, por exemplo uma para cada personagem"));
    voiceSaveHere_.setTooltip(txt("Guarda a voz que está ativa agora, com os ajustes atuais, na pasta escolhida"));
    for (juce::ListBox* l : std::initializer_list<juce::ListBox*>{&takeList_}) {
        l->setColour(juce::ListBox::backgroundColourId, ui::kCard);
        l->setColour(juce::ListBox::outlineColourId, ui::kLine);
        l->setOutlineThickness(1);
    }
    voiceSearch_.setTextToShowWhenEmpty(txt("Buscar voz"), ui::kMuted);
    voiceSearch_.onTextChange = [this] { refreshVoices(); };
    tabTakes_.onClick = [this] { setSideTab(0); };
    tabMarks_.onClick = [this] { setSideTab(1); };
    tabVoices_.onClick = [this] { setSideTab(2); };
    takeBack_.onClick = [this] { moveSelectedTake(-1); };
    takeFwd_.onClick = [this] { moveSelectedTake(1); };
    takeDelete_.onClick = [this] { deleteSelectedTake(); };
    takeRetake_.onClick = [this] { startRetake(); };
    takeRename_.onClick = [this] { renameSelectedTake(); };
    takeRetake_.setTooltip(txt("Grava de novo só a voz escolhida. O número, o nome e os marcadores ficam; as vozes seguintes se ajustam ao novo tamanho."));
    takeList_.onMove = [this](int from, int to) {
        if (mode_ != Mode::Idle)
            return;
        stopPlayback();
        if (rec_.moveTake(from, to)) {
            view_.modelChanged();
            refreshUi();
            takeList_.selectRow(to, false, true);
            setStatus(txt("Voz movida para a posição ") + juce::String(to + 1) + txt(". Os números foram refeitos sozinhos. Ctrl+Z desfaz."));
        }
    };
    resolveFps_ = std::clamp(s_.engine().settings().getIntValue("resolve.fps", 1), 0, static_cast<int>(vc::frameRates().size()) - 1);
    resolveStart_ = s_.engine().settings().getValue("resolve.start", "01:00:00:00");

    info_.setFont(juce::FontOptions(13.0f));
    info_.setJustificationType(juce::Justification::centredRight);
    info_.setColour(juce::Label::textColourId, ui::kMuted);
    status_.setFont(juce::FontOptions(13.0f));
    status_.setColour(juce::Label::textColourId, ui::kMuted);
    listTitle_.setText("Marcadores", juce::dontSendNotification);
    listTitle_.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    markTitle_.setText(txt("clique ou use a tecla · valem no início da voz · com seleção, marcam o trecho"), juce::dontSendNotification);
    markTitle_.setFont(juce::FontOptions(13.0f));
    timeBig_.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 27.0f, juce::Font::plain));
    timeBig_.setJustificationType(juce::Justification::centred);
    timeBig_.setColour(juce::Label::textColourId, ui::kText);
    timeBig_.setInterceptsMouseClicks(false, false);
    timeBig_.setTitle(txt("Tempo"));
    markTitle_.setColour(juce::Label::textColourId, ui::kMuted);

    source_.addItem(txt("Voz processada"), 2);
    source_.addItem(txt("Microfone original"), 1);
    source_.setTooltip(txt("Voz processada grava o que sai para o Discord ou o OBS. Microfone original grava sem efeitos."));
    source_.setSelectedId(2, juce::dontSendNotification);

    // Linha de ferramentas (1.3): edição | visualização à esquerda, arquivo e entrega à direita. Os botões raros ficam
    // no menu "Mais"; novo, abrir, salvar e restaurar ficam no menu "Arquivo" (Ctrl+S continua salvando direto).
    toolbarButtons_ = {&undo_, &redo_, &cut_, &copy_, &paste_, &delete_, &silence_, &more_,
                       &zoomOut_, &zoomIn_, &zoomAll_, &zoomSel_, &file_, &export_, &resolve_};
    undo_.setButtonText({}); // seta desenhada em paintOverChildren (o símbolo de texto sai minúsculo)
    redo_.setButtonText({});
    zoomOut_.setButtonText(txt("−"));
    zoomIn_.setButtonText("+");
    resolve_.setButtonText(txt("Pacote do Resolve…"));
    compact_.setButtonText(txt("Compacto"));
    for (auto [b, name, tip] : {std::tuple{&undo_, "Desfazer", "Desfazer (Ctrl+Z)"}, std::tuple{&redo_, "Refazer", "Refazer (Ctrl+Y)"},
                                std::tuple{&zoomOut_, "Zoom -", "Afastar (Ctrl+3)"}, std::tuple{&zoomIn_, "Zoom +", "Aproximar (Ctrl+1)"}}) {
        b->setTitle(txt(name));
        b->setTooltip(txt(tip));
    }
    zoomAll_.setTooltip(txt("Mostrar a gravação inteira (Ctrl+F)"));
    zoomSel_.setTooltip(txt("Aproximar na seleção"));
    file_.setTooltip(txt("Novo, abrir áudio ou sessão, salvar e restaurar a versão salva."));
    file_.onClick = [this] { fileMenu(); };
    toast_.setJustificationType(juce::Justification::centredLeft);
    toast_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    toast_.setColour(juce::Label::backgroundColourId, juce::Colour(0xee14181f));
    toast_.setColour(juce::Label::textColourId, juce::Colours::white);
    toast_.setBorderSize(juce::BorderSize<int>(0, 14, 0, 10));
    toast_.setInterceptsMouseClicks(false, false);
    dirty_.setJustificationType(juce::Justification::centredLeft);
    dirty_.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    compact_.setTooltip(txt("Janela pequena sempre na frente: mostra o tempo, o nível, o botão Parar e os marcadores sem abrir o Gravador."));
    more_.setTooltip(txt("Fade, ganho, rampa de volume, normalizar, remover cliques, dividir voz, selecionar por tempo e outras ferramentas."));
    loopBtn_.setClickingTogglesState(true);
    loopBtn_.setColour(juce::TextButton::buttonOnColourId, ui::kAccent);
    loopBtn_.setTooltip(txt("Repete a seleção sem parar (ou a gravação toda, se nada estiver selecionado). Tecla L."));
    loopBtn_.onClick = [this] { setLoop(loopBtn_.getToggleState()); };
    punchBtn_.setTooltip(txt("Regrava só um trecho: selecione o trecho (ou ponha o cursor onde começa). Você ouve os 2 segundos antes, a gravação começa sozinha e a troca só vale depois que você confirmar."));
    punchBtn_.onClick = [this] { startPunch(); };
    compact_.onClick = [this] { openCompact(); };
    more_.onClick = [this] { moreMenu(); };
    for (auto* c : std::initializer_list<juce::Component*>{&view_, &overview_, &labelList_, &info_, &status_, &markTitle_, &timeBig_, &labelsMenu_,
                                                           &record_, &play_, &loopBtn_, &punchBtn_, &source_, &compact_, &dirty_, &labelEdit_, &labelRemove_, &takeList_, &voiceView_, &voiceFolder_, &voiceNewFolder_, &voiceSaveHere_, &voiceSearch_,
                                                           &tabTakes_, &tabMarks_, &tabVoices_, &takeBack_, &takeFwd_, &takeDelete_, &takeRetake_, &takeRename_})
        addAndMakeVisible(*c);
    for (auto* b : toolbarButtons_)
        addAndMakeVisible(*b);
    addChildComponent(toast_); // por cima da onda

    for (int c = 0; c < vc::kMarkerCategoryCount; ++c) {
        auto* b = markButtons_.add(new juce::TextButton(kMarkKeys.substring(c, c + 1).toUpperCase() + "  " + juce::String::fromUTF8(vc::markerShortName(c))));
        const auto col = catColour(c);
        b->setColour(juce::TextButton::buttonColourId, col.withAlpha(0.88f));
        const auto txtCol = vc::darkTextOn(vc::markerCategory(c).rgb) ? juce::Colours::black : juce::Colours::white;
        b->setColour(juce::TextButton::textColourOffId, txtCol);
        b->setColour(juce::TextButton::textColourOnId, txtCol);
        b->setTooltip(juce::String(vc::markerCategory(c).name) + txt("  ·  cor ") + vc::markerResolveColor(c) + txt(" no DaVinci Resolve  ·  tecla ") +
                      kMarkKeys.substring(c, c + 1).toUpperCase());
        b->onClick = [this, c] { addMarker(c); };
        addAndMakeVisible(b);
    }

    record_.onClick = [this] { toggleRecord(); };
    play_.onClick = [this] { togglePlay(); };
    undo_.onClick = [this] { doUndo(); };
    redo_.onClick = [this] { doRedo(); };
    cut_.onClick = [this] { doCut(); };
    copy_.onClick = [this] { doCopy(); };
    paste_.onClick = [this] { doPaste(); };
    delete_.onClick = [this] { doDelete(); };
    silence_.onClick = [this] { doSilence(); };
    trim_.onClick = [this] { doTrim(); };
    fadeIn_.onClick = [this] { doFade(true); };
    fadeOut_.onClick = [this] { doFade(false); };
    gain_.onClick = [this] { doGain(); };
    normalize_.onClick = [this] { doNormalize(); };
    reverse_.onClick = [this] { doReverse(); };
    applyPreset_.onClick = [this] { doApplyPreset(); };
    zoomIn_.onClick = [this] { view_.zoomBy(1.6, view_.hasSelection() ? view_.selStart() : view_.cursor()); };
    zoomOut_.onClick = [this] { view_.zoomBy(1.0 / 1.6, view_.hasSelection() ? view_.selStart() : view_.cursor()); };
    zoomAll_.onClick = [this] { view_.zoomAll(); };
    zoomSel_.onClick = [this] { view_.zoomSelection(); };
    new_.onClick = [this] { newRecording(); };
    openAudio_.onClick = [this] { openAudio(); };
    openProject_.onClick = [this] { openProject(); };
    save_.onClick = [this] { saveProject(false); };
    saveAs_.onClick = [this] { saveProject(true); };
    revert_.onClick = [this] { revertProject(); };
    export_.onClick = [this] { doExport(); };
    labelsMenu_.onClick = [this] {
        juce::PopupMenu m;
        m.addItem(1, txt("Exportar marcadores"), mode_ == Mode::Idle && !markerRows_.empty());
        m.addItem(2, txt("Importar marcadores"), mode_ == Mode::Idle && rec_.frames() > 0);
        m.addSeparator();
        m.addItem(3, txt("Atalhos de marcador"));
        m.addItem(4, txt("Marcar ponto de sincronismo no cursor"), mode_ == Mode::Idle && rec_.frames() > 0);
        juce::WeakReference<RecorderPage> weak(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&labelsMenu_), [weak](int r) {
            if (auto* self = weak.get()) {
                if (r == 1)
                    self->saveLabelsText();
                else if (r == 2)
                    self->loadLabelsText();
                else if (r == 3)
                    self->openMarkerKeys();
                else if (r == 4)
                    self->markSync();
            }
        });
    };
    resolve_.onClick = [this] { exportResolve(); };
    resolve_.setTooltip(txt("Cria uma pasta de entrega para o editor de vídeo: áudio WAV, marcadores coloridos em EDL, vozes em XML e um texto de informações."));
    labelEdit_.onClick = [this] {
        if (const int i = selectedLabelIndex(); i >= 0)
            editLabel(i);
    };
    labelRemove_.onClick = [this] { removeSelectedLabel(); };

    view_.setWantsKeyboardFocus(true);
    view_.onViewChanged = [this] { refreshUi(); };
    view_.onLabelClicked = [this](int i) { selectLabel(i); };
    view_.onLabelEdit = [this](int i) { editLabel(i); };
    view_.onLabelMenu = [this](int i, juce::Point<int> p) { labelMenu(i, p); };
    view_.onVoiceClicked = [this](int i) {
        if (mode_ != Mode::Idle)
            return;
        voiceClickSync_ = true;
        takeList_.selectRow(i, false, true);
        voiceClickSync_ = false;
    };
    view_.onHandleEdit = [this](HandleKind k, int i, double v) { applyHandle(k, i, v); };
    view_.onWaveMenu = [this](std::int64_t f, juce::Point<int> p) { waveRightClick(f, p); };

    setSideTab(0); // só aqui: precisa dos botões de marcador já criados
    setStatus(txt("Pronto. Grave sua voz (já com os efeitos do preset ativo) ou abra um arquivo de áudio para editar."));
    refreshUi();
    startTimerHz(30);
    juce::WeakReference<RecorderPage> weak(this);
    juce::MessageManager::callAsync([weak] {
        if (auto* self = weak.get())
            self->checkRecovery();
    });
}


void RecorderPage::paint(juce::Graphics& g) {
    g.fillAll(ui::kBg);
    // cartão de transporte (gravar, tocar, tempo); borda vermelha enquanto grava
    if (!transportArea_.isEmpty()) {
        const auto c = transportArea_.toFloat();
        g.setColour(ui::kCard);
        g.fillRoundedRectangle(c, 12.0f);
        const bool rec = mode_ == Mode::Recording;
        g.setColour(rec ? ui::kDanger.withAlpha(0.85f) : ui::kLine);
        g.drawRoundedRectangle(c.reduced(0.5f), 12.0f, rec ? 1.6f : 1.0f);
    }
    // traços entre os grupos da linha de ferramentas
    g.setColour(ui::kLine);
    for (const int x : toolSeparators_)
        g.fillRect(x, toolArea_.getY() + 6, 1, 20);
    if (!meterArea_.isEmpty()) { // medidor de nível: barra do pico, traço do RMS
        const auto r = meterArea_.toFloat();
        g.setColour(ui::kField);
        g.fillRoundedRectangle(r, 3.0f);
        const auto pos = [&](float lin) {
            const float db = juce::Decibels::gainToDecibels(std::max(lin, 1.0e-5f));
            return juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
        };
        const float pk = mode_ == Mode::Recording ? pos(livePeak_) : 0.0f;
        const float rms = mode_ == Mode::Recording ? pos(liveRms_) : 0.0f;
        g.setColour(livePeak_ >= 0.98f ? ui::kDanger : (pk > 0.83f ? ui::kWarn : ui::kGood));
        g.fillRoundedRectangle(r.withWidth(r.getWidth() * pk), 3.0f);
        if (rms > 0.0f) {
            g.setColour(juce::Colours::white);
            g.fillRect(r.getX() + r.getWidth() * rms - 1.0f, r.getY(), 2.0f, r.getHeight());
        }
    }
}

void RecorderPage::resized() {
    auto r = getLocalBounds().reduced(16, 14);

    // ---- cartão de transporte: botões à esquerda, tempo no meio, fonte e modo compacto à direita
    transportArea_ = r.removeFromTop(78);
    {
        auto t = transportArea_.reduced(14, 0);
        const auto place = [&t](juce::Component& c, int w, int h) {
            c.setBounds(t.removeFromLeft(w).withSizeKeepingCentre(w, h));
            t.removeFromLeft(8);
        };
        place(record_, 136, 42);
        place(play_, 132, 36);
        place(loopBtn_, 92, 36);
        place(punchBtn_, 146, 36);
        const bool narrow = t.getWidth() < 470;
        auto right = t.removeFromRight(narrow ? 250 : 312);
        compact_.setBounds(right.removeFromRight(narrow ? 92 : 104).withSizeKeepingCentre(narrow ? 92 : 104, 34));
        right.removeFromRight(8);
        source_.setBounds(right.withSizeKeepingCentre(right.getWidth(), 34));
        t.removeFromRight(12);
        auto mid = t.withSizeKeepingCentre(t.getWidth(), 66);
        timeBig_.setBounds(mid.removeFromTop(34));
        mid.removeFromTop(5);
        meterArea_ = mid.removeFromTop(7).withSizeKeepingCentre(std::min(220, mid.getWidth()), 7);
        mid.removeFromTop(3);
        dirty_.setBounds(mid);
        dirty_.setJustificationType(juce::Justification::centred);
    }
    r.removeFromTop(10);

    // ---- linha de ferramentas por contexto: gravando, some; parado, grupos edição | zoom à esquerda e
    // arquivo e entrega à direita (vai para a linha de baixo se não couber)
    const bool recording = mode_ == Mode::Recording;
    toolSeparators_.clear();
    toolArea_ = {};
    for (auto* b : toolbarButtons_)
        b->setVisible(!recording);
    if (!recording) {
        const juce::Font font(juce::FontOptions(14.0f));
        const auto widthOf = [&font](juce::TextButton* b) {
            juce::GlyphArrangement ga;
            ga.addLineOfText(font, b->getButtonText(), 0.0f, 0.0f);
            return std::max(b->getButtonText().length() <= 1 ? 38 : 52, static_cast<int>(ga.getBoundingBox(0, -1, true).getWidth()) + 24);
        };
        const std::vector<std::vector<juce::TextButton*>> leftGroups{{&undo_, &redo_},
                                                                     {&cut_, &copy_, &paste_, &delete_, &silence_, &more_},
                                                                     {&zoomOut_, &zoomIn_, &zoomAll_, &zoomSel_}};
        const std::vector<juce::TextButton*> rightGroup{&file_, &export_, &resolve_};
        constexpr int gap = 6, groupGap = 25, rowH = 32;
        int leftW = 0, rightW = 0;
        for (const auto& grp : leftGroups)
            for (auto* b : grp)
                leftW += widthOf(b) + gap;
        leftW += groupGap * 2;
        for (auto* b : rightGroup)
            rightW += widthOf(b) + gap;
        const bool twoRows = leftW + rightW + 24 > r.getWidth();
        toolArea_ = r.removeFromTop(twoRows ? rowH * 2 + 6 : rowH);
        int x = toolArea_.getX();
        for (size_t gi = 0; gi < leftGroups.size(); ++gi) {
            if (gi > 0) {
                toolSeparators_.push_back(x - gap + (groupGap + gap) / 2);
                x += groupGap;
            }
            for (auto* b : leftGroups[gi]) {
                const int w = widthOf(b);
                b->setBounds(x, toolArea_.getY(), w, rowH);
                x += w + gap;
            }
        }
        int rx = toolArea_.getRight();
        const int ry = twoRows ? toolArea_.getY() + rowH + 6 : toolArea_.getY();
        for (auto it = rightGroup.rbegin(); it != rightGroup.rend(); ++it) {
            const int w = widthOf(*it);
            rx -= w;
            (*it)->setBounds(rx, ry, w, rowH);
            rx -= gap;
        }
        r.removeFromTop(12);
    }

    // ---- marcadores: título, dica e menu na mesma linha; 16 botões em duas fileiras
    {
        auto head = r.removeFromTop(24);
        labelsMenu_.setBounds(head.removeFromRight(136).withSizeKeepingCentre(136, 24));
        head.removeFromLeft(92); // "Marcadores" é desenhado em paintOverChildren
        markTitle_.setBounds(head);
    }
    r.removeFromTop(6);
    auto marks = r.removeFromTop(2 * 30 + 6);
    const int cw = (marks.getWidth() - 7 * 6) / 8;
    for (int i = 0; i < vc::kMarkerCategoryCount; ++i) {
        const int col = i % 8, row = i / 8;
        markButtons_[i]->setBounds(marks.getX() + col * (cw + 6), marks.getY() + row * 36, cw, 30);
    }
    r.removeFromTop(12);

    // ---- rodapé: mensagem à esquerda, detalhes (seleção, total, taxa) à direita
    auto foot = r.removeFromBottom(22);
    info_.setBounds(foot.removeFromRight(std::min(520, foot.getWidth() / 2)));
    status_.setBounds(foot);
    r.removeFromBottom(6);

    // ---- onda à esquerda, painel de vozes/marcadores à direita
    auto right = r.removeFromRight(r.getWidth() < 900 ? 290 : 330);
    r.removeFromRight(10);
    overview_.setBounds(r.removeFromBottom(48));
    r.removeFromBottom(6);
    view_.setBounds(r);
    toast_.setBounds(r.getX() + 10, r.getBottom() - 100, std::min(520, r.getWidth() - 20), 44);
    auto tabs = right.removeFromTop(32);
    const int tw = (tabs.getWidth() - 8) / 3;
    tabTakes_.setBounds(tabs.removeFromLeft(tw));
    tabs.removeFromLeft(4);
    tabMarks_.setBounds(tabs.removeFromLeft(tw));
    tabs.removeFromLeft(4);
    tabVoices_.setBounds(tabs);
    right.removeFromTop(6);
    auto btns = sideTab_ == 2 ? juce::Rectangle<int>() : right.removeFromBottom(sideTab_ == 0 ? 66 : 30);
    if (sideTab_ != 2)
        right.removeFromBottom(6);
    if (sideTab_ == 0) {
        auto row1 = btns.removeFromTop(30);
        btns.removeFromTop(6);
        const int bw = (row1.getWidth() - 8) / 3;
        takeBack_.setBounds(row1.removeFromLeft(bw));
        row1.removeFromLeft(4);
        takeFwd_.setBounds(row1.removeFromLeft(bw));
        row1.removeFromLeft(4);
        takeDelete_.setBounds(row1);
        takeRetake_.setBounds(btns.removeFromLeft((btns.getWidth() - 4) / 2));
        btns.removeFromLeft(4);
        takeRename_.setBounds(btns);
    } else {
        labelEdit_.setBounds(btns.removeFromLeft((btns.getWidth() - 6) / 2));
        btns.removeFromLeft(6);
        labelRemove_.setBounds(btns);
    }
    takeList_.setBounds(right);
    labelList_.setBounds(right);
    voiceSearch_.setBounds(right.removeFromTop(28));
    right.removeFromTop(6);
    {
        auto folderRow = right.removeFromTop(28);
        voiceNewFolder_.setBounds(folderRow.removeFromRight(76));
        folderRow.removeFromRight(6);
        voiceFolder_.setBounds(folderRow);
        right.removeFromTop(6);
        voiceSaveHere_.setBounds(right.removeFromBottom(30));
        right.removeFromBottom(6);
    }
    voiceView_.setBounds(right);
    voiceGrid_.layoutFor(voiceView_.getMaximumVisibleWidth());
    repaint();
}

void RecorderPage::paintOverChildren(juce::Graphics& g) {
    // setas de desfazer (curva para a esquerda) e refazer (espelhada)
    for (auto* b : {&undo_, &redo_}) {
        if (!b->isVisible())
            continue;
        const auto c = b->getBounds().toFloat().getCentre();
        juce::Path p;
        p.addCentredArc(c.x, c.y + 2.5f, 5.5f, 5.0f, 0.0f, -1.65f, 1.75f, true);
        const juce::Point<float> tip(c.x - 5.5f, c.y + 2.0f);
        p.startNewSubPath(tip.x - 3.2f, tip.y - 2.6f);
        p.lineTo(tip);
        p.lineTo(tip.x + 2.8f, tip.y - 3.0f);
        if (b == &redo_)
            p.applyTransform(juce::AffineTransform::scale(-1.0f, 1.0f, c.x, c.y));
        g.setColour(ui::kText.withMultipliedAlpha(b->isEnabled() ? 1.0f : 0.4f));
        g.strokePath(p, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (markTitle_.getBounds().isEmpty())
        return;
    g.setColour(ui::kText);
    g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    g.drawText("Marcadores", markTitle_.getX() - 92, markTitle_.getY(), 90, markTitle_.getHeight(),
               juce::Justification::centredLeft, false);
}

void RecorderPage::setStatus(const juce::String& text, bool warn) {
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, warn ? ui::kWarn : ui::kMuted);
}

void RecorderPage::refreshUi() {
    rebuildSideLists();
    if (layoutKey_ != static_cast<int>(mode_)) {
        layoutKey_ = static_cast<int>(mode_);
        resized();
    }
    const bool idle = mode_ == Mode::Idle;
    const bool has = rec_.frames() > 0;
    const bool sel = view_.hasSelection();
    const bool playing = s_.player().playing();
    record_.setButtonText(prerollWaiting_ ? txt("■ Cancelar") : mode_ == Mode::Recording ? txt("■ Parar gravação") : txt("● Gravar"));
    record_.setColour(juce::TextButton::buttonColourId, mode_ == Mode::Recording ? juce::Colour(0xffe0304a) : juce::Colour(0xffa8233a));
    record_.setEnabled(mode_ != Mode::Busy || prerollWaiting_);
    punchBtn_.setEnabled(idle && has);
    loopBtn_.setEnabled(mode_ != Mode::Busy);
    loopBtn_.setToggleState(loopOn_, juce::dontSendNotification);
    play_.setButtonText(playing ? txt("■ Parar") : txt("▶ Reproduzir"));
    more_.setEnabled(idle && has);
    compact_.setEnabled(true);
    play_.setEnabled(idle && has);
    source_.setEnabled(idle);
    undo_.setEnabled(idle && rec_.canUndo());
    redo_.setEnabled(idle && rec_.canRedo());
    cut_.setEnabled(idle && sel);
    copy_.setEnabled(idle && sel);
    paste_.setEnabled(idle && !clipboard_.empty());
    delete_.setEnabled(idle && sel);
    silence_.setEnabled(idle && sel);
    trim_.setEnabled(idle && sel);
    for (auto* b : {&fadeIn_, &fadeOut_, &gain_, &normalize_, &reverse_, &applyPreset_})
        b->setEnabled(idle && has);
    new_.setEnabled(idle);
    openAudio_.setEnabled(idle);
    openProject_.setEnabled(idle);
    save_.setEnabled(idle && has);
    saveAs_.setEnabled(idle && has);
    revert_.setEnabled(idle && projectFile_.existsAsFile() && rec_.modified());
    export_.setEnabled(idle && has);
    resolve_.setEnabled(idle && has);
    export_.setColour(juce::TextButton::buttonColourId, idle && has ? juce::Colour(ui::kAccent) : juce::Colour(ui::kButton));
    export_.setColour(juce::TextButton::textColourOffId, idle && has ? juce::Colour(ui::kOnAccent) : juce::Colour(ui::kText));
    labelsMenu_.setEnabled(idle && has);
    labelEdit_.setEnabled(labelList_.getSelectedRow() >= 0);
    labelRemove_.setEnabled(labelList_.getSelectedRow() >= 0);
    takeBack_.setEnabled(idle && takeList_.getSelectedRow() > 0);
    takeFwd_.setEnabled(idle && takeList_.getSelectedRow() >= 0 && takeList_.getSelectedRow() < rec_.takeCount() - 1);
    takeDelete_.setEnabled(idle && takeList_.getSelectedRow() >= 0);
    takeRetake_.setEnabled(idle && takeList_.getSelectedRow() >= 0);
    takeRename_.setEnabled(idle && takeList_.getSelectedRow() >= 0);

    file_.setEnabled(idle);
    const double sr = rec_.sampleRate();
    juce::String t;
    if (mode_ == Mode::Recording) {
        t = liveSummary();
        const double now = toPending() ? static_cast<double>(pending_.size()) / recordingRate_
                                       : static_cast<double>(rec_.frames() - takeStart_) / rec_.sampleRate();
        timeBig_.setText(WaveformView::formatTime(now), juce::dontSendNotification);
        timeBig_.setColour(juce::Label::textColourId, ui::kDanger);
    } else {
        if (!playing)
            timeBig_.setText(WaveformView::formatTime(static_cast<double>(view_.cursor()) / sr), juce::dontSendNotification);
        timeBig_.setColour(juce::Label::textColourId, ui::kText);
        if (sel)
            t << txt("Seleção ") << WaveformView::formatTime(static_cast<double>(view_.selStart()) / sr) << " a " << WaveformView::formatTime(static_cast<double>(view_.selEnd()) / sr)
              << " (" << secs(static_cast<double>(view_.selEnd() - view_.selStart()) / sr) << ")";
        t << (sel ? "   " : "") << "Total " << WaveformView::formatTime(rec_.seconds(), false) << "   " << juce::String(juce::roundToInt(sr)) << " Hz";
        if (projectFile_ != juce::File())
            t << "   " << projectFile_.getFileName();
    }
    info_.setText(t, juce::dontSendNotification);
    if (mode_ == Mode::Recording) {
        dirty_.setText(txt("● Gravando"), juce::dontSendNotification);
        dirty_.setColour(juce::Label::textColourId, ui::kDanger);
    } else if (has && (rec_.modified() || projectFile_ == juce::File())) {
        dirty_.setText(txt("● Sessão não salva"), juce::dontSendNotification);
        dirty_.setColour(juce::Label::textColourId, ui::kWarn);
    } else if (has) {
        dirty_.setText(txt("✓ Sessão salva"), juce::dontSendNotification);
        dirty_.setColour(juce::Label::textColourId, ui::kGood);
    } else {
        dirty_.setText({}, juce::dontSendNotification);
    }
}

void RecorderPage::commit(bool changed, const juce::String& message) {
    if (!changed) {
        setStatus(txt("Nada mudou (trecho vazio ou já estava assim)."));
        return;
    }
    view_.modelChanged();
    refreshUi();
    setStatus(message);
}

// ---- gravar ----------------------------------------------------------------------------------------------------
void RecorderPage::toggleRecord() {
    if (prerollWaiting_) {
        cancelPreroll();
        return;
    }
    if (mode_ == Mode::Recording)
        stopRecording();
    else if (mode_ == Mode::Idle) {
        // Já existe gravação (mesma taxa)? A nova voz entra no fim, como próximo take, sem perguntar nada.
        if (rec_.frames() > 0 && std::abs(rec_.sampleRate() - s_.engine().sampleRate()) < 0.5)
            startRecording();
        else
            withDiscardCheck([this] { startRecording(); });
    }
}

void RecorderPage::startRecording() {
    stopPlayback();
    if (!toPending())
        pending_.clear();
    auto& eng = s_.engine();
    const int src = source_.getSelectedId() == 1 ? AudioEngine::kRecOriginal : AudioEngine::kRecOutput;
    if (!eng.startLongRecording(src)) {
        setStatus(txt("O áudio não está passando. Confira o microfone em Configurações (ou a luz de estado no Painel)."), true);
        return;
    }
    recordingRate_ = eng.sampleRate();
    {
        const auto freeBytes = static_cast<std::uint64_t>(std::max<std::int64_t>(0, recoveryDir().getBytesFreeOnVolume()));
        if (vc::diskLevel(freeBytes) == vc::DiskLevel::Stop) {
            eng.stopLongRecording();
            setStatus(txt("Pouco espaço no disco: libere espaço antes de gravar."), true);
            return;
        }
    }
    diskShown_ = vc::DiskLevel::Ok;
    diskIn_ = 0.0;
    const bool appending = rec_.frames() > 0 && std::abs(rec_.sampleRate() - recordingRate_) < 0.5;
    if (!toPending() && !appending) {
        rec_.reset({}, recordingRate_);
        projectFile_ = juce::File();
    }
    takeStart_ = rec_.beginTake();
    outage_.reset();
    lost_ = 0;
    livePeak_ = 0.0f;
    silentSecs_ = 0.0;
    if (!punchActive_) { // regravando um trecho, a tela fica onde está
        view_.clearSelection();
        view_.setCursor(rec_.frames());
        view_.setFollowEnd(true);
    }
    view_.modelChanged();
    mode_ = Mode::Recording;
    if (!toPending())
        startRecovery();
    if (src == AudioEngine::kRecOutput && eng.muted())
        setStatus(txt("Atenção: o MUDO está ligado, a gravação sairá em silêncio. Gravando…"), true);
    else if (punchActive_)
        setStatus(txt("Regravando o trecho. Aperte Parar gravação ao terminar: o áudio antigo só é trocado depois que você confirmar."));
    else if (retakeIndex_ >= 0)
        setStatus(txt("Regravando a voz ") + juce::String(retakeIndex_ + 1) + txt(". Aperte Parar gravação ao terminar: a voz antiga só é trocada depois que você confirmar."));
    else
        setStatus(txt("Gravando… use as teclas ou os botões coloridos para marcar."));
    refreshUi();
}

void RecorderPage::drainRecording() {
    std::vector<float> tmp(16384);
    auto& buf = s_.engine().recordBuffer();
    livePeak_ *= 0.92f; // cai aos poucos: mostra o pico dos últimos instantes
    double sumSq = 0.0;
    std::size_t total = 0;
    for (;;) {
        const auto n = buf.read(tmp.data(), tmp.size(), &lost_);
        if (n == 0)
            break;
        for (std::size_t i = 0; i < n; ++i) {
            livePeak_ = std::max(livePeak_, std::abs(tmp[i]));
            sumSq += static_cast<double>(tmp[i]) * tmp[i];
        }
        total += n;
        if (toPending()) {
            pending_.insert(pending_.end(), tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(n));
            continue;
        }
        rec_.append(tmp.data(), static_cast<std::int64_t>(n));
        if (recoveryOut_)
            recoveryOut_->write(tmp.data(), n * sizeof(float));
    }
    if (total > 0)
        liveRms_ = static_cast<float>(std::sqrt(sumSq / static_cast<double>(total)));
    else
        liveRms_ *= 0.9f;
    if (recoveryOut_)
        recoveryOut_->flush();
}

juce::String RecorderPage::liveSummary() const {
    if (mode_ != Mode::Recording)
        return {};
    const double secsNow = toPending() ? static_cast<double>(pending_.size()) / recordingRate_
                                                : static_cast<double>(rec_.frames() - takeStart_) / rec_.sampleRate();
    juce::String t = (punchActive_ ? txt("● REGRAVANDO trecho") : retakeIndex_ >= 0 ? txt("● REGRAVANDO voz ") + juce::String(retakeIndex_ + 1) : txt("● GRAVANDO voz ") + juce::String(rec_.takeCount() + 1)) + "   " +
                     WaveformView::formatTime(secsNow, false);
    if (silentSecs_ > 2.0)
        t << txt("   Sem sinal: confira o microfone");
    else if (livePeak_ >= 0.98f)
        t << txt("   Sinal estourando: afaste o microfone");
    else
        t << txt("   Pico ") << juce::roundToInt(juce::Decibels::gainToDecibels(std::max(livePeak_, 1.0e-5f))) << txt(" dB, médio ")
          << juce::roundToInt(juce::Decibels::gainToDecibels(std::max(liveRms_, 1.0e-5f))) << " dB";
    return t;
}

void RecorderPage::checkDisk(bool) {
    const auto freeBytes = static_cast<std::uint64_t>(std::max<std::int64_t>(0, recoveryDir().getBytesFreeOnVolume()));
    const auto lvl = vc::diskLevel(freeBytes);
    const auto mins = vc::minutesOfRecordingLeft(freeBytes, recordingRate_);
    if (lvl == vc::DiskLevel::Stop) {
        stopRecording();
        setStatus(txt("O disco está quase cheio: a gravação parou e o que foi gravado está guardado. Libere espaço e salve a sessão."), true);
        showToast(txt("Disco quase cheio: gravação parada"), juce::Colour(0xffe53935));
        return;
    }
    if (lvl != vc::DiskLevel::Ok && lvl != diskShown_) {
        diskShown_ = lvl;
        const auto msg = txt("Pouco espaço no disco: cabem cerca de ") + juce::String(juce::roundToInt(static_cast<float>(mins))) + txt(" minutos de gravação.");
        setStatus(msg, true);
        showToast(msg, lvl == vc::DiskLevel::Critical ? juce::Colour(0xffe53935) : juce::Colour(0xfff9a825));
    }
}

void RecorderPage::stopRecording() {
    s_.engine().stopLongRecording();
    drainRecording();
    if (punchActive_) {
        finishPunch();
        return;
    }
    if (retakeIndex_ >= 0) {
        finishRetake();
        return;
    }
    const int takeIdx = rec_.endTake(takeStart_); // fecha a voz: vira o take número takeIdx+1
    recoveryOut_.reset(); // o arquivo de recuperação fica até o projeto ser salvo
    writeRecoveryMeta();
    mode_ = Mode::Idle;
    view_.setFollowEnd(false);
    view_.modelChanged();
    view_.zoomAll();
    view_.setCursor(0);
    juce::String msg = takeIdx >= 0 ? txt("Voz ") + juce::String(takeIdx + 1) + txt(" gravada. Total: ") + WaveformView::formatTime(rec_.seconds(), false) + txt(". Aperte Gravar para a próxima voz.")
                                    : txt("Nada foi gravado.");
    bool clipWarn = false;
    if (takeIdx >= 0) {
        const auto tk = rec_.takes();
        if (takeIdx < static_cast<int>(tk.size())) {
            const auto& t = tk[static_cast<std::size_t>(takeIdx)];
            const auto cs = vc::measureClipping(rec_.samples().data() + t.start, static_cast<std::size_t>(t.end - t.start));
            if (cs.events > 0) {
                clipWarn = true;
                msg << txt(" Atenção: a voz estourou ") << juce::String(static_cast<int>(cs.events)) << txt(" vez(es) no teto. Regrave mais longe do microfone ou com menos ganho.");
            }
        }
    }
    if (lost_ > 0)
        msg << txt(" Atenção: o computador travou por instantes e ") << secs(static_cast<double>(lost_) / recordingRate_)
            << txt(" de áudio foram perdidos.");
    setStatus(msg, lost_ > 0 || clipWarn);
    refreshUi();
    if (takeIdx >= 0)
        takeList_.selectRow(takeIdx, false, true);
}

void RecorderPage::timerCallback() {
    if (prerollWaiting_ && !s_.player().playing()) { // acabou de tocar o que vem antes: começa a gravar
        prerollWaiting_ = false;
        mode_ = Mode::Idle;
        beginPunchRecording();
    }
    if (seenApplied_ != s_.appliedCounter()) {
        seenApplied_ = s_.appliedCounter();
        voiceGrid_.setCurrent(s_.currentId());
    }
    if (mode_ == Mode::Recording) {
        drainRecording();
        if (std::abs(s_.engine().sampleRate() - recordingRate_) > 0.5) {
            stopRecording();
            setStatus(txt("O dispositivo mudou de taxa de amostragem: a gravação foi interrompida (o que já foi gravado está salvo na aba)."), true);
            return;
        }
        if (rec_.seconds() >= kMaxSeconds || static_cast<double>(pending_.size()) / recordingRate_ >= kMaxSeconds) {
            stopRecording();
            setStatus(txt("Limite de 2 horas atingido: a gravação parou. Salve a sessão e grave de novo se precisar de mais."), true);
            return;
        }
        if (outage_.update(s_.engine().running(), 1.0 / 30.0)) {
            stopRecording();
            setStatus(txt("O áudio do Sucuzinho caiu (microfone ou cabo desconectado?): a gravação parou. O que já foi gravado está guardado na aba Takes."), true);
            showToast(txt("Áudio caiu: gravação parada"), juce::Colour(0xffe53935));
            return;
        }
        silentSecs_ = livePeak_ < 0.003f ? silentSecs_ + 1.0 / 30.0 : 0.0;
        diskIn_ -= 1.0 / 30.0;
        if (diskIn_ <= 0.0) {
            diskIn_ = 5.0;
            checkDisk(false);
        }
        if (mode_ != Mode::Recording)
            return;
        view_.modelChanged();
        refreshUi();
        repaint(meterArea_.expanded(4));
    }
    if (toastLeft_ > 0.0) {
        toastLeft_ -= 1.0 / 30.0;
        if (toastLeft_ <= 0.0)
            toast_.setVisible(false);
    }
    const bool playing = s_.player().playing();
    if (playing) {
        const auto f = playStart_ + static_cast<std::int64_t>(s_.player().progress() * static_cast<double>(playLen_));
        view_.setPlayhead(f);
        timeBig_.setText(WaveformView::formatTime(static_cast<double>(f) / rec_.sampleRate()), juce::dontSendNotification);
        if (!view_.hasSelection())
            view_.scrollToFrame(f);
    } else if (wasPlaying_) {
        view_.setPlayhead(-1);
        refreshUi();
    }
    wasPlaying_ = playing;
}

// ---- tocar -----------------------------------------------------------------------------------------------------
void RecorderPage::togglePlay() {
    if (mode_ != Mode::Idle)
        return;
    if (s_.player().playing()) {
        stopPlayback();
        return;
    }
    startPlayback();
}

void RecorderPage::startPlayback() {
    if (mode_ != Mode::Idle || rec_.frames() == 0)
        return;
    std::int64_t a = view_.cursor(), b = rec_.frames();
    if (view_.hasSelection()) {
        a = view_.selStart();
        b = view_.selEnd();
    } else if (a >= b - 1 || loopOn_) {
        a = 0; // repetindo sem seleção, toca a gravação toda
    }
    const auto n = static_cast<int>(b - a);
    juce::AudioBuffer<float> buf(1, n);
    std::memcpy(buf.getWritePointer(0), rec_.samples().data() + a, sizeof(float) * static_cast<std::size_t>(n));
    const auto err = s_.player().playBuffer(buf, rec_.sampleRate(), loopOn_);
    if (err.isNotEmpty()) {
        setStatus(err, true);
        return;
    }
    loopPlaying_ = loopOn_;
    playStart_ = a;
    playLen_ = n;
    wasPlaying_ = true;
    setStatus(loopOn_ ? txt("Repetindo no fone de teste. Espaço ou Esc param.") : txt("Reproduzindo no fone de teste, nunca no cabo virtual."));
    refreshUi();
}

void RecorderPage::stopPlayback() {
    if (s_.player().playing())
        s_.player().stop();
    view_.setPlayhead(-1);
    wasPlaying_ = false;
    loopPlaying_ = false;
    refreshUi();
}

// ---- edição ----------------------------------------------------------------------------------------------------
bool RecorderPage::needSelection() {
    if (view_.hasSelection())
        return true;
    setStatus(txt("Primeiro selecione um trecho: arraste sobre a onda (ou duplo clique para selecionar tudo)."), true);
    return false;
}

std::pair<std::int64_t, std::int64_t> RecorderPage::rangeOrAll() const {
    return view_.hasSelection() ? std::pair{view_.selStart(), view_.selEnd()} : std::pair<std::int64_t, std::int64_t>{0, rec_.frames()};
}

void RecorderPage::doCut() {
    if (!needSelection())
        return;
    const auto a = view_.selStart(), b = view_.selEnd();
    clipboard_ = rec_.copyRange(a, b);
    const bool ok = rec_.deleteRange(a, b);
    view_.clearSelection();
    view_.setCursor(a);
    commit(ok, txt("Cortado: ") + secs(static_cast<double>(b - a) / rec_.sampleRate()) + txt(" (use Colar para inserir em outro ponto)."));
}

void RecorderPage::doCopy() {
    if (!needSelection())
        return;
    clipboard_ = rec_.copyRange(view_.selStart(), view_.selEnd());
    refreshUi();
    setStatus(txt("Copiado: ") + secs(static_cast<double>(clipboard_.size()) / rec_.sampleRate()) + ".");
}

void RecorderPage::doPaste() {
    if (clipboard_.empty())
        return;
    const auto at = view_.hasSelection() ? view_.selStart() : view_.cursor();
    bool ok;
    if (view_.hasSelection())
        ok = rec_.replaceRange(view_.selStart(), view_.selEnd(), clipboard_);
    else
        ok = rec_.paste(at, clipboard_);
    view_.setSelection(at, at + static_cast<std::int64_t>(clipboard_.size()));
    commit(ok, txt("Colado."));
}

void RecorderPage::doDelete() {
    if (!needSelection())
        return;
    const auto a = view_.selStart(), b = view_.selEnd();
    const bool ok = rec_.deleteRange(a, b);
    view_.clearSelection();
    view_.setCursor(a);
    commit(ok, txt("Apagado: ") + secs(static_cast<double>(b - a) / rec_.sampleRate()) + txt(" (o resto se juntou; Ctrl+Z desfaz)."));
}

void RecorderPage::doSilence() {
    if (!needSelection())
        return;
    commit(rec_.silenceRange(view_.selStart(), view_.selEnd()), txt("Trecho silenciado."));
}

void RecorderPage::doTrim() {
    if (!needSelection())
        return;
    const bool ok = rec_.trimTo(view_.selStart(), view_.selEnd());
    view_.clearSelection();
    view_.setCursor(0);
    commit(ok, txt("Ficou só o trecho selecionado."));
    view_.zoomAll();
}

void RecorderPage::doFade(bool in) {
    const auto [a, b] = rangeOrAll();
    commit(in ? rec_.fadeIn(a, b) : rec_.fadeOut(a, b), in ? "Fade in aplicado." : "Fade out aplicado.");
}

void RecorderPage::doGain() {
    const auto [a, b] = rangeOrAll();
    ui::askText(this, txt("Ganho"), txt("Quantos dB somar? Para tirar, use o sinal de menos. Ex.: 6 ou -3,5. Vale para a seleção ou, sem seleção, para a gravação toda."),
                "3", [this, a, b](juce::String v) {
                    const auto db = v.replaceCharacter(',', '.').getFloatValue();
                    if (!(std::abs(db) <= 48.0f)) {
                        setStatus(txt("Use um valor entre -48 e 48 dB."), true);
                        return;
                    }
                    commit(rec_.amplify(a, b, db), txt("Ganho aplicado: ") + juce::String(db, 1) + " dB. (Acima de 0 dBFS o arquivo exportado corta o excesso.)");
                });
}

void RecorderPage::doNormalize() {
    const auto [a, b] = rangeOrAll();
    commit(rec_.normalize(a, b, -1.0f), txt("Normalizado: o pico agora fica em -1 dBFS."));
}

void RecorderPage::doReverse() {
    const auto [a, b] = rangeOrAll();
    commit(rec_.reverse(a, b), txt("Trecho invertido."));
}

void RecorderPage::doApplyPreset() {
    const auto* cur = s_.current();
    if (!cur) {
        ui::showMessage(txt("Aplicar preset"), txt("Nenhum preset ativo. Escolha um na Biblioteca primeiro."), true);
        return;
    }
    stopPlayback();
    const auto [a, b] = rangeOrAll();
    const bool atEnd = b >= rec_.frames();
    auto in = std::make_shared<juce::AudioBuffer<float>>(1, static_cast<int>(b - a));
    std::memcpy(in->getWritePointer(0), rec_.samples().data() + a, sizeof(float) * static_cast<std::size_t>(b - a));
    auto preset = std::make_shared<vc::Preset>(cur->preset);
    const double sr = rec_.sampleRate();
    mode_ = Mode::Busy;
    setStatus(txt("Aplicando \"") + AppState::fromUtf8(preset->name) + txt("\"… (pode levar alguns segundos)"));
    refreshUi();
    juce::WeakReference<RecorderPage> weak(this);
    juce::Thread::launch([weak, in, preset, sr, a, b, atEnd] {
        auto out = std::make_shared<juce::AudioBuffer<float>>(AppState::renderWithPreset(*preset, *in, sr));
        juce::MessageManager::callAsync([weak, out, a, b, atEnd] {
            if (auto* self = weak.get())
                self->finishApply(a, b, atEnd, std::move(*out));
        });
    });
}

void RecorderPage::finishApply(std::int64_t a, std::int64_t b, bool atEnd, juce::AudioBuffer<float> out) {
    mode_ = Mode::Idle;
    auto n = static_cast<std::size_t>(out.getNumSamples());
    if (!atEnd)
        n = static_cast<std::size_t>(b - a); // no meio da gravação a duração é mantida (a cauda do eco não invade o resto)
    std::vector<float> v(n, 0.0f);
    std::memcpy(v.data(), out.getReadPointer(0), sizeof(float) * std::min<std::size_t>(n, static_cast<std::size_t>(out.getNumSamples())));
    const auto len = static_cast<std::int64_t>(v.size());
    const bool ok = rec_.replaceRange(a, b, std::move(v));
    view_.setSelection(a, a + len);
    commit(ok, txt("Preset aplicado ao trecho. Ctrl+Z desfaz."));
}

void RecorderPage::doUndo() {
    if (mode_ != Mode::Idle)
        return;
    const bool ok = rec_.undo();
    commit(ok, "Desfeito.");
}

void RecorderPage::doRedo() {
    if (mode_ != Mode::Idle)
        return;
    const bool ok = rec_.redo();
    commit(ok, "Refeito.");
}

// ---- marcadores ------------------------------------------------------------------------------------------------
void RecorderPage::showToast(const juce::String& text, juce::Colour c) {
    toastText_ = text;
    toast_.setText(text, juce::dontSendNotification);
    toast_.setColour(juce::Label::outlineColourId, c);
    toast_.setVisible(true);
    toast_.toFront(false);
    toastLeft_ = 3.0;
}

bool RecorderPage::markerFromHotkey(int category, const juce::String& comboText) {
    if (mode_ != Mode::Recording)
        return false; // fora da gravação o atalho global não faz nada, para não atrapalhar outros programas
    return addMarker(category, comboText);
}

bool RecorderPage::addMarker(int category, const juce::String& via) {
    if (mode_ == Mode::Busy)
        return false;
    // O marcador fica sempre no INÍCIO da voz (take): gravando, no início do take atual; parado, no início do take
    // que contém o cursor. Com seleção, marca o trecho selecionado; sem takes, vale o ponto do cursor.
    std::int64_t pos;
    if (mode_ == Mode::Recording && punchActive_) {
        pos = rec_.takeStartAt(punchA_);
        if (pos < 0)
            pos = punchA_;
    } else if (mode_ == Mode::Recording && retakeIndex_ >= 0) {
        const auto tk = rec_.takes();
        pos = retakeIndex_ < static_cast<int>(tk.size()) ? tk[static_cast<std::size_t>(retakeIndex_)].start : 0;
    } else if (mode_ == Mode::Recording) {
        drainRecording();
        pos = takeStart_;
    } else if (view_.hasSelection()) {
        // Com seleção, o marcador vai para o início da voz onde a seleção começa: nunca uma região solta.
        pos = rec_.takeStartAt(view_.selStart());
    } else {
        pos = rec_.takeStartAt(view_.cursor());
        if (pos < 0)
            pos = view_.cursor();
    }
    // Uma voz tem um marcador só, no começo dela: escolher outra categoria troca a que já existe (e mantém o texto).
    int existing = -1;
    if (pos >= 0)
        for (std::size_t i = 0; i < rec_.labels().size(); ++i) {
            const auto& l = rec_.labels()[i];
            if (!l.take && l.start == pos && l.end == pos) {
                if (l.category == category) {
                    setStatus(txt("Esta voz já tem o marcador \"") + vc::markerCategory(category).name + txt("\"."));
                    showToast(txt("Esta voz já tem o marcador ") + juce::String::fromUTF8(vc::markerShortName(category)), juce::Colour(0xfff9a825));
                    return false;
                }
                existing = static_cast<int>(i);
                break;
            }
        }
    int idx;
    if (existing >= 0) {
        auto l = rec_.labels()[static_cast<std::size_t>(existing)];
        l.category = category;
        rec_.updateLabel(existing, l);
        idx = existing;
        for (std::size_t i = 0; i < rec_.labels().size(); ++i) // updateLabel reordena
            if (!rec_.labels()[i].take && rec_.labels()[i].start == pos && rec_.labels()[i].end == pos)
                idx = static_cast<int>(i);
    } else if (pos >= 0)
        idx = rec_.addLabel(pos, pos, category);
    else
        idx = rec_.addLabel(view_.selStart(), view_.selEnd(), category);
    if (mode_ == Mode::Recording && !toPending())
        writeRecoveryMeta();
    view_.setSelectedLabel(idx);
    refreshUi();
    selectLabel(idx);
    view_.repaint();
    setStatus(juce::String("Marcador \"") + vc::markerCategory(category).name + txt("\" adicionado no início da voz. Duplo clique nele para escrever um texto."));
    {   // confirmação na hora, sem tirar o foco do jogo; a posição vem das amostras gravadas, não do relógio da tela
        const auto at = idx >= 0 ? rec_.labels()[static_cast<std::size_t>(idx)].start : std::int64_t{0};
        showToast(txt("Marcador adicionado   ") + WaveformView::formatTime(static_cast<double>(at) / rec_.sampleRate()) + "   " +
                      juce::String::fromUTF8(vc::markerShortName(category)) + (via.isNotEmpty() ? "   " + via : juce::String()),
                  catColour(category));
    }
    return true;
}

int RecorderPage::selectedLabelIndex() const {
    const int row = labelList_.getSelectedRow();
    return row >= 0 && row < static_cast<int>(markerRows_.size()) ? markerRows_[static_cast<std::size_t>(row)] : -1;
}

void RecorderPage::selectLabel(int labelIndex) {
    const auto it = std::find(markerRows_.begin(), markerRows_.end(), labelIndex);
    if (it == markerRows_.end())
        return;
    labelList_.selectRow(static_cast<int>(it - markerRows_.begin()), false, true);
}

void RecorderPage::pickLabel(int index) {
    if (index < 0 || index >= static_cast<int>(rec_.labels().size()))
        return;
    const auto l = rec_.labels()[static_cast<std::size_t>(index)];
    view_.setSelectedLabel(index);
    if (l.end > l.start)
        view_.setSelection(l.start, l.end);
    else {
        view_.clearSelection();
        view_.setCursor(l.start);
    }
    view_.scrollToFrame(l.start);
    labelEdit_.setEnabled(true);
    labelRemove_.setEnabled(true);
}

void RecorderPage::removeSelectedLabel() {
    int i = selectedLabelIndex();
    if (i < 0)
        i = view_.selectedLabel();
    if (i < 0 || mode_ == Mode::Busy)
        return;
    if (rec_.removeLabel(i)) {
        view_.setSelectedLabel(-1);
        view_.modelChanged();
        refreshUi();
        setStatus(txt("Marcador removido. Ctrl+Z desfaz."));
    }
}

// ---- takes e vozes ---------------------------------------------------------------------------------------------
int RecorderPage::selectedTake() const { return takeList_.getSelectedRow(); }

void RecorderPage::pickTake(int takeIndex) {
    const auto tk = rec_.takes();
    if (takeIndex < 0 || takeIndex >= static_cast<int>(tk.size()) || mode_ != Mode::Idle)
        return;
    const auto& t = tk[static_cast<std::size_t>(takeIndex)];
    view_.setSelection(t.start, t.end);
    if (!voiceClickSync_)
        view_.scrollToFrame(t.start);
    refreshUi();
}

void RecorderPage::moveSelectedTake(int delta) {
    const int from = selectedTake();
    if (mode_ != Mode::Idle || from < 0)
        return;
    const int to = from + delta;
    if (to < 0 || to >= rec_.takeCount()) {
        setStatus(txt(delta < 0 ? "Esta voz já é a primeira." : "Esta voz já é a última."));
        return;
    }
    stopPlayback();
    if (rec_.moveTake(from, to)) {
        view_.modelChanged();
        refreshUi();
        takeList_.selectRow(to, false, true);
        setStatus(txt("Voz movida para a posição ") + juce::String(to + 1) + txt(". Os números foram refeitos sozinhos. Ctrl+Z desfaz."));
    }
}

void RecorderPage::deleteSelectedTake() {
    const int i = selectedTake();
    const auto tk = rec_.takes();
    if (mode_ != Mode::Idle || i < 0 || i >= static_cast<int>(tk.size()))
        return;
    stopPlayback();
    const auto& t = tk[static_cast<std::size_t>(i)];
    if (rec_.deleteRange(t.start, t.end)) {
        view_.clearSelection();
        view_.setCursor(std::min(t.start, rec_.frames()));
        view_.modelChanged();
        refreshUi();
        setStatus(txt("Voz apagada. As seguintes foram renumeradas. Ctrl+Z desfaz."));
    }
}

void RecorderPage::refreshVoices() {
    // combo de pastas: Todas, Favoritas e cada pasta da biblioteca (subpastas com " › ")
    {
        const auto keep = voiceFolderFilter_;
        voiceFolders_.clear();
        voiceFolder_.clear(juce::dontSendNotification);
        voiceFolders_.push_back("");
        voiceFolder_.addItem(txt("Todas as vozes"), 10);
        voiceFolders_.push_back("*");
        voiceFolder_.addItem(txt("★ Favoritas"), 11);
        for (const auto& f : s_.lib().folders()) {
            auto shown = AppState::fromUtf8(f).replace("/", juce::String::fromUTF8(" › "));
            voiceFolders_.push_back(f);
            voiceFolder_.addItem(shown, 10 + static_cast<int>(voiceFolders_.size()) - 1);
        }
        int sel = 10;
        for (std::size_t i = 0; i < voiceFolders_.size(); ++i)
            if (voiceFolders_[i] == keep)
                sel = 10 + static_cast<int>(i);
        voiceFolder_.setSelectedId(sel, juce::dontSendNotification);
        voiceFolderFilter_ = voiceFolders_[static_cast<std::size_t>(sel - 10)];
    }
    const auto q = voiceSearch_.getText().trim().toLowerCase();
    std::vector<const vc::PresetEntry*> rows;
    for (const auto& e : s_.lib().presets()) {
        const auto name = AppState::fromUtf8(e.preset.name), cat = AppState::fromUtf8(e.preset.category);
        const auto& f = voiceFolderFilter_;
        const bool inFolder = f.empty() || (f == "*" ? e.preset.favorite : (e.folder == f || e.folder.rfind(f + "/", 0) == 0));
        if (inFolder && (q.isEmpty() || name.toLowerCase().contains(q) || cat.toLowerCase().contains(q)))
            rows.push_back(&e);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const vc::PresetEntry* a, const vc::PresetEntry* b) { return a->preset.favorite && !b->preset.favorite; });
    std::vector<VoiceGrid::Tile> tiles;
    for (const auto* e : rows)
        tiles.push_back({e->preset.id, e->preset.name, e->preset.icon, e->preset.favorite});
    voiceGrid_.setTiles(std::move(tiles));
    voiceGrid_.setCurrent(s_.currentId());
    voiceGrid_.layoutFor(voiceView_.getMaximumVisibleWidth());
}

void RecorderPage::newVoiceFolder() {
    ui::askText(this, txt("Nova pasta de vozes"), txt("Nome da pasta. Ex.: o nome do projeto ou da série que você vai narrar."), "", [this](juce::String name) {
        name = name.trim();
        const auto st = s_.lib().createFolder(AppState::toUtf8(name));
        if (!st) {
            setStatus(AppState::fromUtf8(st.message), true);
            return;
        }
        voiceFolderFilter_ = AppState::toUtf8(name);
        refreshVoices();
        setStatus(txt("Pasta \"") + name + txt("\" criada. Escolha uma voz, ajuste e use Salvar aqui para guardar cada personagem nela."));
    });
}

// Guarda a voz ativa (com os ajustes de agora) como um preset novo na pasta escolhida. A imagem da voz base vem junto.
void RecorderPage::saveVoiceHere() {
    const auto& f = voiceFolderFilter_;
    if (f.empty() || f == "*") {
        setStatus(txt("Escolha uma pasta primeiro (ou crie uma com + Pasta). Aí a voz ativa é guardada nela."), true);
        return;
    }
    const auto* cur = s_.current();
    ui::askText(this, txt("Salvar voz na pasta"), txt("Nome da nova voz (ex.: o nome do personagem). Ela guarda os ajustes que estão ativos agora."),
                cur ? AppState::fromUtf8(cur->preset.name) : juce::String(), [this, f](juce::String name) {
                    const auto st = s_.saveAsNew(name, f);
                    if (!st) {
                        setStatus(AppState::fromUtf8(st.message), true);
                        return;
                    }
                    refreshVoices();
                    voiceGrid_.select(s_.currentId());
                    setStatus(txt("Voz \"") + name.trim() + txt("\" guardada na pasta. Clique com o botão direito nela e cole uma imagem para achar fácil."));
                });
}

void RecorderPage::pasteVoiceImage(const std::string& id) {
    const auto img = clipboardimage::read();
    if (!img.isValid()) {
        setStatus(txt("Não há imagem copiada. Copie uma imagem (PNG ou JPEG) e aperte Ctrl+V com a voz escolhida."), true);
        return;
    }
    const auto tmp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("sucuzinho-voz-colada.png");
    std::string ref;
    vc::Status st = clipboardimage::saveSquarePng(img, tmp) ? s_.lib().importIcon(AppState::toPath(tmp), &ref) : vc::Status::fail("Não foi possível preparar a imagem.");
    tmp.deleteFile();
    if (st)
        st = s_.setIcon(id, ref);
    refreshVoices();
    setStatus(st ? txt("Imagem colada na voz.") : AppState::fromUtf8(st.message), !st);
}

void RecorderPage::voiceMenu(const std::string& id, juce::Point<int> screenPos) {
    const auto* e = s_.lib().find(id);
    if (!e)
        return;
    const bool fav = e->preset.favorite, factory = e->preset.factory;
    juce::PopupMenu m, move;
    m.addItem(1, txt("Usar esta voz"));
    m.addItem(2, txt("Colar imagem     Ctrl+V"), clipboardimage::available());
    m.addItem(3, txt("Escolher imagem…"));
    m.addItem(4, fav ? txt("Tirar dos favoritos") : txt("Marcar como favorita"));
    m.addItem(5, txt("Renomear…"), !factory);
    m.addItem(6, txt("Duplicar"));
    const auto& folders = s_.lib().folders();
    for (std::size_t i = 0; i < folders.size(); ++i)
        move.addItem(static_cast<int>(100 + i), AppState::fromUtf8(folders[i]).replace("/", juce::String::fromUTF8(" › ")), true, folders[i] == e->folder);
    m.addSubMenu(txt("Mover para a pasta"), move);
    m.addSeparator();
    m.addItem(7, txt("Mover para a lixeira"), !factory);
    juce::WeakReference<RecorderPage> weak(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({screenPos.x, screenPos.y, 1, 1}), [weak, id, fav, folders](int r) {
        auto* self = weak.get();
        if (!self || r == 0)
            return;
        auto& lib = self->s_.lib();
        if (r == 1) {
            self->voiceGrid_.onPick(id);
        } else if (r == 2) {
            self->pasteVoiceImage(id);
        } else if (r == 3) {
            self->chooser_ = std::make_unique<juce::FileChooser>(txt("Escolha uma imagem"), juce::File(), "*.png;*.jpg;*.jpeg");
            self->chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [weak, id](const juce::FileChooser& fc) {
                auto* s = weak.get();
                if (!s || fc.getResult() == juce::File())
                    return;
                std::string ref;
                auto st = s->s_.lib().importIcon(AppState::toPath(fc.getResult()), &ref);
                if (st)
                    st = s->s_.setIcon(id, ref);
                s->refreshVoices();
                s->setStatus(st ? txt("Imagem definida.") : AppState::fromUtf8(st.message), !st);
            });
        } else if (r == 4) {
            lib.setFavorite(id, !fav);
            self->refreshVoices();
        } else if (r == 5) {
            const auto* cur = lib.find(id);
            ui::askText(self, txt("Renomear voz"), txt("Novo nome:"), cur ? AppState::fromUtf8(cur->preset.name) : juce::String(), [weak, id](juce::String n) {
                if (auto* s = weak.get()) {
                    const auto st = s->s_.lib().renamePreset(id, AppState::toUtf8(n.trim()));
                    s->refreshVoices();
                    if (!st)
                        s->setStatus(AppState::fromUtf8(st.message), true);
                }
            });
        } else if (r == 6) {
            lib.duplicate(id);
            self->refreshVoices();
        } else if (r == 7) {
            lib.deletePreset(id);
            self->refreshVoices();
            self->setStatus(txt("Voz movida para a lixeira da biblioteca."));
        } else if (r >= 100 && r - 100 < static_cast<int>(folders.size())) {
            const auto st = lib.movePreset(id, folders[static_cast<std::size_t>(r - 100)]);
            self->refreshVoices();
            self->setStatus(st ? txt("Voz movida.") : AppState::fromUtf8(st.message), !st);
        }
    });
}

void RecorderPage::loadDemoForSelfTest() {
    const double sr = 48000.0;
    std::vector<float> all;
    std::vector<vc::Label> labels;
    const auto addTake = [&](float amp, float freq, double seconds) {
        const auto a = static_cast<std::int64_t>(all.size());
        const auto n = static_cast<std::size_t>(seconds * sr);
        for (std::size_t i = 0; i < n; ++i)
            all.push_back(std::clamp(amp * std::sin(static_cast<float>(i) * freq), -1.0f, 1.0f));
        vc::Label t;
        t.start = a;
        t.end = static_cast<std::int64_t>(all.size());
        t.take = true;
        t.text = std::to_string(labels.size() + 1);
        t.id = static_cast<int>(labels.size()) + 1;
        labels.push_back(t);
    };
    addTake(0.4f, 0.05f, 4.0);  // normal
    addTake(2.5f, 0.07f, 3.0);  // estourada: o tom passa do teto e é cortado em 1,0
    addTake(0.02f, 0.04f, 5.0); // baixa
    rec_.reset(std::move(all), sr, std::move(labels));
    refreshUi();
    view_.zoomAll();
}

vc::ClipStats RecorderPage::takeClipStats(int row) const {
    if (!clipCache_.valid) {
        clipCache_.stats.clear();
        for (const auto& t : rec_.takes()) {
            const auto a = static_cast<std::size_t>(std::clamp<std::int64_t>(t.start, 0, rec_.frames()));
            const auto b = static_cast<std::size_t>(std::clamp<std::int64_t>(t.end, 0, rec_.frames()));
            clipCache_.stats.push_back(b > a ? vc::measureClipping(rec_.samples().data() + a, b - a) : vc::ClipStats{});
        }
        clipCache_.valid = true;
    }
    return row >= 0 && row < static_cast<int>(clipCache_.stats.size()) ? clipCache_.stats[static_cast<std::size_t>(row)] : vc::ClipStats{};
}

void RecorderPage::rebuildSideLists() {
    clipCache_.valid = false;
    markerRows_.clear();
    for (int i = 0; i < static_cast<int>(rec_.labels().size()); ++i)
        if (!rec_.labels()[static_cast<std::size_t>(i)].take)
            markerRows_.push_back(i);
    labelList_.updateContent();
    takeList_.updateContent();
    labelList_.repaint();
    takeList_.repaint();
}

void RecorderPage::setSideTab(int tab) {
    sideTab_ = tab;
    takeList_.setVisible(tab == 0);
    takeBack_.setVisible(tab == 0);
    takeFwd_.setVisible(tab == 0);
    takeDelete_.setVisible(tab == 0);
    takeRetake_.setVisible(tab == 0);
    takeRename_.setVisible(tab == 0);
    labelList_.setVisible(tab == 1);
    labelEdit_.setVisible(tab == 1);
    labelRemove_.setVisible(tab == 1);
    voiceView_.setVisible(tab == 2);
    voiceFolder_.setVisible(tab == 2);
    voiceNewFolder_.setVisible(tab == 2);
    voiceSaveHere_.setVisible(tab == 2);
    voiceSearch_.setVisible(tab == 2);
    for (int i = 0; i < 3; ++i) {
        auto* b = i == 0 ? &tabTakes_ : i == 1 ? &tabMarks_ : &tabVoices_;
        b->setColour(juce::TextButton::buttonColourId, i == tab ? juce::Colour(ui::kAccent) : juce::Colour(ui::kCard));
        b->setColour(juce::TextButton::textColourOffId, i == tab ? ui::kOnAccent : ui::kText);
    }
    if (tab == 2)
        refreshVoices();
    resized();
}

void RecorderPage::editLabel(int index) {
    if (index < 0 || index >= static_cast<int>(rec_.labels().size()) || mode_ != Mode::Idle)
        return;
    const auto l = rec_.labels()[static_cast<std::size_t>(index)];
    const double sr = rec_.sampleRate();
    auto* w = new juce::AlertWindow(txt("Editar marcador"), txt("Início e fim em segundos ou em m:ss.mmm. Valores iguais fazem um marcador de ponto."),
                                    juce::MessageBoxIconType::NoIcon, this);
    juce::StringArray names;
    for (int c = 0; c < vc::kMarkerCategoryCount; ++c)
        names.add(vc::markerCategory(c).name);
    w->addComboBox("cat", names, "Categoria");
    w->getComboBoxComponent("cat")->setSelectedItemIndex(l.category, juce::dontSendNotification);
    w->addTextEditor("text", juce::String::fromUTF8(l.text.c_str()), "Texto");
    w->addTextEditor("start", WaveformView::formatTime(static_cast<double>(l.start) / sr), txt("Início"));
    w->addTextEditor("end", WaveformView::formatTime(static_cast<double>(l.end) / sr), "Fim");
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::WeakReference<RecorderPage> weak(this);
    ui::focusFirstField(w);
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create([weak, w, index](int result) {
                           auto* self = weak.get();
                           if (result != 1 || !self)
                               return;
                           bool ok1 = false, ok2 = false;
                           const double t0 = parseTime(w->getTextEditorContents("start"), ok1);
                           const double t1 = parseTime(w->getTextEditorContents("end"), ok2);
                           if (!ok1 || !ok2) {
                               self->setStatus(txt("Tempo inválido: use segundos (12,5) ou minutos:segundos (1:05.250)."), true);
                               return;
                           }
                           vc::Label n;
                           n.start = static_cast<std::int64_t>(std::llround(t0 * self->rec_.sampleRate()));
                           n.end = static_cast<std::int64_t>(std::llround(t1 * self->rec_.sampleRate()));
                           n.category = w->getComboBoxComponent("cat")->getSelectedItemIndex();
                           n.text = w->getTextEditorContents("text").trim().toStdString();
                           if (self->rec_.updateLabel(index, n)) {
                               self->view_.modelChanged();
                               self->refreshUi();
                               self->setStatus(txt("Marcador atualizado."));
                           }
                       }),
                       true);
}

int RecorderPage::rightClickAction() const {
    return std::clamp(s_.engine().settings().getIntValue("recorder.rightClick", 0), 0, 3);
}

void RecorderPage::setRightClickAction(int a) {
    s_.engine().settings().setValue("recorder.rightClick", a);
    s_.engine().settings().saveIfNeeded();
}

// Botão direito na onda. O padrão apaga a voz clicada na hora (Ctrl+Z desfaz); dá para trocar em Mais ▸ Botão direito.
// Alças da voz (fade in/out e volume). O efeito é gravado no áudio ao soltar e entra no desfazer. Se o último passo ainda
// é a mesma alça da mesma voz, ele é desfeito antes: mexer de novo na alça REFAZ o ajuste em vez de somar por cima.
void RecorderPage::applyHandle(HandleKind k, int takeIndex, double value) {
    if (mode_ != Mode::Idle)
        return;
    auto tk = rec_.takes();
    if (takeIndex < 0 || takeIndex >= static_cast<int>(tk.size()))
        return;
    stopPlayback();
    const int id = tk[static_cast<std::size_t>(takeIndex)].id;
    if (lastHandle_.kind == k && lastHandle_.takeId == id && lastHandle_.pos == rec_.historyPosition() && rec_.canUndo()) {
        rec_.undo();
        tk = rec_.takes();
    }
    lastHandle_ = {};
    const auto& t = tk[static_cast<std::size_t>(takeIndex)];
    bool ok = false;
    juce::String msg;
    if (k == HandleKind::FadeIn) {
        const auto len = static_cast<std::int64_t>(value);
        ok = len > 0 && rec_.fadeIn(t.start, t.start + len);
        msg = txt("Fade in da voz aplicado. Arraste a alça de novo para refazer; Ctrl+Z desfaz.");
    } else if (k == HandleKind::FadeOut) {
        const auto len = static_cast<std::int64_t>(value);
        ok = len > 0 && rec_.fadeOut(t.end - len, t.end);
        msg = txt("Fade out da voz aplicado. Arraste a alça de novo para refazer; Ctrl+Z desfaz.");
    } else {
        ok = std::abs(value) >= 0.05 && rec_.amplify(t.start, t.end, static_cast<float>(value));
        msg = txt("Volume da voz: ") + juce::String(value, 1) + txt(" dB. Arraste a linha de novo para refazer; Ctrl+Z desfaz.");
    }
    if (ok)
        lastHandle_ = {k, id, rec_.historyPosition()};
    view_.modelChanged(true);
    view_.setHandleValue(id, k, value);
    refreshUi();
    setStatus(ok ? msg : txt("Alça de volta ao zero: nada aplicado nesta voz."));
}

void RecorderPage::waveRightClick(std::int64_t frame, juce::Point<int> screenPos) {
    if (mode_ != Mode::Idle)
        return;
    int idx = -1, n = 0;
    for (const auto& t : rec_.takes()) {
        if (frame >= t.start && frame < t.end)
            idx = n;
        ++n;
    }
    const int action = rightClickAction();
    if (idx < 0 || action == 3)
        return;
    voiceClickSync_ = true;
    takeList_.selectRow(idx, false, true);
    voiceClickSync_ = false;
    if (action == 2)
        return;
    if (action == 0) {
        deleteSelectedTake();
        return;
    }
    juce::PopupMenu m;
    m.addItem(1, txt("Apagar esta voz"));
    m.addItem(2, txt("Dividir aqui"));
    m.addItem(3, txt("Dar um nome…"));
    juce::WeakReference<RecorderPage> weak(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({screenPos.x, screenPos.y, 1, 1}), [weak, frame](int r) {
        auto* self = weak.get();
        if (!self || r == 0)
            return;
        if (r == 1)
            self->deleteSelectedTake();
        else if (r == 2) {
            self->view_.setCursor(frame);
            self->doSplitTake();
        } else if (r == 3)
            self->renameSelectedTake();
    });
}

void RecorderPage::labelMenu(int index, juce::Point<int> screenPos) {
    if (mode_ != Mode::Idle)
        return;
    juce::PopupMenu m, cats;
    m.addItem(1, txt("Editar…"));
    for (int c = 0; c < vc::kMarkerCategoryCount; ++c)
        cats.addItem(100 + c, vc::markerCategory(c).name, true, rec_.labels()[static_cast<std::size_t>(index)].category == c);
    m.addSubMenu("Trocar categoria", cats);
    m.addItem(2, "Remover");
    juce::WeakReference<RecorderPage> weak(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({screenPos.x, screenPos.y, 1, 1}),
                    [weak, index](int r) {
                        auto* self = weak.get();
                        if (!self || r == 0)
                            return;
                        if (r == 1)
                            self->editLabel(index);
                        else if (r == 2) {
                            self->selectLabel(index);
                            self->removeSelectedLabel();
                        } else if (r >= 100) {
                            auto l = self->rec_.labels()[static_cast<std::size_t>(index)];
                            l.category = r - 100;
                            if (self->rec_.updateLabel(index, l)) {
                                self->view_.modelChanged();
                                self->refreshUi();
                            }
                        }
                    });
}

void RecorderPage::fileMenu() {
    if (mode_ != Mode::Idle)
        return;
    const bool has = rec_.frames() > 0;
    juce::PopupMenu m;
    m.addItem(1, "Novo");
    m.addItem(2, txt("Abrir áudio…"));
    m.addItem(3, txt("Abrir sessão…"));
    m.addSeparator();
    m.addItem(4, txt("Salvar sessão     Ctrl+S"), has);
    m.addItem(5, txt("Salvar sessão como…"), has);
    m.addItem(6, txt("Restaurar versão salva"), projectFile_.existsAsFile() && rec_.modified());
    juce::WeakReference<RecorderPage> weak(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&file_), [weak](int r) {
        auto* self = weak.get();
        if (!self)
            return;
        switch (r) {
        case 1: self->newRecording(); break;
        case 2: self->openAudio(); break;
        case 3: self->openProject(); break;
        case 4: self->saveProject(false); break;
        case 5: self->saveProject(true); break;
        case 6: self->revertProject(); break;
        default: break;
        }
    });
}

void RecorderPage::moreMenu() {
    if (mode_ != Mode::Idle)
        return;
    const bool has = rec_.frames() > 0, sel = view_.hasSelection();
    juce::PopupMenu m;
    m.addItem(1, "Fade in", has);
    m.addItem(2, "Fade out", has);
    m.addItem(3, txt("Ganho…"), has);
    m.addItem(4, "Normalizar", has);
    m.addItem(5, "Inverter", has);
    m.addSeparator();
    m.addItem(6, txt("Aplicar preset ativo"), has);
    m.addItem(7, txt("Manter só a seleção"), sel);
    m.addSeparator();
    m.addItem(8, txt("Normalizar por loudness…"), has);
    m.addItem(9, txt("Reduzir ruído…"), has);
    m.addItem(10, txt("Cortar silêncios…"), has);
    m.addItem(11, txt("Remover cliques…"), has);
    m.addSeparator();
    m.addItem(12, txt("Rampa de volume…"), has);
    m.addItem(13, txt("Dividir voz no cursor     Ctrl+I"), has);
    m.addItem(14, txt("Selecionar por tempo…     Ctrl+G"), has);
    m.addSeparator();
    m.addItem(15, txt("Atalhos de edição…"));
    juce::PopupMenu rc;
    const int cur = rightClickAction();
    rc.addItem(20, txt("Apagar a voz na hora"), true, cur == 0);
    rc.addItem(21, txt("Abrir um menu da voz"), true, cur == 1);
    rc.addItem(22, txt("Só selecionar a voz"), true, cur == 2);
    rc.addItem(23, txt("Não fazer nada"), true, cur == 3);
    m.addSubMenu(txt("Botão direito na onda"), rc);
    juce::WeakReference<RecorderPage> weak(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&more_), [weak](int r) {
        auto* self = weak.get();
        if (!self)
            return;
        if (r >= 20 && r <= 23) {
            self->setRightClickAction(r - 20);
            self->setStatus(txt("Botão direito na onda: ") + (r == 20 ? txt("apaga a voz clicada. Ctrl+Z desfaz.") : r == 21 ? txt("abre um menu da voz.") : r == 22 ? txt("só seleciona a voz.") : txt("sem ação.")));
            return;
        }
        switch (r) {
        case 1: self->doFade(true); break;
        case 2: self->doFade(false); break;
        case 3: self->doGain(); break;
        case 4: self->doNormalize(); break;
        case 5: self->doReverse(); break;
        case 6: self->doApplyPreset(); break;
        case 7: self->doTrim(); break;
        case 8: self->doLoudness(); break;
        case 9: self->doDenoise(); break;
        case 11: self->doDeclick(); break;
        case 12: self->doRamp(); break;
        case 13: self->doSplitTake(); break;
        case 14: self->doSelectByTime(); break;
        case 15: self->showEditKeys(); break;
        case 10: self->doSilences(); break;
        default: break;
        }
    });
}

// Configuração dos atalhos globais de marcador: uma linha por categoria, com a combinação e o botão Padrão.
struct MarkerKeysPanel final : juce::Component {
    explicit MarkerKeysPanel(Hotkeys& hotkeys) : hk(hotkeys) {
        title.setText(txt("Atalhos de marcador: valem com o jogo ou outro programa na frente, enquanto você grava."), juce::dontSendNotification);
        title.setFont(juce::FontOptions(13.0f));
        title.setColour(juce::Label::textColourId, ui::kMuted);
        title.setJustificationType(juce::Justification::topLeft);
        addAndMakeVisible(title);
        status.setFont(juce::FontOptions(13.0f));
        status.setColour(juce::Label::textColourId, ui::kMuted);
        addAndMakeVisible(status);
        for (int i = 0; i < Hotkeys::kMarkers; ++i) {
            auto& r = rows[static_cast<std::size_t>(i)];
            r.name.setText(juce::String::fromUTF8(vc::markerShortName(i)), juce::dontSendNotification);
            r.name.setFont(juce::FontOptions(14.0f));
            r.name.setColour(juce::Label::textColourId, juce::Colours::white);
            addAndMakeVisible(r.name);
            addAndMakeVisible(r.key);
            addAndMakeVisible(r.reset);
            r.key.onClick = [this, i] { capture(i); };
            r.reset.onClick = [this, i] {
                juce::String err;
                if (!hk.setCombo(Hotkeys::firstMarkerIndex() + i, Hotkeys::defaultCombo(Hotkeys::firstMarkerIndex() + i), err))
                    status.setText(err, juce::dontSendNotification);
                refresh();
            };
            r.clear.onClick = [this, i] {
                juce::String err;
                hk.setCombo(Hotkeys::firstMarkerIndex() + i, Combo{}, err);
                refresh();
            };
            addAndMakeVisible(r.clear);
        }
        refresh();
        setSize(560, 70 + 16 * 30 + 30);
    }
    void refresh() {
        for (int i = 0; i < Hotkeys::kMarkers; ++i)
            rows[static_cast<std::size_t>(i)].key.setButtonText(Hotkeys::describe(hk.combo(Hotkeys::firstMarkerIndex() + i)));
    }
    void capture(int i) {
        if (hk.capturing())
            return;
        rows[static_cast<std::size_t>(i)].key.setButtonText(txt("Aperte a combinação…"));
        status.setText(txt("Aperte a combinação (Esc cancela). Use Ctrl, Shift ou Alt junto, para não atrapalhar o jogo."), juce::dontSendNotification);
        juce::Component::SafePointer<MarkerKeysPanel> self(this);
        hk.beginCapture(Hotkeys::firstMarkerIndex() + i, [self](const juce::String& error) {
            if (self == nullptr)
                return;
            self->refresh();
            self->status.setText(error.isEmpty() ? txt("Atalho salvo.") : error, juce::dontSendNotification);
        });
    }
    void resized() override {
        auto r = getLocalBounds().reduced(14, 10);
        title.setBounds(r.removeFromTop(44));
        for (auto& row : rows) {
            auto line = r.removeFromTop(30);
            line.removeFromLeft(16); // espaço da cor
            row.name.setBounds(line.removeFromLeft(160));
            row.clear.setBounds(line.removeFromRight(64).reduced(0, 2));
            line.removeFromRight(4);
            row.reset.setBounds(line.removeFromRight(72).reduced(0, 2));
            line.removeFromRight(4);
            row.key.setBounds(line.reduced(0, 2));
        }
        status.setBounds(r.removeFromTop(24));
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(ui::kBg);
        auto r = getLocalBounds().reduced(14, 10);
        r.removeFromTop(44);
        for (int i = 0; i < Hotkeys::kMarkers; ++i) {
            g.setColour(catColour(i));
            g.fillRoundedRectangle(14.0f, static_cast<float>(r.getY() + i * 30 + 7), 8.0f, 16.0f, 3.0f);
        }
    }
    struct Row {
        juce::Label name;
        juce::TextButton key, reset{txt("Padrão")}, clear{"Limpar"};
    };
    Hotkeys& hk;
    juce::Label title, status;
    std::array<Row, Hotkeys::kMarkers> rows;
};

void RecorderPage::openMarkerKeys() {
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(new MarkerKeysPanel(hk_));
    o.dialogTitle = txt("Atalhos de marcador");
    o.dialogBackgroundColour = ui::kBg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

// Modo compacto: janela pequena sempre na frente, para gravar e marcar sem abrir a tela do Gravador.
struct RecorderPage::CompactWindow final : juce::DocumentWindow, private juce::Timer {
    CompactWindow(RecorderPage& page, std::function<void()> onBack)
        : juce::DocumentWindow(txt("Sucuzinho: modo compacto"), ui::kBg, juce::DocumentWindow::closeButton), p(page), back(std::move(onBack)) {
        setUsingNativeTitleBar(true);
        auto* c = new Content(*this);
        setContentOwned(c, true);
        setAlwaysOnTop(true);
        setResizable(false, false);
        centreWithSize(420, 200);
        setVisible(true);
        startTimerHz(15);
    }
    void closeButtonPressed() override { back(); }
    void timerCallback() override { content()->refresh(); }

    // 1.3: estado e tempo grande (JetBrains Mono, o mesmo do Gravador) no alto, resumo, medidor e os dois botões.
    struct Content final : juce::Component {
        explicit Content(CompactWindow& w) : win(w) {
            for (auto* l : {&state, &time, &line1, &line2})
                addAndMakeVisible(*l);
            state.setFont(juce::FontOptions(11.5f, juce::Font::bold).withKerningFactor(0.08f));
            time.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 26.0f, juce::Font::plain));
            time.setJustificationType(juce::Justification::centredRight);
            time.setTitle(txt("Tempo"));
            line1.setFont(juce::FontOptions(13.0f));
            line1.setColour(juce::Label::textColourId, ui::kText);
            line2.setFont(juce::FontOptions(13.0f));
            line2.setColour(juce::Label::textColourId, ui::kMuted);
            line2.setMinimumHorizontalScale(1.0f);
            rec.onClick = [this] { win.p.toggleRecordFromOutside(); };
            open.onClick = [this] { win.back(); };
            addAndMakeVisible(rec);
            addAndMakeVisible(open);
            setSize(420, 200);
        }
        void refresh() {
            const bool r = win.p.isRecording();
            if (r != recording) {
                recording = r;
                repaint();
            }
            rec.setButtonText(r ? txt("■ Parar gravação") : txt("● Gravar"));
            rec.setColour(juce::TextButton::buttonColourId, r ? juce::Colour(0xffe0304a) : juce::Colour(0xffa8233a));
            rec.setColour(juce::TextButton::textColourOffId, ui::kText);
            // resumo ao vivo: "● GRAVANDO voz 2   0:12   Pico -12 dB, médio -30 dB" -> estado em cima, medidas embaixo
            const auto summary = win.p.liveSummary();
            const auto head = summary.upToFirstOccurrenceOf("   ", false, false).fromFirstOccurrenceOf(txt("● "), false, false);
            state.setText(r ? head.toUpperCase() : txt("PARADO"), juce::dontSendNotification);
            state.setColour(juce::Label::textColourId, r ? ui::kDanger : ui::kMuted);
            time.setText(win.p.timeBig_.getText(), juce::dontSendNotification);
            time.setColour(juce::Label::textColourId, r ? ui::kDanger : ui::kText);
            line1.setText(r ? summary.fromFirstOccurrenceOf("   ", false, false).fromFirstOccurrenceOf("   ", false, false).trim()
                            : txt("Aperte Gravar para a próxima voz."),
                          juce::dontSendNotification);
            line2.setText(win.p.lastToast().isEmpty() ? txt("Marque com os atalhos de marcador, mesmo com o jogo na frente.") : win.p.lastToast(),
                          juce::dontSendNotification);
            repaint(meter);
        }
        void paint(juce::Graphics& g) override {
            g.fillAll(ui::kBg);
            const auto card = getLocalBounds().toFloat().reduced(8.0f);
            g.setColour(ui::kCard);
            g.fillRoundedRectangle(card, 12.0f);
            g.setColour(recording ? ui::kDanger.withAlpha(0.8f) : ui::kLine);
            g.drawRoundedRectangle(card.reduced(0.5f), 12.0f, recording ? 1.5f : 1.0f);
            const auto dot = state.getBounds().toFloat();
            g.setColour(recording ? ui::kDanger : ui::kMuted.withAlpha(0.6f));
            g.fillEllipse(dot.getX() - 14.0f, dot.getCentreY() - 4.0f, 8.0f, 8.0f);
            const auto r = meter.toFloat();
            g.setColour(ui::kField);
            g.fillRoundedRectangle(r, 3.0f);
            const auto pos = [](float lin) { return juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(std::max(lin, 1.0e-5f)) + 60.0f) / 60.0f); };
            const float pk = win.p.isRecording() ? pos(win.p.livePeak()) : 0.0f;
            g.setColour(win.p.livePeak() >= 0.98f ? ui::kDanger : ui::kGood);
            g.fillRoundedRectangle(r.withWidth(r.getWidth() * pk), 3.0f);
        }
        void resized() override {
            auto r = getLocalBounds().reduced(8).reduced(16, 12);
            auto top = r.removeFromTop(34);
            time.setBounds(top.removeFromRight(150));
            state.setBounds(top.withTrimmedLeft(16));
            line1.setBounds(r.removeFromTop(20));
            r.removeFromTop(4);
            meter = r.removeFromTop(8);
            r.removeFromTop(6);
            line2.setBounds(r.removeFromTop(20));
            auto b = r.removeFromBottom(34);
            const int half = (b.getWidth() - 8) / 2;
            rec.setBounds(b.removeFromLeft(half));
            open.setBounds(b.withTrimmedLeft(8));
        }
        CompactWindow& win;
        juce::Label state, time, line1, line2;
        juce::TextButton rec{txt("● Gravar")}, open{txt("Abrir o Sucuzinho")};
        juce::Rectangle<int> meter;
        bool recording = false;
    };
    Content* content() { return static_cast<Content*>(getContentComponent()); }
    RecorderPage& p;
    std::function<void()> back;
};

void RecorderPage::openCompact() {
    if (compactWin_)
        return;
    juce::WeakReference<RecorderPage> weak(this);
    compactWin_ = std::make_unique<CompactWindow>(*this, [weak] {
        juce::MessageManager::callAsync([weak] {
            auto* self = weak.get();
            if (!self)
                return;
            self->compactWin_.reset();
            if (auto* top = self->getTopLevelComponent())
                if (auto* peer = top->getPeer())
                    peer->setMinimised(false);
            if (auto* top = self->getTopLevelComponent())
                top->toFront(true);
        });
    });
    if (auto* top = getTopLevelComponent())
        if (auto* peer = top->getPeer())
            peer->setMinimised(true);
}

// ---- arquivos --------------------------------------------------------------------------------------------------
void RecorderPage::withDiscardCheck(std::function<void()> then) {
    if (!hasUnsaved()) {
        then();
        return;
    }
    ui::confirm(txt("Gravação não salva"),
                txt("A gravação atual tem mudanças que ainda não foram salvas e serão perdidas. Continuar?"), std::move(then));
}

void RecorderPage::newRecording() {
    withDiscardCheck([this] {
        stopPlayback();
        rec_.reset({}, s_.engine().sampleRate());
        projectFile_ = juce::File();
        clearRecovery();
        view_.clearSelection();
        view_.setCursor(0);
        view_.zoomAll();
        view_.modelChanged();
        refreshUi();
        setStatus("Gravador limpo.");
    });
}

bool RecorderPage::loadAudioMono(const juce::File& file, std::vector<float>& mono, double& sampleRate, juce::String& error) {
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0 || reader->sampleRate <= 0) {
        juce::MemoryBlock bytes;
        if (file.getSize() <= 256 * 1024 * 1024 && file.loadFileAsData(bytes)) {
            const auto* data = static_cast<const std::uint8_t*>(bytes.getData());
            if (vc::looksLikeOggOpus(data, bytes.getSize())) {
                vc::DecodedAudio audio;
                std::string e;
                if (!vc::decodeOggOpus(data, bytes.getSize(), kMaxSeconds, audio, e)) {
                    error = AppState::fromUtf8(e);
                    return false;
                }
                mono = std::move(audio.mono);
                sampleRate = audio.sampleRate;
                return true;
            }
        }
        error = txt("Não consegui abrir esse arquivo de áudio (use WAV, MP3, FLAC, OGG ou AIFF).");
        return false;
    }
    if (reader->sampleRate < 8000.0 || reader->sampleRate > 384000.0) {
        error = txt("Taxa de amostragem fora do aceito (8 kHz a 384 kHz).");
        return false;
    }
    if (static_cast<double>(reader->lengthInSamples) / reader->sampleRate > kMaxSeconds) {
        error = txt("O áudio tem mais de 2 horas; o limite do Gravador é 2 horas.");
        return false;
    }
    const auto total = static_cast<std::int64_t>(reader->lengthInSamples);
    const int chans = static_cast<int>(std::min<unsigned>(reader->numChannels, 2));
    juce::AudioBuffer<float> chunk(std::max(1, chans), 65536);
    mono.assign(static_cast<std::size_t>(total), 0.0f);
    for (std::int64_t pos = 0; pos < total; pos += 65536) {
        const int n = static_cast<int>(std::min<std::int64_t>(65536, total - pos));
        if (!reader->read(&chunk, 0, n, pos, true, chans > 1)) {
            error = txt("Falha ao ler o arquivo de áudio.");
            return false;
        }
        for (int i = 0; i < n; ++i) {
            float s = 0.0f;
            for (int c = 0; c < chans; ++c)
                s += chunk.getSample(c, i);
            mono[static_cast<std::size_t>(pos + i)] = s / static_cast<float>(chans);
        }
    }
    sampleRate = reader->sampleRate;
    return true;
}

void RecorderPage::openAudio() {
    withDiscardCheck([this] {
        chooser_ = std::make_unique<juce::FileChooser>(txt("Abrir áudio"), lastDir_.exists() ? lastDir_ : juce::File::getSpecialLocation(juce::File::userMusicDirectory),
                                                       "*.wav;*.mp3;*.flac;*.ogg;*.opus;*.aiff;*.aif;*.wma;*.m4a");
        juce::WeakReference<RecorderPage> weak(this);
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [weak](const juce::FileChooser& fc) {
                                  auto* self = weak.get();
                                  const auto f = fc.getResult();
                                  if (!self || f == juce::File())
                                      return;
                                  self->lastDir_ = f.getParentDirectory();
                                  std::vector<float> mono;
                                  double sr = 0;
                                  juce::String err;
                                  {
                                      juce::MouseCursor::showWaitCursor();
                                      const bool loaded = loadAudioMono(f, mono, sr, err);
                                      juce::MouseCursor::hideWaitCursor();
                                      if (!loaded) {
                                          ui::showMessage(txt("Abrir áudio"), err, true);
                                          return;
                                      }
                                  }
                                  self->stopPlayback();
                                  self->rec_.reset(std::move(mono), sr);
                                  self->projectFile_ = juce::File();
                                  self->clearRecovery();
                                  self->view_.clearSelection();
                                  self->view_.setCursor(0);
                                  self->view_.modelChanged();
                                  self->view_.zoomAll();
                                  self->refreshUi();
                                  self->setStatus(txt("Aberto: ") + f.getFileName() + " (" + WaveformView::formatTime(self->rec_.seconds(), false) + ", " +
                                                  juce::String(juce::roundToInt(sr)) + txt(" Hz; estéreo vira mono)."));
                              });
    });
}

// ---- teclado ---------------------------------------------------------------------------------------------------
bool RecorderPage::keyPressed(const juce::KeyPress& key) {
    const auto m = key.getModifiers();
    const bool ctrl = m.isCtrlDown() || m.isCommandDown();
    if (key == juce::KeyPress::spaceKey) {
        togglePlay();
        return true;
    }
    if (key == juce::KeyPress::escapeKey) {
        if (prerollWaiting_)
            cancelPreroll();
        else
            stopPlayback();
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        if (mode_ == Mode::Idle && view_.hasSelection())
            doDelete();
        return true;
    }
    if (mode_ == Mode::Idle && m.isShiftDown() && (key.getKeyCode() == juce::KeyPress::homeKey || key.getKeyCode() == juce::KeyPress::endKey)) {
        moveCursorBy(key.getKeyCode() == juce::KeyPress::homeKey ? -1.0e9 : 1.0e9, true);
        return true;
    }
    if (mode_ == Mode::Idle && (key.getKeyCode() == juce::KeyPress::leftKey || key.getKeyCode() == juce::KeyPress::rightKey)) {
        const double step = ctrl ? 1.0 : (m.isAltDown() ? 0.01 : 0.1);
        moveCursorBy(key.getKeyCode() == juce::KeyPress::leftKey ? -step : step, m.isShiftDown());
        return true;
    }
    if (mode_ == Mode::Idle && (key.getKeyCode() == juce::KeyPress::pageUpKey || key.getKeyCode() == juce::KeyPress::pageDownKey)) {
        jumpToMarker(key.getKeyCode() == juce::KeyPress::pageUpKey ? -1 : 1);
        return true;
    }
    if (key == juce::KeyPress::homeKey) {
        view_.setCursor(0);
        view_.scrollToFrame(0);
        return true;
    }
    if (key == juce::KeyPress::endKey) {
        view_.setCursor(rec_.frames());
        view_.scrollToFrame(rec_.frames());
        return true;
    }
    if (ctrl) {
        // No Windows, Ctrl+letra chega como caractere de controle (Ctrl+A = 1 ... Ctrl+Z = 26), não como a letra
        const int code = key.getKeyCode();
        const auto ch = (code >= 1 && code <= 26) ? static_cast<juce::juce_wchar>('a' + code - 1)
                                                  : static_cast<juce::juce_wchar>(juce::CharacterFunctions::toLowerCase(static_cast<juce::juce_wchar>(code)));
        if (ch == 'z') {
            m.isShiftDown() ? doRedo() : doUndo();
            return true;
        }
        if (ch == 'y') {
            doRedo();
            return true;
        }
        if (ch == 's' && mode_ == Mode::Idle) {
            saveProject(m.isShiftDown());
            return true;
        }
        if (ch == 'e' && mode_ == Mode::Idle) {
            doExport();
            return true;
        }
        if (mode_ == Mode::Idle) {
            if (ch == 'x') { doCut(); return true; }
            if (ch == 'c') { doCopy(); return true; }
            if (ch == 'v') { doPaste(); return true; }
            if (ch == 'i') { doSplitTake(); return true; }
            if (ch == 'g') { doSelectByTime(); return true; }
            if (ch == 'l') { doSilence(); return true; }
            if (ch == 't') { doTrim(); return true; }
            if (ch == '1') { zoomIn_.onClick(); return true; }
            if (ch == '3') { zoomOut_.onClick(); return true; }
            if (ch == 'f') { view_.zoomAll(); return true; }
            if (ch == 'a' && rec_.frames() > 0) {
                view_.setSelection(0, rec_.frames());
                return true;
            }
        }
        return false;
    }
    if (!m.isAltDown()) {
        const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
        if (ch == 'l' && mode_ != Mode::Busy) {
            setLoop(!loopOn_);
            return true;
        }
        const int idx = ch > 0 ? kMarkKeys.indexOfChar(ch) : -1;
        if (idx >= 0) {
            addMarker(idx);
            return true;
        }
    }
    return false;
}

// ---- nomes e marcadores em texto --------------------------------------------------------------------------------
juce::String RecorderPage::baseFileName() const {
    if (projectFile_ != juce::File())
        return projectFile_.getFileNameWithoutExtension();
    return "Gravacao-" + juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S");
}

juce::String RecorderPage::labelsTextFor(std::int64_t a, std::int64_t b) const {
    std::vector<vc::Label> out;
    for (auto l : rec_.labels()) {
        if (l.end < a || l.start > b)
            continue;
        l.start = std::max<std::int64_t>(l.start, a) - a;
        l.end = std::min<std::int64_t>(l.end, b) - a;
        out.push_back(std::move(l));
    }
    return juce::String::fromUTF8(vc::labelsToAudacityText(out, rec_.sampleRate()).c_str());
}

void RecorderPage::saveLabelsText() {
    if (markerRows_.empty() || mode_ != Mode::Idle)
        return;
    const auto dir = lastExportDir_.exists() ? lastExportDir_ : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    chooser_ = std::make_unique<juce::FileChooser>(txt("Exportar marcadores"), dir.getChildFile(baseFileName() + "-marcadores.txt"), "*.txt");
    juce::WeakReference<RecorderPage> weak(this);
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [weak](const juce::FileChooser& fc) {
                              auto* self = weak.get();
                              auto f = fc.getResult();
                              if (!self || f == juce::File())
                                  return;
                              f = f.hasFileExtension("txt") ? f : f.withFileExtension("txt");
                              self->lastExportDir_ = f.getParentDirectory();
                              const auto text = self->labelsTextFor(0, self->rec_.frames());
                              if (f.replaceWithText(text, false, false, "\n"))
                                  self->setStatus(txt("Marcadores exportados: ") + f.getFullPathName());
                              else
                                  ui::showMessage("Marcadores", txt("Não consegui gravar o arquivo."), true);
                          });
}

void RecorderPage::loadLabelsText() {
    if (rec_.frames() == 0 || mode_ != Mode::Idle)
        return;
    chooser_ = std::make_unique<juce::FileChooser>(txt("Importar marcadores"), lastExportDir_.exists() ? lastExportDir_ : juce::File(), "*.txt");
    juce::WeakReference<RecorderPage> weak(this);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [weak](const juce::FileChooser& fc) {
        auto* self = weak.get();
        const auto f = fc.getResult();
        if (!self || f == juce::File())
            return;
        if (f.getSize() > 4 * 1024 * 1024) {
            ui::showMessage("Marcadores", txt("Arquivo grande demais para ser uma lista de marcadores."), true);
            return;
        }
        const auto text = f.loadFileAsString().toStdString();
        const auto list = vc::labelsFromAudacityText(text, self->rec_.sampleRate(), self->rec_.frames());
        if (list.empty()) {
            ui::showMessage("Marcadores", txt("Não achei marcadores nesse arquivo. O esperado é início, fim e texto separados por Tab, em segundos."), true);
            return;
        }
        const int n = self->rec_.addLabels(list);
        self->view_.modelChanged();
        self->refreshUi();
        self->setStatus(juce::String(n) + txt(" marcador(es) carregado(s). Ctrl+Z desfaz."));
    });
}

// ---- exportar ---------------------------------------------------------------------------------------------------
void RecorderPage::doExport() {
    if (rec_.frames() == 0 || mode_ != Mode::Idle)
        return;
    stopPlayback();
    int regions = 0;
    for (const auto& l : rec_.labels())
        regions += (!l.take && l.end > l.start) ? 1 : 0;
    const bool hasSel = view_.hasSelection();

    auto* w = new juce::AlertWindow(txt("Exportar áudio"), txt("Escolha o formato e o que exportar."), juce::MessageBoxIconType::NoIcon, this);
    juce::StringArray fmts;
    for (const auto& f : audioexport::formats())
        fmts.add(txt(f.label));
    w->addComboBox("fmt", fmts, "Formato");
    w->getComboBoxComponent("fmt")->setSelectedItemIndex(lastFormat_, juce::dontSendNotification);
    juce::StringArray scopes;
    std::vector<int> kinds; // 0 inteira, 1 seleção, 2 um arquivo por marcador, 3 um arquivo por voz (take)
    scopes.add(txt("Gravação inteira"));
    kinds.push_back(0);
    if (hasSel) {
        scopes.add(txt("Só a seleção, ") + secs(static_cast<double>(view_.selEnd() - view_.selStart()) / rec_.sampleRate()));
        kinds.push_back(1);
    }
    if (regions > 0) {
        scopes.add(txt("Um arquivo por marcador"));
        kinds.push_back(2);
    }
    if (rec_.takeCount() > 0) {
        scopes.add(txt("Um arquivo por voz, numerados"));
        kinds.push_back(3);
    }
    w->addComboBox("scope", scopes, "O que exportar");
    w->getComboBoxComponent("scope")->setSelectedItemIndex(hasSel ? 1 : 0, juce::dontSendNotification);
    w->addComboBox("lab", {txt("Sem lista de marcadores"), txt("Incluir lista de marcadores (.txt)")}, "Marcadores");
    {
        bool anyMarker = false;
        for (const auto& l : rec_.labels())
            anyMarker = anyMarker || !l.take;
        w->getComboBoxComponent("lab")->setSelectedItemIndex(anyMarker ? 1 : 0, juce::dontSendNotification);
    }
    w->addComboBox("rate", {txt("Taxa da sessão"), "48 kHz"}, txt("Taxa de amostragem"));
    w->getComboBoxComponent("rate")->setSelectedItemIndex(lastRate_, juce::dontSendNotification);
    w->addButton("Exportar", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::WeakReference<RecorderPage> weak(this);
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create([weak, w, kinds](int result) {
                           auto* self = weak.get();
                           if (result != 1 || !self)
                               return;
                           const int f = w->getComboBoxComponent("fmt")->getSelectedItemIndex();
                           const int s = std::clamp(w->getComboBoxComponent("scope")->getSelectedItemIndex(), 0, static_cast<int>(kinds.size()) - 1);
                           const bool lab = w->getComboBoxComponent("lab")->getSelectedItemIndex() == 1;
                           self->lastRate_ = w->getComboBoxComponent("rate")->getSelectedItemIndex();
                           self->startExport(f, kinds[static_cast<std::size_t>(s)], lab);
                       }),
                       true);
}

void RecorderPage::startExport(int formatIndex, int kind, bool withLabels) {
    const auto& fi = audioexport::formats()[static_cast<std::size_t>(std::clamp(formatIndex, 0, static_cast<int>(audioexport::formats().size()) - 1))];
    lastFormat_ = formatIndex;
    const auto defDir = lastExportDir_.exists() ? lastExportDir_ : juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    juce::WeakReference<RecorderPage> weak(this);
    if (kind == 2 || kind == 3) {
        chooser_ = std::make_unique<juce::FileChooser>(kind == 3 ? txt("Pasta para os arquivos das vozes") : txt("Pasta para os arquivos dos marcadores"), defDir);
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [weak, formatIndex, kind](const juce::FileChooser& fc) {
            auto* self = weak.get();
            const auto dir = fc.getResult();
            if (!self || dir == juce::File())
                return;
            self->lastExportDir_ = dir;
            const auto& fi2 = audioexport::formats()[static_cast<std::size_t>(formatIndex)];
            std::vector<std::pair<juce::File, std::pair<std::int64_t, std::int64_t>>> jobs;
            for (const auto& sl : kind == 3 ? vc::takeSlices(self->rec_.labels()) : vc::labelSlices(self->rec_.labels()))
                jobs.push_back({dir.getChildFile(AppState::fromUtf8(sl.name) + "." + fi2.ext).getNonexistentSibling(true), {sl.start, sl.end}});
            self->runExport(std::move(jobs), formatIndex, {}, self->lastRate_ == 1 ? 48000.0 : 0.0);
        });
        return;
    }
    const std::int64_t a = kind == 1 ? view_.selStart() : 0, b = kind == 1 ? view_.selEnd() : rec_.frames();
    chooser_ = std::make_unique<juce::FileChooser>(txt("Exportar como"), defDir.getChildFile(baseFileName() + "." + fi.ext), juce::String("*.") + fi.ext);
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [weak, formatIndex, a, b, withLabels](const juce::FileChooser& fc) {
                              auto* self = weak.get();
                              auto f = fc.getResult();
                              if (!self || f == juce::File())
                                  return;
                              const auto& fi2 = audioexport::formats()[static_cast<std::size_t>(formatIndex)];
                              if (!f.hasFileExtension(fi2.ext))
                                  f = f.withFileExtension(fi2.ext);
                              self->lastExportDir_ = f.getParentDirectory();
                              std::vector<std::pair<juce::File, std::pair<std::int64_t, std::int64_t>>> jobs{{f, {a, b}}};
                              std::vector<std::pair<juce::File, juce::String>> texts;
                              if (withLabels)
                                  texts.push_back({f.withFileExtension("txt"), self->labelsTextFor(a, b)});
                              self->runExport(std::move(jobs), formatIndex, std::move(texts), self->lastRate_ == 1 ? 48000.0 : 0.0);
                          });
}

void RecorderPage::runExport(std::vector<std::pair<juce::File, std::pair<std::int64_t, std::int64_t>>> jobs, int formatIndex,
                             std::vector<std::pair<juce::File, juce::String>> texts, double outRate) {
    if (jobs.empty()) {
        setStatus(txt("Nada para exportar: não há marcadores de região (selecione um trecho e marque)."), true);
        return;
    }
    mode_ = Mode::Busy;
    setStatus(txt("Exportando… (MP3 e gravações longas levam alguns segundos)"));
    refreshUi();
    const auto fmt = audioexport::formats()[static_cast<std::size_t>(formatIndex)].format;
    const float* base = rec_.samples().data(); // a gravação não muda enquanto está "ocupado"
    const double sr = rec_.sampleRate();
    juce::WeakReference<RecorderPage> weak(this);
    juce::Thread::launch([weak, jobs = std::move(jobs), texts = std::move(texts), fmt, base, sr, outRate] {
        vc::Status first = vc::Status::success();
        int done = 0;
        for (const auto& [file, range] : jobs) {
            vc::Status st = vc::Status::success();
            if (outRate > 0.0 && std::abs(outRate - sr) > 0.5) { // reamostra de verdade (a duração se mantém)
                const std::vector<float> piece(base + range.first, base + range.second);
                const auto conv = vc::resample(piece, sr, outRate);
                st = audioexport::write(file, conv.data(), static_cast<std::int64_t>(conv.size()), outRate, fmt);
            } else {
                st = audioexport::write(file, base + range.first, range.second - range.first, sr, fmt);
            }
            if (st)
                ++done;
            else if (first)
                first = st;
        }
        for (const auto& [file, text] : texts)
            file.replaceWithText(text, false, false, "\n");
        const auto lastFile = jobs.back().first;
        const auto n = static_cast<int>(jobs.size());
        const auto nTexts = static_cast<int>(texts.size());
        juce::MessageManager::callAsync([weak, first, done, n, lastFile, nTexts] {
            auto* self = weak.get();
            if (!self)
                return;
            self->mode_ = Mode::Idle;
            self->refreshUi();
            if (!first) {
                self->setStatus(txt("Falha ao exportar: ") + AppState::fromUtf8(first.message), true);
                ui::showMessage("Exportar", AppState::fromUtf8(first.message), true);
            } else {
                juce::String summary;
                std::int64_t total = 0;
                total = lastFile.getSize();
                if (n == 1) {
                    summary = txt("Arquivo: ") + lastFile.getFileName() + "\n" + txt("Pasta: ") + lastFile.getParentDirectory().getFullPathName() + "\n" +
                              txt("Tamanho: ") + juce::File::descriptionOfSizeInBytes(total);
                    self->setStatus(txt("Exportado: ") + lastFile.getFullPathName() + " (" + juce::File::descriptionOfSizeInBytes(total) + ")");
                } else {
                    summary = juce::String(done) + txt(" arquivos exportados.") + "\n" + txt("Pasta: ") + lastFile.getParentDirectory().getFullPathName();
                    self->setStatus(juce::String(done) + txt(" arquivos exportados em ") + lastFile.getParentDirectory().getFullPathName());
                }
                if (nTexts > 0)
                    summary << "\n" << txt("Lista de marcadores incluída (.txt).");
                ui::showMessage(txt("Exportação concluída"), summary);
            }
        });
    });
}

// ---- projeto ---------------------------------------------------------------------------------------------------
void RecorderPage::afterLoad(const juce::String& message) {
    stopPlayback();
    view_.clearSelection();
    view_.setCursor(0);
    view_.modelChanged();
    view_.zoomAll();
    refreshUi();
    setStatus(message);
}

void RecorderPage::writeProject(const juce::File& file) {
    juce::MouseCursor::showWaitCursor();
    const auto st = vc::saveProject(AppState::toPath(file), rec_);
    juce::MouseCursor::hideWaitCursor();
    if (!st) {
        ui::showMessage(txt("Salvar sessão"), AppState::fromUtf8(st.message), true);
        return;
    }
    rec_.markSaved();
    projectFile_ = file;
    clearRecovery();
    refreshUi();
    setStatus(txt("Sessão salva: ") + file.getFullPathName() + txt(". Guarda o áudio sem perda, os takes e os marcadores. Para entregar o áudio, use Exportar áudio."));
}

void RecorderPage::saveProject(bool saveAs) {
    if (rec_.frames() == 0 || mode_ != Mode::Idle)
        return;
    if (!saveAs && projectFile_ != juce::File()) {
        writeProject(projectFile_);
        return;
    }
    const auto dir = projectFile_ != juce::File() ? projectFile_.getParentDirectory()
                                                   : (lastDir_.exists() ? lastDir_ : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));
    chooser_ = std::make_unique<juce::FileChooser>(txt("Salvar sessão"), dir.getChildFile(baseFileName() + vc::kProjectExtension),
                                                   juce::String("*") + vc::kProjectExtension);
    juce::WeakReference<RecorderPage> weak(this);
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [weak](const juce::FileChooser& fc) {
                              auto* self = weak.get();
                              auto f = fc.getResult();
                              if (!self || f == juce::File())
                                  return;
                              if (!f.hasFileExtension(vc::kProjectExtension))
                                  f = f.withFileExtension(vc::kProjectExtension);
                              self->lastDir_ = f.getParentDirectory();
                              self->writeProject(f);
                          });
}

void RecorderPage::openProject() {
    withDiscardCheck([this] {
        chooser_ = std::make_unique<juce::FileChooser>(txt("Abrir sessão"), lastDir_.exists() ? lastDir_ : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                                                       juce::String("*") + vc::kProjectExtension);
        juce::WeakReference<RecorderPage> weak(this);
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [weak](const juce::FileChooser& fc) {
            auto* self = weak.get();
            const auto f = fc.getResult();
            if (!self || f == juce::File())
                return;
            self->lastDir_ = f.getParentDirectory();
            juce::MouseCursor::showWaitCursor();
            const auto st = vc::loadProject(AppState::toPath(f), self->rec_);
            juce::MouseCursor::hideWaitCursor();
            if (!st) {
                ui::showMessage(txt("Abrir sessão"), AppState::fromUtf8(st.message), true);
                return;
            }
            self->projectFile_ = f;
            self->clearRecovery();
            self->afterLoad(txt("Sessão aberta: ") + f.getFileName());
        });
    });
}

void RecorderPage::revertProject() {
    if (!projectFile_.existsAsFile() || mode_ != Mode::Idle)
        return;
    ui::confirm(txt("Restaurar versão salva"), txt("Descartar todas as mudanças feitas desde o último salvamento e voltar à sessão salva?"), [this] {
        const auto st = vc::loadProject(AppState::toPath(projectFile_), rec_);
        if (!st) {
            ui::showMessage(txt("Restaurar versão salva"), AppState::fromUtf8(st.message), true);
            return;
        }
        afterLoad(txt("Voltou ao último salvamento de ") + projectFile_.getFileName() + ".");
    });
}

// ---- recuperação de gravação interrompida --------------------------------------------------------------------------
juce::File RecorderPage::recoveryDir() { return AppState::dataDir().getChildFile("Recuperacao"); }

void RecorderPage::writeRecoveryMeta() {
    nlohmann::json j;
    j["sampleRate"] = recordingRate_;
    nlohmann::json ls = nlohmann::json::array();
    for (const auto& l : rec_.labels())
        ls.push_back({{"start", l.start}, {"end", l.end}, {"category", l.category}, {"text", l.text}, {"take", l.take}, {"id", l.id}, {"name", l.name}});
    if (mode_ == Mode::Recording) // a voz em andamento ainda não é take: entra aqui para a recuperação saber onde ela começa
        ls.push_back({{"start", takeStart_}, {"end", std::int64_t{1} << 50}, {"category", 0}, {"text", ""}, {"take", true}});
    j["labels"] = std::move(ls);
    recoveryDir().getChildFile("gravando.json").replaceWithText(juce::String::fromUTF8(j.dump().c_str()), false, false, "\n");
}

void RecorderPage::startRecovery() {
    clearRecovery();
    recoveryDir().createDirectory();
    recoveryOut_ = std::make_unique<juce::FileOutputStream>(recoveryDir().getChildFile("gravando.f32"));
    if (!recoveryOut_->openedOk())
        recoveryOut_.reset(); // sem recuperação, mas a gravação segue normal
    else if (rec_.frames() > 0) // vozes anteriores entram primeiro: a recuperação guarda a sequência inteira
        recoveryOut_->write(rec_.samples().data(), rec_.samples().size() * sizeof(float));
    writeRecoveryMeta();
}

void RecorderPage::clearRecovery() {
    recoveryOut_.reset();
    recoveryDir().getChildFile("gravando.f32").deleteFile();
    recoveryDir().getChildFile("gravando.json").deleteFile();
}

void RecorderPage::checkRecovery() {
    const auto raw = recoveryDir().getChildFile("gravando.f32"), meta = recoveryDir().getChildFile("gravando.json");
    if (!raw.existsAsFile() || mode_ != Mode::Idle || rec_.frames() > 0)
        return;
    const auto bytes = raw.getSize();
    if (bytes < 4 * 4800) { // menos de ~0,1 s: não vale a pena
        clearRecovery();
        return;
    }
    double sr = 48000.0;
    std::vector<vc::Label> labels;
    try {
        const auto j = nlohmann::json::parse(meta.loadFileAsString().toStdString());
        sr = j.at("sampleRate").get<double>();
        for (const auto& e : j.value("labels", nlohmann::json::array())) {
            vc::Label l;
            l.start = e.value("start", std::int64_t{0});
            l.end = e.value("end", l.start);
            l.category = e.value("category", vc::kMarkerCategoryCount - 1);
            l.text = e.value("text", std::string{});
            l.take = e.value("take", false);
            l.id = e.value("id", 0);
            l.name = e.value("name", std::string{});
            labels.push_back(std::move(l));
        }
    } catch (const std::exception&) {
    }
    if (!(sr >= 8000.0 && sr <= 384000.0))
        sr = 48000.0;
    const double seconds = static_cast<double>(bytes / 4) / sr;
    ui::confirm(txt("Recuperar gravação"),
                txt("O Sucuzinho foi fechado com uma gravação de ") + WaveformView::formatTime(seconds, false) +
                    txt(" que não foi salva. Quer recuperá-la agora?"),
                [weak = juce::WeakReference<RecorderPage>(this), raw, sr, labels]() mutable {
                    auto* self = weak.get();
                    if (!self)
                        return;
                    std::vector<float> a(static_cast<std::size_t>(raw.getSize() / 4));
                    juce::FileInputStream in(raw);
                    if (!in.openedOk() || in.read(a.data(), static_cast<int>(a.size() * 4)) != static_cast<int>(a.size() * 4)) {
                        ui::showMessage(txt("Recuperar gravação"), txt("Não consegui ler o arquivo de recuperação."), true);
                        return;
                    }
                    self->recordingRate_ = sr;
                    self->rec_.reset(std::move(a), sr, std::move(labels));
                    self->rec_.markUnsaved();
                    self->afterLoad(txt("Gravação recuperada. Salve a sessão (Ctrl+S) para não perder de novo."));
                });
}

RecorderPage::~RecorderPage() {
    stopTimer();
    if (mode_ == Mode::Recording)
        s_.engine().stopLongRecording();
    s_.player().stop();
}

// ---- 1.2.0: nome da voz, regravar, ferramentas de áudio e entrega ao Resolve ------------------------------------------
void RecorderPage::renameSelectedTake() {
    const int i = selectedTake();
    const auto tk = rec_.takes();
    if (mode_ != Mode::Idle || i < 0 || i >= static_cast<int>(tk.size()))
        return;
    auto* w = new juce::AlertWindow(txt("Nome da voz ") + juce::String(i + 1), txt("O nome aparece na lista, nos arquivos exportados e no editor de vídeo. Deixe vazio para tirar o nome."),
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("nome", juce::String::fromUTF8(tk[static_cast<std::size_t>(i)].name.c_str()), txt("Nome"));
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::WeakReference<RecorderPage> weak(this);
    ui::focusFirstField(w);
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create([weak, w, i](int result) {
                           auto* self = weak.get();
                           if (result != 1 || !self)
                               return;
                           const auto name = w->getTextEditorContents("nome").trim().substring(0, 60);
                           if (self->rec_.renameTake(i, name.toStdString())) {
                               self->refreshUi();
                               self->takeList_.repaint();
                               self->takeList_.selectRow(i, false, true);
                               self->setStatus(txt("Voz ") + juce::String(i + 1) + (name.isEmpty() ? txt(": nome removido.") : txt(" agora se chama ") + name + "."));
                           }
                       }),
                       true);
}

void RecorderPage::startRetake() {
    const int i = selectedTake();
    if (mode_ != Mode::Idle || i < 0 || i >= rec_.takeCount())
        return;
    retakeIndex_ = i;
    pending_.clear();
    startRecording();
    if (mode_ != Mode::Recording)
        retakeIndex_ = -1; // não conseguiu começar
}

void RecorderPage::finishRetake() {
    const int idx = retakeIndex_;
    retakeIndex_ = -1;
    mode_ = Mode::Idle;
    view_.setFollowEnd(false);
    view_.modelChanged();
    std::vector<float> fresh = std::move(pending_);
    pending_.clear();
    refreshUi();
    if (fresh.empty() || idx < 0 || idx >= rec_.takeCount()) {
        setStatus(txt("Nada foi gravado: a voz antiga continua como estava."), true);
        return;
    }
    if (std::abs(recordingRate_ - rec_.sampleRate()) > 0.5)
        fresh = vc::resample(fresh, recordingRate_, rec_.sampleRate());
    // ouve a nova antes de decidir
    {
        juce::AudioBuffer<float> buf(1, static_cast<int>(fresh.size()));
        std::memcpy(buf.getWritePointer(0), fresh.data(), sizeof(float) * fresh.size());
        const auto err = s_.player().playBuffer(buf, rec_.sampleRate());
        if (err.isNotEmpty())
            setStatus(err, true);
    }
    const double newSecs = static_cast<double>(fresh.size()) / rec_.sampleRate();
    const auto tk = rec_.takes();
    const double oldSecs = static_cast<double>(tk[static_cast<std::size_t>(idx)].end - tk[static_cast<std::size_t>(idx)].start) / rec_.sampleRate();
    auto data = std::make_shared<std::vector<float>>(std::move(fresh));
    juce::WeakReference<RecorderPage> weak(this);
    ui::confirm(txt("Trocar a voz ") + juce::String(idx + 1) + "?",
                txt("A nova gravação, de ") + secs(newSecs) + txt(", está tocando no fone de teste. Ela substitui a voz antiga, de ") + secs(oldSecs) +
                    txt(". Os marcadores e o nome ficam; as vozes seguintes se ajustam ao novo tamanho. Dá para desfazer com Ctrl+Z."),
                [weak, data, idx] {
                    auto* self = weak.get();
                    if (!self || self->mode_ != Mode::Idle)
                        return;
                    self->stopPlayback();
                    if (self->rec_.replaceTake(idx, std::move(*data))) {
                        self->view_.modelChanged();
                        self->refreshUi();
                        self->takeList_.selectRow(idx, false, true);
                        self->pickTake(idx);
                        self->setStatus(txt("Voz ") + juce::String(idx + 1) + txt(" regravada. Ctrl+Z volta para a antiga."));
                    }
                });
}

template <typename Fn>
void RecorderPage::runBusy(const juce::String& text, Fn&& fn) {
    stopPlayback();
    mode_ = Mode::Busy;
    setStatus(text);
    refreshUi();
    juce::WeakReference<RecorderPage> weak(this);
    juce::Thread::launch([weak, fn = std::forward<Fn>(fn)]() mutable {
        auto done = fn(); // roda fora da tela e devolve o que fazer na tela
        juce::MessageManager::callAsync([weak, done = std::move(done)]() mutable {
            if (auto* self = weak.get()) {
                self->mode_ = Mode::Idle;
                done(*self);
            }
        });
    });
}

void RecorderPage::doLoudness() {
    if (rec_.frames() == 0)
        return;
    const auto [a, b] = rangeOrAll();
    ui::askText(this, txt("Normalizar por loudness"),
                txt("Volume alvo em LUFS, no padrão BS.1770. -16 é comum em vídeo e podcast; -14 para redes sociais. O pico verdadeiro nunca passa de -1 dBTP. Vale para a seleção ou, sem seleção, para a gravação toda."),
                "-16", [this, a, b](juce::String v) {
                    const double target = v.replaceCharacter(',', '.').getDoubleValue();
                    if (!(target >= -40.0 && target <= -6.0)) {
                        setStatus(txt("Use um valor entre -40 e -6 LUFS."), true);
                        return;
                    }
                    auto piece = std::make_shared<std::vector<float>>(rec_.copyRange(a, b));
                    const double sr = rec_.sampleRate();
                    runBusy(txt("Medindo o volume…"), [piece, sr, target, a, b] {
                        const auto m = vc::measureLoudness(piece->data(), piece->size(), sr);
                        bool limited = false;
                        const double gain = vc::loudnessGainDb(m, target, -1.0, limited);
                        return [m, gain, limited, target, a, b](RecorderPage& self) {
                            if (!m.valid) {
                                self.refreshUi();
                                self.setStatus(txt("Não deu para medir: o trecho tem menos de meio segundo ou está quase mudo."), true);
                                return;
                            }
                            const bool ok = self.rec_.amplify(a, b, static_cast<float>(gain));
                            self.commit(ok, txt("Volume era ") + juce::String(m.integratedLufs, 1) + txt(" LUFS (pico ") + juce::String(m.truePeakDb, 1) +
                                                txt(" dBTP). Ganho de ") + juce::String(gain, 1) + txt(" dB aplicado") +
                                                (limited ? txt(": parou antes do alvo por causa do teto de pico (-1 dBTP). ") : txt(" para chegar a ") + juce::String(target, 1) + " LUFS. ") +
                                                txt("Ctrl+Z desfaz."));
                        };
                    });
                });
}

void RecorderPage::doDenoise() {
    if (rec_.frames() == 0)
        return;
    const auto [a, b] = rangeOrAll();
    auto piece = std::make_shared<std::vector<float>>(rec_.copyRange(a, b));
    const double sr = rec_.sampleRate();
    runBusy(txt("Reduzindo ruído… (pode levar alguns segundos)"), [piece, sr, a, b] {
        auto out = std::make_shared<std::vector<float>>(vc::denoise(*piece, sr, 1.0f));
        return [out, a, b](RecorderPage& self) {
            const bool ok = self.rec_.replaceRange(a, b, std::move(*out));
            self.view_.setSelection(a, b);
            self.commit(ok, txt("Ruído reduzido no trecho (mesma duração). Ouça antes de exportar; Ctrl+Z desfaz."));
        };
    });
}

void RecorderPage::doSilences() {
    if (rec_.frames() == 0)
        return;
    const auto [a, b] = rangeOrAll();
    const auto piece = rec_.copyRange(a, b);
    vc::SilenceOptions o; // abaixo de -45 dB por mais de 0,6 s; deixa 0,25 s de cada lado; não mexe no silêncio do início
    auto found = vc::findSilences(piece.data(), piece.size(), rec_.sampleRate(), o);
    if (found.empty()) {
        ui::showMessage(txt("Cortar silêncios"), txt("Não achei pausas longas o bastante no trecho: mais de 0,6 s abaixo de -45 dB."));
        return;
    }
    std::int64_t total = 0;
    for (auto& r : found) {
        total += r.second - r.first;
        r.first += a;
        r.second += a;
    }
    const int n = static_cast<int>(found.size());
    ui::confirm(txt("Cortar silêncios"),
                juce::String(n) + (n == 1 ? txt(" pausa será removida, ") : txt(" pausas serão removidas, ")) + secs(static_cast<double>(total) / rec_.sampleRate()) +
                    txt(" no total. Fica 0,25 s de folga de cada lado e o silêncio do início é mantido. Atenção: o que vem depois de cada corte anda para trás, então o áudio deixa de bater com um vídeo já montado. Dá para desfazer com Ctrl+Z."),
                [this, found = std::move(found), n] {
                    stopPlayback();
                    const bool ok = rec_.deleteRanges(found);
                    view_.clearSelection();
                    view_.modelChanged();
                    commit(ok, juce::String(n) + txt(" silêncios cortados. Ctrl+Z desfaz."));
                });
}

// ---- repetir, regravar trecho, rampa, cliques, divisão e seleção por tempo ---------------------------------------
void RecorderPage::setLoop(bool on) {
    loopOn_ = on;
    loopBtn_.setToggleState(on, juce::dontSendNotification);
    if (!on && loopPlaying_ && s_.player().playing())
        stopPlayback();
    setStatus(on ? txt("Repetir ligado: ao reproduzir, a seleção (ou a gravação toda) toca sem parar. Espaço ou Esc param.")
                 : txt("Repetir desligado."));
}

void RecorderPage::moveCursorBy(double seconds, bool extend) {
    if (mode_ != Mode::Idle || rec_.frames() == 0)
        return;
    const auto cur = view_.cursor();
    std::int64_t anchor = cur;
    if (extend && view_.hasSelection()) // a ponta mais longe do cursor fica parada
        anchor = std::abs(cur - view_.selStart()) < std::abs(cur - view_.selEnd()) ? view_.selEnd() : view_.selStart();
    const auto target = std::clamp<std::int64_t>(cur + static_cast<std::int64_t>(std::llround(seconds * rec_.sampleRate())), 0, rec_.frames());
    view_.setCursor(target);
    if (extend)
        view_.setSelection(std::min(anchor, target), std::max(anchor, target));
    else if (view_.hasSelection())
        view_.clearSelection();
    view_.scrollToFrame(target);
}

void RecorderPage::jumpToMarker(int direction) {
    if (mode_ != Mode::Idle)
        return;
    const auto cur = view_.cursor();
    int found = -1;
    const auto& ls = rec_.labels();
    for (int i = 0; i < static_cast<int>(ls.size()); ++i) {
        const auto& l = ls[static_cast<std::size_t>(i)];
        if (l.take)
            continue;
        if (direction > 0 && l.start > cur) {
            found = i;
            break;
        }
        if (direction < 0 && l.start < cur)
            found = i; // continua: o último antes do cursor
    }
    if (found < 0) {
        setStatus(direction > 0 ? txt("Não há marcador depois do cursor.") : txt("Não há marcador antes do cursor."), true);
        return;
    }
    pickLabel(found);
    view_.setCursor(ls[static_cast<std::size_t>(found)].start);
    selectLabel(found);
    setStatus(txt("Marcador em ") + WaveformView::formatTime(static_cast<double>(ls[static_cast<std::size_t>(found)].start) / rec_.sampleRate()) + ".");
}

void RecorderPage::doSplitTake() {
    if (mode_ != Mode::Idle || rec_.frames() == 0)
        return;
    const auto at = view_.cursor();
    if (!rec_.splitTake(at)) {
        setStatus(txt("Ponha o cursor no meio de uma voz para dividi-la (não no começo nem no fim)."), true);
        return;
    }
    int idx = 0;
    for (const auto& t : rec_.takes())
        if (t.start < at)
            ++idx;
    commit(true, txt("Voz dividida em duas. O áudio não mudou; os marcadores ficam onde estavam. Ctrl+Z desfaz."));
    takeList_.selectRow(std::max(0, idx - 1), false, true);
}

void RecorderPage::doRamp() {
    if (rec_.frames() == 0)
        return;
    const auto [a, b] = rangeOrAll();
    ui::askText(this, txt("Rampa de volume"),
                txt("Dois valores em dB: o ganho no começo e no fim do trecho. Ex.: 0 -12 faz o som sumir aos poucos; -12 0 faz o som aparecer aos poucos. Vale para a seleção ou, sem seleção, para a gravação toda."),
                "0 -12", [this, a, b](juce::String v) {
                    const auto parts = juce::StringArray::fromTokens(v.replaceCharacter(',', '.'), " ;", "");
                    if (parts.size() != 2) {
                        setStatus(txt("Digite dois números separados por espaço, por exemplo: 0 -12."), true);
                        return;
                    }
                    const auto from = parts[0].getFloatValue(), to = parts[1].getFloatValue();
                    if (!(std::abs(from) <= 48.0f && std::abs(to) <= 48.0f)) {
                        setStatus(txt("Use valores entre -48 e 48 dB."), true);
                        return;
                    }
                    commit(rec_.gainRamp(a, b, from, to), txt("Rampa aplicada: de ") + juce::String(from, 1) + txt(" dB a ") + juce::String(to, 1) + " dB. Ctrl+Z desfaz.");
                });
}

void RecorderPage::doDeclick() {
    if (rec_.frames() == 0)
        return;
    const auto [a, b] = rangeOrAll();
    auto piece = std::make_shared<std::vector<float>>(rec_.copyRange(a, b));
    const double sr = rec_.sampleRate();
    runBusy(txt("Procurando cliques…"), [piece, sr, a, b] {
        int found = 0;
        auto out = std::make_shared<std::vector<float>>(vc::declick(*piece, sr, 1.0f, &found));
        return [out, found, a, b](RecorderPage& self) {
            if (found == 0) {
                self.refreshUi();
                self.setStatus(txt("Não achei cliques curtos para remover no trecho."));
                return;
            }
            const bool ok = self.rec_.replaceRange(a, b, std::move(*out));
            self.view_.setSelection(a, b);
            self.commit(ok, juce::String(found) + (found == 1 ? txt(" clique removido.") : txt(" cliques removidos.")) + txt(" Ouça antes de exportar; Ctrl+Z desfaz."));
        };
    });
}

void RecorderPage::doSelectByTime() {
    if (mode_ != Mode::Idle || rec_.frames() == 0)
        return;
    const double sr = rec_.sampleRate();
    juce::String initial = WaveformView::formatTime(static_cast<double>(view_.cursor()) / sr);
    if (view_.hasSelection())
        initial = WaveformView::formatTime(static_cast<double>(view_.selStart()) / sr) + " " + WaveformView::formatTime(static_cast<double>(view_.selEnd()) / sr);
    ui::askText(this, txt("Selecionar por tempo"),
                txt("Digite o início e o fim, separados por espaço. Ex.: 0:12,5 0:20, em minutos e segundos. Com um valor só, o cursor vai para esse ponto."),
                initial, [this, sr](juce::String v) {
                    double a = 0, b = -1;
                    if (!vc::parseTimeRange(v.toStdString(), a, b)) {
                        setStatus(txt("Não entendi o tempo. Use, por exemplo: 12,5 ou 0:12,5 0:20."), true);
                        return;
                    }
                    const auto total = rec_.frames();
                    const auto fa = static_cast<std::int64_t>(std::llround(a * sr));
                    if (fa > total) {
                        setStatus(txt("O início passa do fim da gravação (") + WaveformView::formatTime(rec_.seconds(), false) + ").", true);
                        return;
                    }
                    if (b < 0.0) {
                        view_.clearSelection();
                        view_.setCursor(fa);
                        view_.scrollToFrame(fa);
                        setStatus(txt("Cursor em ") + WaveformView::formatTime(a) + ".");
                        return;
                    }
                    const auto fb = std::min<std::int64_t>(total, static_cast<std::int64_t>(std::llround(b * sr)));
                    if (fb <= fa) {
                        setStatus(txt("O fim precisa ser depois do início."), true);
                        return;
                    }
                    view_.setSelection(fa, fb);
                    view_.setCursor(fa);
                    view_.scrollToFrame(fa);
                    setStatus(txt("Selecionado de ") + WaveformView::formatTime(a) + " a " + WaveformView::formatTime(static_cast<double>(fb) / sr) + ".");
                });
}

void RecorderPage::showEditKeys() {
    ui::showMessage(txt("Atalhos de edição"),
                    txt("Espaço: tocar ou parar        L: repetir ligado ou desligado        Esc: parar\n"
                        "Setas: cursor 0,1 s; Ctrl 1 s; Alt 0,01 s        Shift junto: estende a seleção\n"
                        "Home e End: início e fim; com Shift, selecionam até lá\n"
                        "Page Up e Page Down: marcador anterior e seguinte\n"
                        "Ctrl+Z e Ctrl+Y: desfazer e refazer\n"
                        "Ctrl+X, Ctrl+C, Ctrl+V: cortar, copiar, colar        Delete: apagar\n"
                        "Ctrl+A: selecionar tudo        Ctrl+G: selecionar por tempo\n"
                        "Ctrl+I: dividir a voz no cursor\n"
                        "Ctrl+L: silenciar a seleção        Ctrl+T: manter só a seleção\n"
                        "Ctrl+1 e Ctrl+3: aproximar e afastar        Ctrl+F: ver tudo\n"
                        "Ctrl+S: salvar sessão        Ctrl+E: exportar áudio\n"
                        "Teclas 1 a 0 e Q a Y: marcadores"));
}

void RecorderPage::startPunch() {
    if (prerollWaiting_) {
        cancelPreroll();
        return;
    }
    if (mode_ != Mode::Idle || rec_.frames() == 0)
        return;
    stopPlayback();
    std::int64_t a = view_.cursor(), b = -1;
    if (view_.hasSelection()) {
        a = view_.selStart();
        b = view_.selEnd();
    }
    if (a >= rec_.frames()) {
        setStatus(txt("Ponha o cursor dentro da gravação, onde a regravação deve começar (ou selecione o trecho a trocar)."), true);
        return;
    }
    punchActive_ = true;
    punchA_ = a;
    punchB_ = b;
    pending_.clear();
    const double sr = rec_.sampleRate();
    const auto pre = std::min<std::int64_t>(a, static_cast<std::int64_t>(std::llround(2.0 * sr)));
    if (static_cast<double>(pre) >= 0.3 * sr) { // ouve o que vem antes; a gravação começa sozinha quando acabar
        juce::AudioBuffer<float> buf(1, static_cast<int>(pre));
        std::memcpy(buf.getWritePointer(0), rec_.samples().data() + (a - pre), sizeof(float) * static_cast<std::size_t>(pre));
        const auto err = s_.player().playBuffer(buf, sr);
        if (err.isNotEmpty()) {
            punchActive_ = false;
            setStatus(err, true);
            return;
        }
        playStart_ = a - pre;
        playLen_ = pre;
        wasPlaying_ = true;
        loopPlaying_ = false;
        prerollWaiting_ = true;
        mode_ = Mode::Busy;
        setStatus(txt("Ouvindo os segundos antes do ponto. A gravação começa sozinha quando acabar. Esc ou Cancelar desistem."));
        refreshUi();
        return;
    }
    beginPunchRecording();
}

void RecorderPage::beginPunchRecording() {
    startRecording();
    if (mode_ != Mode::Recording)
        punchActive_ = false; // não conseguiu começar (a mensagem já foi mostrada)
}

void RecorderPage::cancelPreroll() {
    prerollWaiting_ = false;
    punchActive_ = false;
    mode_ = Mode::Idle;
    stopPlayback();
    setStatus(txt("Regravação do trecho cancelada. Nada mudou."));
    refreshUi();
}

void RecorderPage::finishPunch() {
    const auto a = punchA_, b = punchB_;
    punchActive_ = false;
    mode_ = Mode::Idle;
    view_.setFollowEnd(false);
    view_.modelChanged();
    std::vector<float> fresh = std::move(pending_);
    pending_.clear();
    refreshUi();
    if (fresh.empty()) {
        setStatus(txt("Nada foi gravado: o áudio continua como estava."), true);
        return;
    }
    if (std::abs(recordingRate_ - rec_.sampleRate()) > 0.5)
        fresh = vc::resample(fresh, recordingRate_, rec_.sampleRate());
    const auto total = rec_.frames();
    // com seleção, o trecho novo toma o lugar dela (qualquer tamanho); sem seleção, sobrescreve a partir do cursor pelo tempo gravado
    const std::int64_t endOld = b >= 0 ? std::min(b, total) : std::min<std::int64_t>(total, a + static_cast<std::int64_t>(fresh.size()));
    if (endOld < a) {
        setStatus(txt("A gravação mudou durante a regravação: nada foi trocado."), true);
        return;
    }
    const bool sameEnd = b >= 0 || (a + static_cast<std::int64_t>(fresh.size()) <= total);
    vc::crossfadeEdges(fresh, rec_.copyRange(a, endOld), static_cast<std::size_t>(std::llround(0.005 * rec_.sampleRate())), sameEnd);
    {   // ouve o trecho novo antes de decidir
        juce::AudioBuffer<float> buf(1, static_cast<int>(fresh.size()));
        std::memcpy(buf.getWritePointer(0), fresh.data(), sizeof(float) * fresh.size());
        const auto err = s_.player().playBuffer(buf, rec_.sampleRate());
        if (err.isNotEmpty())
            setStatus(err, true);
    }
    const double sr = rec_.sampleRate();
    const double newSecs = static_cast<double>(fresh.size()) / sr, oldSecs = static_cast<double>(endOld - a) / sr;
    auto data = std::make_shared<std::vector<float>>(std::move(fresh));
    juce::WeakReference<RecorderPage> weak(this);
    ui::confirm(txt("Trocar o trecho?"),
                txt("O trecho novo, de ") + secs(newSecs) + txt(", está tocando no fone de teste. Ele substitui o trecho que começa em ") + WaveformView::formatTime(static_cast<double>(a) / sr) +
                    txt(", com ") + secs(oldSecs) + txt(" de áudio antigo. As emendas são suavizadas e o que vem depois anda se o tamanho mudou. Dá para desfazer com Ctrl+Z."),
                [weak, data, a, endOld] {
                    auto* self = weak.get();
                    if (!self || self->mode_ != Mode::Idle)
                        return;
                    self->stopPlayback();
                    const auto len = static_cast<std::int64_t>(data->size());
                    if (self->rec_.replaceRange(a, endOld, std::move(*data))) {
                        self->view_.modelChanged();
                        self->view_.setSelection(a, a + len);
                        self->view_.setCursor(a);
                        self->refreshUi();
                        self->setStatus(txt("Trecho regravado. Ctrl+Z volta para o antigo."));
                    }
                });
}

void RecorderPage::markSync() {
    if (mode_ != Mode::Idle || rec_.frames() == 0)
        return;
    const auto pos = std::clamp<std::int64_t>(view_.cursor(), 0, rec_.frames());
    const int idx = rec_.addLabel(pos, pos, 15, "SYNC");
    view_.modelChanged();
    refreshUi();
    if (idx >= 0)
        setStatus(txt("Ponto de sincronismo marcado em ") + WaveformView::formatTime(static_cast<double>(pos) / rec_.sampleRate(), true) +
                  txt(". No editor de vídeo, alinhe esse marcador com uma batida ou palmas do vídeo."));
}

void RecorderPage::exportResolve() {
    if (rec_.frames() == 0 || mode_ != Mode::Idle)
        return;
    stopPlayback();
    auto* w = new juce::AlertWindow(txt("Pacote para o Resolve"),
                                    txt("Cria uma pasta com o áudio (WAV 24 bits, 48 kHz), as vozes em XML, os marcadores coloridos em EDL e um texto de informações."),
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("nome", baseFileName(), txt("Nome base dos arquivos"));
    juce::StringArray fps;
    for (const auto& f : vc::frameRates())
        fps.add(juce::String::fromUTF8(vc::frameRateLabel(f).c_str()));
    w->addComboBox("fps", fps, txt("Taxa de quadros do projeto de vídeo"));
    w->getComboBoxComponent("fps")->setSelectedItemIndex(resolveFps_, juce::dontSendNotification);
    w->addTextEditor("tc", resolveStart_, txt("Timecode inicial, hh:mm:ss:ff"));
    w->addButton(txt("Escolher pasta…"), 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::WeakReference<RecorderPage> weak(this);
    ui::focusFirstField(w);
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create([weak, w](int result) {
                           auto* self = weak.get();
                           if (result != 1 || !self)
                               return;
                           const auto name = juce::File::createLegalFileName(w->getTextEditorContents("nome").trim());
                           const int fpsIdx = std::clamp(w->getComboBoxComponent("fps")->getSelectedItemIndex(), 0, static_cast<int>(vc::frameRates().size()) - 1);
                           const auto tc = w->getTextEditorContents("tc").trim();
                           std::int64_t dummy = 0;
                           if (name.isEmpty() || !vc::parseTimecode(tc.toStdString(), vc::frameRates()[static_cast<std::size_t>(fpsIdx)], dummy)) {
                               ui::showMessage(txt("Pacote para o Resolve"), txt("Confira o nome e o timecode. O formato é 01:00:00:00; com drop frame, use ponto e vírgula antes dos quadros."), true);
                               return;
                           }
                           self->resolveFps_ = fpsIdx;
                           self->resolveStart_ = tc;
                           self->s_.engine().settings().setValue("resolve.fps", fpsIdx);
                           self->s_.engine().settings().setValue("resolve.start", tc);
                           self->s_.engine().settings().saveIfNeeded();
                           const auto def = self->lastExportDir_.exists() ? self->lastExportDir_ : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
                           self->chooser_ = std::make_unique<juce::FileChooser>(txt("Onde criar a pasta de entrega?"), def);
                           self->chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                                       [weak, name](const juce::FileChooser& fc) {
                                                           auto* s2 = weak.get();
                                                           const auto parent = fc.getResult();
                                                           if (!s2 || parent == juce::File())
                                                               return;
                                                           s2->lastExportDir_ = parent;
                                                           s2->runResolveDelivery(parent, name);
                                                       });
                       }),
                       true);
}

void RecorderPage::runResolveDelivery(const juce::File& parent, const juce::String& name) {
    const auto dir = parent.getNonexistentChildFile(name + "_Entrega", "", false);
    if (!dir.createDirectory()) {
        ui::showMessage(txt("Pacote para o Resolve"), txt("Não consegui criar a pasta ") + dir.getFullPathName() + txt(". Confira se há espaço e permissão."), true);
        return;
    }
    vc::ResolveOptions o;
    o.fps = vc::frameRates()[static_cast<std::size_t>(resolveFps_)];
    o.startTimecode = resolveStart_.toStdString();
    o.outRate = 48000;
    o.title = name.toStdString();
    o.wavFileName = (name + "_Master.wav").toStdString();
    const auto wav = dir.getChildFile(juce::String::fromUTF8(o.wavFileName.c_str()));
    o.wavAbsolutePath = wav.getFullPathName().toStdString();
    const auto labels = rec_.labels();
    const double sr = rec_.sampleRate();
    const auto total = rec_.frames();
    auto samples = std::make_shared<std::vector<float>>(rec_.samples());
    const auto xmlFile = dir.getChildFile(name + "_Vozes.xml"), edlFile = dir.getChildFile(name + "_Marcadores.edl"),
               infoFile = dir.getChildFile(name + "_Informacoes.txt");
    runBusy(txt("Criando a pasta de entrega…"), [=] {
        vc::Status st = vc::Status::success();
        const auto conv = vc::resample(*samples, sr, 48000.0);
        st = audioexport::write(wav, conv.data(), static_cast<std::int64_t>(conv.size()), 48000.0, audioexport::Format::Wav24);
        if (st) {
            // as posições do XML e do EDL são calculadas a partir das amostras da sessão e convertidas para 48 kHz
            const auto xml = vc::buildFcp7Xml(labels, total, sr, o);
            const auto edl = vc::buildMarkerEdl(labels, sr, o);
            const auto info = vc::buildDeliveryInfo(labels, total, sr, o, JUCE_APPLICATION_VERSION_STRING);
            const bool a = xmlFile.replaceWithText(juce::String::fromUTF8(xml.c_str()), false, false, "\n");
            const bool b = edlFile.replaceWithText(juce::String::fromUTF8(edl.c_str()), false, false, "\r\n");
            const bool c = infoFile.replaceWithText(juce::String::fromUTF8(info.c_str()), false, false, "\r\n");
            if (!(a && b && c))
                st = vc::Status::fail("Não consegui gravar os arquivos de texto da entrega.");
        }
        return [st, dir, wav](RecorderPage& self) {
            self.refreshUi();
            if (!st) {
                self.setStatus(txt("Falha na entrega: ") + AppState::fromUtf8(st.message), true);
                ui::showMessage(txt("Pacote para o Resolve"), AppState::fromUtf8(st.message), true);
                return;
            }
            self.setStatus(txt("Entrega criada em ") + dir.getFullPathName());
            ui::showMessage(txt("Pacote criado"),
                            txt("Pasta: ") + dir.getFullPathName() + "\n\n" + txt("Áudio: ") + wav.getFileName() + "  ·  " +
                                juce::File::descriptionOfSizeInBytes(wav.getSize()) + "\n" +
                                txt("Leia o arquivo Informacoes.txt: ele explica como importar o XML e o EDL. A compatibilidade com o Resolve ainda precisa ser conferida abrindo os arquivos nele."));
        };
    });
}
