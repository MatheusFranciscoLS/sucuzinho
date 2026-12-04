#include "RecorderPage.h"
#include "Text.h"

#include "AudioExport.h"

#include <vc_core/OggOpus.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace {
constexpr double kMaxSeconds = 30.0 * 60.0; // limite de segurança (memória): 30 minutos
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
    int getNumRows() override { return static_cast<int>(p.rec_.labels().size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= getNumRows())
            return;
        const auto& l = p.rec_.labels()[static_cast<std::size_t>(row)];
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
        g.setFont(juce::FontOptions(12.0f));
        g.drawText(t, 18, 2, w - 22, h / 2 - 1, juce::Justification::centredLeft, true);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(juce::String(vc::markerCategory(l.category).name) + (l.text.empty() ? "" : ": ") +
                       juce::String::fromUTF8(l.text.c_str()),
                   18, h / 2 - 1, w - 22, h / 2, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged(int last) override {
        if (last >= 0)
            p.pickLabel(last);
    }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { p.editLabel(row); }
    void deleteKeyPressed(int) override { p.removeSelectedLabel(); }
    RecorderPage& p;
};

// ---------------------------------------------------------------------------------------------------------------
RecorderPage::RecorderPage(AppState& state) : s_(state), rec_(state.engine().sampleRate()) {
    labelModel_ = std::make_unique<LabelList>(*this);
    labelList_.setModel(labelModel_.get());
    labelList_.setRowHeight(36);
    labelList_.setColour(juce::ListBox::backgroundColourId, ui::kCard);
    labelList_.setColour(juce::ListBox::outlineColourId, ui::kLine);
    labelList_.setOutlineThickness(1);

    info_.setFont(juce::FontOptions(13.0f));
    info_.setJustificationType(juce::Justification::centredRight);
    info_.setColour(juce::Label::textColourId, ui::kMuted);
    status_.setFont(juce::FontOptions(13.0f));
    status_.setColour(juce::Label::textColourId, ui::kMuted);
    listTitle_.setText("Marcadores", juce::dontSendNotification);
    listTitle_.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    markTitle_.setText(txt("Marcar (clique, ou use a tecla indicada): vale para a seleção; sem seleção marca o ponto do cursor; "
                           "gravando marca o instante atual."),
                       juce::dontSendNotification);
    markTitle_.setFont(juce::FontOptions(12.5f));
    markTitle_.setColour(juce::Label::textColourId, ui::kMuted);

    source_.addItem(txt("Microfone modificado"), 2);
    source_.addItem(txt("Microfone original"), 1);
    source_.setSelectedId(2, juce::dontSendNotification);

    toolbarButtons_ = {&undo_, &redo_,  &cut_,  &copy_,   &paste_,  &delete_,    &silence_,   &trim_,      &fadeIn_,
                       &fadeOut_, &gain_, &normalize_, &reverse_, &applyPreset_, &zoomIn_, &zoomOut_, &zoomAll_,
                       &zoomSel_, &new_,   &openAudio_, &openProject_, &save_, &saveAs_, &revert_, &export_,
                       &labelsSave_, &labelsLoad_};
    for (auto* c : std::initializer_list<juce::Component*>{&view_, &labelList_, &info_, &status_, &listTitle_, &markTitle_,
                                                           &record_, &play_, &source_, &labelEdit_, &labelRemove_})
        addAndMakeVisible(*c);
    for (auto* b : toolbarButtons_)
        addAndMakeVisible(*b);

    for (int c = 0; c < vc::kMarkerCategoryCount; ++c) {
        auto* b = markButtons_.add(new juce::TextButton(kMarkKeys.substring(c, c + 1).toUpperCase() + "  " + vc::markerCategory(c).name));
        const auto col = catColour(c);
        b->setColour(juce::TextButton::buttonColourId, col.withAlpha(0.88f));
        b->setColour(juce::TextButton::textColourOffId, col.getPerceivedBrightness() > 0.62f ? juce::Colours::black : juce::Colours::white);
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
    labelsSave_.onClick = [this] { saveLabelsText(); };
    labelsLoad_.onClick = [this] { loadLabelsText(); };
    labelEdit_.onClick = [this] {
        if (const int i = labelList_.getSelectedRow(); i >= 0)
            editLabel(i);
    };
    labelRemove_.onClick = [this] { removeSelectedLabel(); };

    view_.setWantsKeyboardFocus(true);
    view_.onViewChanged = [this] { refreshUi(); };
    view_.onLabelClicked = [this](int i) { labelList_.selectRow(i, false, true); };
    view_.onLabelEdit = [this](int i) { editLabel(i); };
    view_.onLabelMenu = [this](int i, juce::Point<int> p) { labelMenu(i, p); };

    setStatus(txt("Pronto. Grave sua voz (já com os efeitos do preset ativo) ou abra um arquivo de áudio para editar."));
    refreshUi();
    startTimerHz(30);
    juce::WeakReference<RecorderPage> weak(this);
    juce::MessageManager::callAsync([weak] {
        if (auto* self = weak.get())
            self->checkRecovery();
    });
}

RecorderPage::~RecorderPage() {
    stopTimer();
    if (mode_ == Mode::Recording)
        s_.engine().stopLongRecording();
    s_.player().stop();
}

void RecorderPage::paint(juce::Graphics& g) { g.fillAll(ui::kBg); }

void RecorderPage::resized() {
    auto r = getLocalBounds().reduced(14);
    auto top = r.removeFromTop(36);
    record_.setBounds(top.removeFromLeft(130));
    top.removeFromLeft(8);
    source_.setBounds(top.removeFromLeft(330));
    top.removeFromLeft(8);
    play_.setBounds(top.removeFromLeft(110));
    info_.setBounds(top);
    r.removeFromTop(6);

    // botões em linhas (quebram sozinhos)
    int x = r.getX(), y = r.getY();
    const juce::Font font(juce::FontOptions(14.0f));
    for (auto* b : toolbarButtons_) {
        juce::GlyphArrangement ga;
        ga.addLineOfText(font, b->getButtonText(), 0.0f, 0.0f);
        const int w = std::max(60, static_cast<int>(ga.getBoundingBox(0, -1, true).getWidth()) + 26);
        if (x + w > r.getRight()) {
            x = r.getX();
            y += 34;
        }
        b->setBounds(x, y, w, 28);
        x += w + 6;
    }
    r.removeFromTop(y - r.getY() + 34);

    markTitle_.setBounds(r.removeFromTop(20));
    auto marks = r.removeFromTop(2 * 32 + 4);
    const int cw = (marks.getWidth() - 7 * 4) / 8;
    for (int i = 0; i < vc::kMarkerCategoryCount; ++i) {
        const int col = i % 8, row = i / 8;
        markButtons_[i]->setBounds(marks.getX() + col * (cw + 4), marks.getY() + row * 36, cw, 32);
    }
    r.removeFromTop(8);

    status_.setBounds(r.removeFromBottom(24));
    r.removeFromBottom(4);
    auto right = r.removeFromRight(300);
    r.removeFromRight(8);
    view_.setBounds(r);
    listTitle_.setBounds(right.removeFromTop(24));
    auto btns = right.removeFromBottom(30);
    labelEdit_.setBounds(btns.removeFromLeft(140));
    btns.removeFromLeft(8);
    labelRemove_.setBounds(btns.removeFromLeft(140));
    right.removeFromBottom(6);
    labelList_.setBounds(right);
}

void RecorderPage::setStatus(const juce::String& text, bool warn) {
    status_.setText(text, juce::dontSendNotification);
    status_.setColour(juce::Label::textColourId, warn ? ui::kWarn : ui::kMuted);
}

void RecorderPage::refreshUi() {
    const bool idle = mode_ == Mode::Idle;
    const bool has = rec_.frames() > 0;
    const bool sel = view_.hasSelection();
    const bool playing = s_.player().playing();
    record_.setButtonText(mode_ == Mode::Recording ? txt("■ Parar") : txt("● Gravar"));
    record_.setColour(juce::TextButton::buttonColourId, mode_ == Mode::Recording ? juce::Colour(0xffc62828) : juce::Colour(0xff7a1f1f));
    record_.setEnabled(mode_ != Mode::Busy);
    play_.setButtonText(playing ? txt("■ Parar") : txt("▶ Tocar"));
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
    labelsSave_.setEnabled(idle && !rec_.labels().empty());
    labelsLoad_.setEnabled(idle && has);
    labelEdit_.setEnabled(labelList_.getSelectedRow() >= 0);
    labelRemove_.setEnabled(labelList_.getSelectedRow() >= 0);
    labelList_.updateContent();
    labelList_.repaint();

    const double sr = rec_.sampleRate();
    juce::String t;
    if (mode_ == Mode::Recording)
        t = txt("● GRAVANDO  ") + WaveformView::formatTime(rec_.seconds(), false);
    else {
        t << "Cursor " << WaveformView::formatTime(static_cast<double>(view_.cursor()) / sr);
        if (sel)
            t << txt("   Seleção ") << secs(static_cast<double>(view_.selEnd() - view_.selStart()) / sr);
        t << "   Total " << WaveformView::formatTime(rec_.seconds(), false) << "   " << juce::String(juce::roundToInt(sr)) << " Hz";
        if (projectFile_ != juce::File())
            t << "   [" << projectFile_.getFileName() << "]";
        if (rec_.modified() && has)
            t << txt("   (não salvo)");
    }
    info_.setText(t, juce::dontSendNotification);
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
    if (mode_ == Mode::Recording)
        stopRecording();
    else if (mode_ == Mode::Idle)
        withDiscardCheck([this] { startRecording(); });
}

void RecorderPage::startRecording() {
    stopPlayback();
    auto& eng = s_.engine();
    const int src = source_.getSelectedId() == 1 ? AudioEngine::kRecOriginal : AudioEngine::kRecOutput;
    if (!eng.startLongRecording(src)) {
        setStatus(txt("O áudio não está passando. Confira o microfone em Configurações (ou a luz de estado no Painel)."), true);
        return;
    }
    recordingRate_ = eng.sampleRate();
    rec_.reset({}, recordingRate_);
    lost_ = 0;
    view_.clearSelection();
    view_.setCursor(0);
    view_.setFollowEnd(true);
    view_.modelChanged();
    mode_ = Mode::Recording;
    projectFile_ = juce::File();
    startRecovery();
    if (src == AudioEngine::kRecOutput && eng.muted())
        setStatus(txt("Atenção: o MUDO está ligado, a gravação sairá em silêncio. Gravando…"), true);
    else
        setStatus(txt("Gravando… use as teclas ou os botões coloridos para marcar."));
    refreshUi();
}

void RecorderPage::drainRecording() {
    std::vector<float> tmp(16384);
    auto& buf = s_.engine().recordBuffer();
    for (;;) {
        const auto n = buf.read(tmp.data(), tmp.size(), &lost_);
        if (n == 0)
            break;
        rec_.append(tmp.data(), static_cast<std::int64_t>(n));
        if (recoveryOut_)
            recoveryOut_->write(tmp.data(), n * sizeof(float));
    }
    if (recoveryOut_)
        recoveryOut_->flush();
}

void RecorderPage::stopRecording() {
    s_.engine().stopLongRecording();
    drainRecording();
    recoveryOut_.reset(); // o arquivo de recuperação fica até o projeto ser salvo
    writeRecoveryMeta();
    mode_ = Mode::Idle;
    view_.setFollowEnd(false);
    view_.modelChanged();
    view_.zoomAll();
    view_.setCursor(0);
    juce::String msg = txt("Gravação pronta: ") + WaveformView::formatTime(rec_.seconds(), false) + ".";
    if (lost_ > 0)
        msg << txt(" Atenção: o computador travou por instantes e ") << secs(static_cast<double>(lost_) / recordingRate_)
            << txt(" de áudio foram perdidos.");
    setStatus(msg, lost_ > 0);
    refreshUi();
}

void RecorderPage::timerCallback() {
    if (mode_ == Mode::Recording) {
        drainRecording();
        if (std::abs(s_.engine().sampleRate() - recordingRate_) > 0.5) {
            stopRecording();
            setStatus(txt("O dispositivo mudou de taxa de amostragem: a gravação foi interrompida (o que já foi gravado está salvo na aba)."), true);
            return;
        }
        if (rec_.seconds() >= kMaxSeconds) {
            stopRecording();
            setStatus(txt("Limite de 30 minutos atingido: a gravação parou."), true);
            return;
        }
        view_.modelChanged();
        refreshUi();
    }
    const bool playing = s_.player().playing();
    if (playing) {
        const auto f = playStart_ + static_cast<std::int64_t>(s_.player().progress() * static_cast<double>(playLen_));
        view_.setPlayhead(f);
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
    if (rec_.frames() == 0)
        return;
    std::int64_t a = view_.cursor(), b = rec_.frames();
    if (view_.hasSelection()) {
        a = view_.selStart();
        b = view_.selEnd();
    } else if (a >= b - 1) {
        a = 0;
    }
    const auto n = static_cast<int>(b - a);
    juce::AudioBuffer<float> buf(1, n);
    std::memcpy(buf.getWritePointer(0), rec_.samples().data() + a, sizeof(float) * static_cast<std::size_t>(n));
    const auto err = s_.player().playBuffer(buf, rec_.sampleRate());
    if (err.isNotEmpty()) {
        setStatus(err, true);
        return;
    }
    playStart_ = a;
    playLen_ = n;
    wasPlaying_ = true;
    setStatus(txt("Tocando no fone do teste (nunca no cabo virtual)."));
    refreshUi();
}

void RecorderPage::stopPlayback() {
    if (s_.player().playing())
        s_.player().stop();
    view_.setPlayhead(-1);
    wasPlaying_ = false;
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
    ui::askText(this, txt("Ganho"), txt("Quantos dB somar (ou tirar, com sinal de menos)? Ex.: 6 ou -3,5. Vale para a seleção (ou a gravação toda)."),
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
void RecorderPage::addMarker(int category) {
    if (mode_ == Mode::Busy)
        return;
    int idx;
    if (mode_ == Mode::Recording) {
        drainRecording();
        idx = rec_.addLabel(rec_.frames(), rec_.frames(), category);
        writeRecoveryMeta();
    } else if (view_.hasSelection()) {
        idx = rec_.addLabel(view_.selStart(), view_.selEnd(), category);
    } else {
        idx = rec_.addLabel(view_.cursor(), view_.cursor(), category);
    }
    view_.setSelectedLabel(idx);
    refreshUi();
    labelList_.selectRow(idx, false, true);
    view_.repaint();
    setStatus(juce::String("Marcador \"") + vc::markerCategory(category).name + txt("\" adicionado. Duplo clique nele para escrever um texto."));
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
    int i = labelList_.getSelectedRow();
    if (i < 0)
        i = view_.selectedLabel();
    if (i < 0 || mode_ == Mode::Busy)
        return;
    if (rec_.removeLabel(i)) {
        view_.setSelectedLabel(-1);
        view_.modelChanged();
        refreshUi();
        setStatus(txt("Marcador removido (Ctrl+Z desfaz)."));
    }
}

void RecorderPage::editLabel(int index) {
    if (index < 0 || index >= static_cast<int>(rec_.labels().size()) || mode_ != Mode::Idle)
        return;
    const auto l = rec_.labels()[static_cast<std::size_t>(index)];
    const double sr = rec_.sampleRate();
    auto* w = new juce::AlertWindow(txt("Editar marcador"), txt("Início e fim em segundos (ou m:ss.mmm). Igual = marcador de ponto."),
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
                            self->labelList_.selectRow(index, true, true);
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
        error = txt("O áudio tem mais de 30 minutos; o limite do Gravador é 30 minutos.");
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
        stopPlayback();
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        if (mode_ == Mode::Idle && view_.hasSelection())
            doDelete();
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
        const auto ch = static_cast<juce::juce_wchar>(juce::CharacterFunctions::toLowerCase(static_cast<juce::juce_wchar>(key.getKeyCode())));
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
            if (ch == 'a' && rec_.frames() > 0) {
                view_.setSelection(0, rec_.frames());
                return true;
            }
        }
        return false;
    }
    if (!m.isAltDown()) {
        const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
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
    if (rec_.labels().empty() || mode_ != Mode::Idle)
        return;
    const auto dir = lastExportDir_.exists() ? lastExportDir_ : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    chooser_ = std::make_unique<juce::FileChooser>(txt("Salvar marcadores"), dir.getChildFile(baseFileName() + "-marcadores.txt"), "*.txt");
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
                                  self->setStatus(txt("Marcadores salvos: ") + f.getFullPathName());
                              else
                                  ui::showMessage("Marcadores", txt("Não consegui gravar o arquivo."), true);
                          });
}

void RecorderPage::loadLabelsText() {
    if (rec_.frames() == 0 || mode_ != Mode::Idle)
        return;
    chooser_ = std::make_unique<juce::FileChooser>(txt("Carregar marcadores"), lastExportDir_.exists() ? lastExportDir_ : juce::File(), "*.txt");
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
            ui::showMessage("Marcadores", txt("Não achei marcadores nesse arquivo (esperado: início, fim e texto separados por Tab, em segundos)."), true);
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
        regions += l.end > l.start ? 1 : 0;
    const bool hasSel = view_.hasSelection();

    auto* w = new juce::AlertWindow(txt("Exportar"), txt("Escolha o formato e o que exportar."), juce::MessageBoxIconType::NoIcon, this);
    juce::StringArray fmts;
    for (const auto& f : audioexport::formats())
        fmts.add(txt(f.label));
    w->addComboBox("fmt", fmts, "Formato");
    w->getComboBoxComponent("fmt")->setSelectedItemIndex(lastFormat_, juce::dontSendNotification);
    juce::StringArray scopes;
    std::vector<int> kinds; // 0 inteira, 1 seleção, 2 um arquivo por marcador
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
    w->addComboBox("scope", scopes, "O que exportar");
    w->getComboBoxComponent("scope")->setSelectedItemIndex(hasSel ? 1 : 0, juce::dontSendNotification);
    w->addComboBox("lab", {txt("Sem lista de marcadores"), txt("Incluir lista de marcadores (.txt)")}, "Marcadores");
    w->getComboBoxComponent("lab")->setSelectedItemIndex(rec_.labels().empty() ? 0 : 1, juce::dontSendNotification);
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
                           self->startExport(f, kinds[static_cast<std::size_t>(s)], lab);
                       }),
                       true);
}

void RecorderPage::startExport(int formatIndex, int kind, bool withLabels) {
    const auto& fi = audioexport::formats()[static_cast<std::size_t>(std::clamp(formatIndex, 0, static_cast<int>(audioexport::formats().size()) - 1))];
    lastFormat_ = formatIndex;
    const auto defDir = lastExportDir_.exists() ? lastExportDir_ : juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    juce::WeakReference<RecorderPage> weak(this);
    if (kind == 2) {
        chooser_ = std::make_unique<juce::FileChooser>(txt("Pasta para os arquivos dos marcadores"), defDir);
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [weak, formatIndex](const juce::FileChooser& fc) {
            auto* self = weak.get();
            const auto dir = fc.getResult();
            if (!self || dir == juce::File())
                return;
            self->lastExportDir_ = dir;
            const auto& fi2 = audioexport::formats()[static_cast<std::size_t>(formatIndex)];
            std::vector<std::pair<juce::File, std::pair<std::int64_t, std::int64_t>>> jobs;
            for (const auto& sl : vc::labelSlices(self->rec_.labels()))
                jobs.push_back({dir.getChildFile(AppState::fromUtf8(sl.name) + "." + fi2.ext).getNonexistentSibling(true), {sl.start, sl.end}});
            self->runExport(std::move(jobs), formatIndex, {});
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
                              self->runExport(std::move(jobs), formatIndex, std::move(texts));
                          });
}

void RecorderPage::runExport(std::vector<std::pair<juce::File, std::pair<std::int64_t, std::int64_t>>> jobs, int formatIndex,
                             std::vector<std::pair<juce::File, juce::String>> texts) {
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
    juce::Thread::launch([weak, jobs = std::move(jobs), texts = std::move(texts), fmt, base, sr] {
        vc::Status first = vc::Status::success();
        int done = 0;
        for (const auto& [file, range] : jobs) {
            const auto st = audioexport::write(file, base + range.first, range.second - range.first, sr, fmt);
            if (st)
                ++done;
            else if (first)
                first = st;
        }
        for (const auto& [file, text] : texts)
            file.replaceWithText(text, false, false, "\n");
        const auto lastFile = jobs.back().first;
        const auto n = static_cast<int>(jobs.size());
        juce::MessageManager::callAsync([weak, first, done, n, lastFile] {
            auto* self = weak.get();
            if (!self)
                return;
            self->mode_ = Mode::Idle;
            self->refreshUi();
            if (!first) {
                self->setStatus(txt("Falha ao exportar: ") + AppState::fromUtf8(first.message), true);
                ui::showMessage("Exportar", AppState::fromUtf8(first.message), true);
            } else if (n == 1) {
                self->setStatus(txt("Exportado: ") + lastFile.getFullPathName() + " (" + juce::File::descriptionOfSizeInBytes(lastFile.getSize()) + ")");
            } else {
                self->setStatus(juce::String(done) + txt(" arquivos exportados em ") + lastFile.getParentDirectory().getFullPathName());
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
        ui::showMessage("Salvar projeto", AppState::fromUtf8(st.message), true);
        return;
    }
    rec_.markSaved();
    projectFile_ = file;
    clearRecovery();
    refreshUi();
    setStatus(txt("Projeto salvo: ") + file.getFullPathName() + txt(" (guarda o áudio sem perda e os marcadores)."));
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
    chooser_ = std::make_unique<juce::FileChooser>(txt("Salvar projeto"), dir.getChildFile(baseFileName() + vc::kProjectExtension),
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
        chooser_ = std::make_unique<juce::FileChooser>(txt("Abrir projeto"), lastDir_.exists() ? lastDir_ : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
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
                ui::showMessage("Abrir projeto", AppState::fromUtf8(st.message), true);
                return;
            }
            self->projectFile_ = f;
            self->clearRecovery();
            self->afterLoad(txt("Projeto aberto: ") + f.getFileName());
        });
    });
}

void RecorderPage::revertProject() {
    if (!projectFile_.existsAsFile() || mode_ != Mode::Idle)
        return;
    ui::confirm("Reverter", txt("Descartar todas as mudanças feitas desde o último salvamento e voltar ao projeto salvo?"), [this] {
        const auto st = vc::loadProject(AppState::toPath(projectFile_), rec_);
        if (!st) {
            ui::showMessage("Reverter", AppState::fromUtf8(st.message), true);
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
        ls.push_back({{"start", l.start}, {"end", l.end}, {"category", l.category}, {"text", l.text}});
    j["labels"] = std::move(ls);
    recoveryDir().getChildFile("gravando.json").replaceWithText(juce::String::fromUTF8(j.dump().c_str()), false, false, "\n");
}

void RecorderPage::startRecovery() {
    clearRecovery();
    recoveryDir().createDirectory();
    recoveryOut_ = std::make_unique<juce::FileOutputStream>(recoveryDir().getChildFile("gravando.f32"));
    if (!recoveryOut_->openedOk())
        recoveryOut_.reset(); // sem recuperação, mas a gravação segue normal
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
            labels.push_back(std::move(l));
        }
    } catch (const std::exception&) {
    }
    if (!(sr >= 8000.0 && sr <= 384000.0))
        sr = 48000.0;
    const double seconds = static_cast<double>(bytes / 4) / sr;
    ui::confirm(txt("Recuperar gravação"),
                txt("O Sucuzinho foi fechado com uma gravação que não foi salva (") + WaveformView::formatTime(seconds, false) +
                    txt("). Quer recuperá-la agora?"),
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
                    self->afterLoad(txt("Gravação recuperada. Salve o projeto (Ctrl+S) para não perder de novo."));
                });
}
