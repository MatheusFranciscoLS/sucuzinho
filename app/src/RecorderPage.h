#pragma once
// Aba Gravador: grava a voz (a que sai para o Discord ou a original), edita (cortar, apagar, silenciar, fade, ganho,
// normalizar, aplicar preset), marca trechos com as 16 categorias coloridas e exporta. A lógica de edição, desfazer
// e marcadores está em vc_core (Recording); aqui fica só a interface.
#include "AppState.h"
#include "Hotkeys.h"
#include "VoiceGrid.h"
#include "Ui.h"
#include "WaveformView.h"

#include <vc_core/RecorderGuards.h>
#include <vc_core/Recording.h>

#include <algorithm>
#include <functional>
#include <memory>

// Lista de vozes que aceita arrastar uma voz para outra posição.
class TakeListBox final : public juce::ListBox, public juce::DragAndDropTarget {
public:
    std::function<void(int from, int to)> onMove;
    bool isInterestedInDragSource(const SourceDetails& d) override { return d.description.toString().startsWith("voz:"); }
    void itemDropped(const SourceDetails& d) override {
        const int from = d.description.toString().fromFirstOccurrenceOf("voz:", false, false).getIntValue();
        const int ins = getInsertionIndexForPosition(d.localPosition.x, d.localPosition.y);
        const int to = ins > from ? ins - 1 : ins;
        if (onMove && to != from)
            onMove(from, std::clamp(to, 0, std::max(0, (getListBoxModel() ? getListBoxModel()->getNumRows() : 0) - 1)));
    }
};

class RecorderPage final : public juce::Component, private juce::Timer {
public:
    RecorderPage(AppState& state, Hotkeys& hotkeys);
    ~RecorderPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void paintOverChildren(juce::Graphics&) override;
    bool keyPressed(const juce::KeyPress&) override;

    // Atalho global de marcador: só vale gravando. true se o marcador foi colocado.
    bool markerFromHotkey(int category, const juce::String& comboText);
    // Para o modo compacto
    bool isRecording() const { return mode_ == Mode::Recording; }
    void toggleRecordFromOutside() { toggleRecord(); }
    juce::String liveSummary() const;
    float livePeak() const { return livePeak_; }
    float liveRms() const { return liveRms_; }
    const juce::String& lastToast() const { return toastText_; }
    std::function<void()> onCompactClosed;

    // Só para autotestes e capturas de tela: monta 3 vozes (normal, estourada, baixa) sem gravar nada de verdade.
    void loadDemoForSelfTest();

    // true se há gravação com mudanças ainda não salvas (para avisar antes de fechar)
    bool hasUnsaved() const { return rec_.frames() > 0 && rec_.modified(); }

private:
    // ---- estado
    enum class Mode { Idle, Recording, Busy };
    void timerCallback() override;
    void refreshUi();
    void setStatus(const juce::String& text, bool warn = false);
    void commit(bool changed, const juce::String& message);

    // ---- gravar / tocar
    void toggleRecord();
    void startRecording();
    void stopRecording();
    void drainRecording();
    void togglePlay();
    void stopPlayback();

    // ---- edição
    bool needSelection();
    std::pair<std::int64_t, std::int64_t> rangeOrAll() const;
    void doCut(), doCopy(), doPaste(), doDelete(), doSilence(), doTrim();
    void doFade(bool in), doGain(), doNormalize(), doReverse(), doApplyPreset();
    void finishApply(std::int64_t a, std::int64_t b, bool atEnd, juce::AudioBuffer<float> out);
    void doUndo(), doRedo();
    void startPlayback();
    void setLoop(bool on);
    void doRamp(), doDeclick(), doSplitTake(), doSelectByTime(), showEditKeys();
    void moveCursorBy(double seconds, bool extend);
    void jumpToMarker(int direction);
    // regravar só um trecho dentro da gravação (punch and roll)
    void startPunch();
    void beginPunchRecording();
    void cancelPreroll();
    void finishPunch();
    bool toPending() const { return retakeIndex_ >= 0 || punchActive_; } // o que se grava espera em pending_ até confirmar

    // ---- marcadores
    bool addMarker(int category, const juce::String& via = {});
    void showToast(const juce::String& text, juce::Colour c);
    void openMarkerKeys();
    void openCompact();
    void checkDisk(bool atStart);
    void moreMenu();
    void fileMenu();
    void editLabel(int index);
    void labelMenu(int index, juce::Point<int> screenPos);
    void applyHandle(HandleKind k, int takeIndex, double value);
    struct LastHandle { HandleKind kind = HandleKind::None; int takeId = 0; std::size_t pos = 0; } lastHandle_;
    void waveRightClick(std::int64_t frame, juce::Point<int> screenPos);
    int rightClickAction() const; // 0 apagar a voz, 1 menu, 2 só selecionar, 3 nada
    void setRightClickAction(int a);
    bool voiceClickSync_ = false; // seleção vinda do clique na onda: não rolar a tela
    void removeSelectedLabel();
    void pickLabel(int index);
    int selectedLabelIndex() const; // índice em rec_.labels() do marcador escolhido na lista, ou -1
    void selectLabel(int labelIndex);
    void rebuildSideLists();
    void setSideTab(int tab);

    // ---- takes e vozes
    int selectedTake() const;
    void pickTake(int takeIndex);
    void moveSelectedTake(int delta);
    void deleteSelectedTake();
    void renameSelectedTake();
    void startRetake();
    void finishRetake();
    void doLoudness(), doDenoise(), doSilences();
    void markSync();
    void exportResolve();
    void runResolveDelivery(const juce::File& parent, const juce::String& name);
    template <typename Fn> void runBusy(const juce::String& text, Fn&& fn);
    void refreshVoices();

    // ---- arquivos
    void newRecording();
    void openAudio();
    void openProject();
    void saveProject(bool saveAs);
    void writeProject(const juce::File& file);
    void revertProject();
    void afterLoad(const juce::String& message);
    void doExport();
    void startExport(int formatIndex, int kind, bool withLabels);
    void runExport(std::vector<std::pair<juce::File, std::pair<std::int64_t, std::int64_t>>> jobs, int formatIndex,
                   std::vector<std::pair<juce::File, juce::String>> texts, double outRate = 0.0);
    void saveLabelsText();
    void loadLabelsText();
    juce::String labelsTextFor(std::int64_t a, std::int64_t b) const;
    juce::String baseFileName() const;
    // recuperação: a gravação em andamento vai sendo guardada em disco, para não se perder se o programa fechar
    static juce::File recoveryDir();
    void startRecovery();
    void writeRecoveryMeta();
    void clearRecovery();
    void checkRecovery();
    void withDiscardCheck(std::function<void()> then);
    static bool loadAudioMono(const juce::File& file, std::vector<float>& mono, double& sampleRate, juce::String& error);

    struct LabelList;
    struct TakeList;

    AppState& s_;
    vc::Recording rec_;
    WaveformView view_{rec_};
    OverviewStrip overview_{rec_, view_};
    std::unique_ptr<LabelList> labelModel_;
    juce::ListBox labelList_;
    std::vector<int> markerRows_; // linha da lista de marcadores -> índice em rec_.labels() (takes ficam de fora)
    std::unique_ptr<TakeList> takeModel_;
    TakeListBox takeList_;
    VoiceGrid voiceGrid_{s_.lib()};
    juce::Viewport voiceView_;
    juce::ComboBox voiceFolder_;
    juce::TextButton voiceNewFolder_{juce::String::fromUTF8("+ Pasta")}, voiceSaveHere_{juce::String::fromUTF8("Salvar aqui")};
    std::vector<std::string> voiceFolders_; // pasta de cada item do combo (índice = id - 10); "" = todas, "*" = favoritas
    std::string voiceFolderFilter_;
    juce::TextEditor voiceSearch_;
    void voiceMenu(const std::string& id, juce::Point<int> screenPos);
    void pasteVoiceImage(const std::string& id);
    void saveVoiceHere();
    void newVoiceFolder();
    juce::TextButton tabTakes_{"Takes"}, tabMarks_{"Marcadores"}, tabVoices_{"Vozes"}, takeBack_{juce::String::fromUTF8("Para trás")},
        takeFwd_{"Para frente"}, takeDelete_{"Apagar voz"},
        takeRetake_{juce::String::fromUTF8("Regravar voz")}, takeRename_{"Dar nome"};
    int sideTab_ = 0, seenApplied_ = -1; // 0 takes, 1 marcadores, 2 vozes
    std::int64_t takeStart_ = 0;         // início do take que está sendo gravado
    float livePeak_ = 0.0f;              // pico recente da gravação em andamento (0..1), para o indicador de sinal
    double silentSecs_ = 0.0;            // há quanto tempo a gravação está sem sinal
    vc::OutageWatch outage_{1.5};        // motor de áudio parado durante a gravação
    // Estouro por voz, calculado sob demanda e descartado a cada refreshUi() (qualquer edição passa por lá).
    struct ClipCache {
        bool valid = false;
        std::vector<vc::ClipStats> stats; // uma por voz, na ordem
    };
    mutable ClipCache clipCache_;
    vc::ClipStats takeClipStats(int row) const;
    juce::TextButton labelsMenu_{juce::String::fromUTF8("Marcadores ▾")}, more_{juce::String::fromUTF8("Mais ▾")}, compact_{"Modo compacto"};
    juce::Label toast_, dirty_;
    juce::String toastText_;
    double toastLeft_ = 0.0, diskIn_ = 0.0;
    float liveRms_ = 0.0f;
    vc::DiskLevel diskShown_ = vc::DiskLevel::Ok;
    juce::Rectangle<int> meterArea_, transportArea_, toolArea_; // 1.3: cartão de transporte e linha de ferramentas
    std::vector<int> toolSeparators_;                           // x dos traços entre grupos de ferramentas
    juce::Label timeBig_;                                       // tempo grande (cursor, reprodução ou gravação)
    juce::TextButton file_{juce::String::fromUTF8("Arquivo ▾")};
    Hotkeys& hk_;
    juce::TooltipWindow tooltip_{this, 500};
    struct CompactWindow;
    std::unique_ptr<CompactWindow> compactWin_;
    juce::Label info_, status_, listTitle_, markTitle_;
    juce::TextButton record_{juce::String::fromUTF8("● Gravar")}, play_{juce::String::fromUTF8("▶ Reproduzir")},
        loopBtn_{"Repetir"}, punchBtn_{"Regravar trecho"};
    juce::ComboBox source_;
    juce::TextButton undo_{juce::String::fromUTF8("↶ Desfazer")}, redo_{juce::String::fromUTF8("↷ Refazer")},
        cut_{"Cortar"}, copy_{"Copiar"}, paste_{"Colar"}, delete_{"Apagar"}, silence_{"Silenciar"},
        trim_{juce::String::fromUTF8("Manter só a seleção")}, fadeIn_{"Fade in"}, fadeOut_{"Fade out"},
        gain_{juce::String::fromUTF8("Ganho…")}, normalize_{"Normalizar"}, reverse_{"Inverter"},
        applyPreset_{juce::String::fromUTF8("Aplicar preset ativo")}, zoomIn_{"Zoom +"}, zoomOut_{"Zoom -"},
        zoomAll_{"Tudo"}, zoomSel_{juce::String::fromUTF8("Seleção")}, new_{"Novo"},
        openAudio_{juce::String::fromUTF8("Abrir áudio…")},
        openProject_{juce::String::fromUTF8("Abrir sessão…")}, save_{juce::String::fromUTF8("Salvar sessão")},
        saveAs_{juce::String::fromUTF8("Salvar sessão como…")}, revert_{juce::String::fromUTF8("Restaurar versão salva")}, export_{juce::String::fromUTF8("Exportar áudio…")},
        resolve_{juce::String::fromUTF8("Gerar pacote para o Resolve…")},
        labelEdit_{juce::String::fromUTF8("Editar…")},
        labelRemove_{"Remover"};
    juce::OwnedArray<juce::TextButton> markButtons_;
    std::vector<juce::TextButton*> toolbarButtons_;
    std::vector<float> clipboard_;
    std::unique_ptr<juce::FileChooser> chooser_;
    Mode mode_ = Mode::Idle;
    double recordingRate_ = 48000.0;
    std::uint64_t lost_ = 0;
    std::int64_t playStart_ = 0, playLen_ = 0;
    bool wasPlaying_ = false;
    juce::File lastDir_, lastExportDir_, projectFile_;
    std::unique_ptr<juce::FileOutputStream> recoveryOut_;
    int lastFormat_ = 0;
    int layoutKey_ = -1;
    int lastRate_ = 0;                    // 0 = taxa da sessão, 1 = 48 kHz (exportar áudio)
    int retakeIndex_ = -1;                // >= 0: regravando essa voz (o áudio novo espera em pending_ até confirmar)
    std::vector<float> pending_;
    bool loopOn_ = false, loopPlaying_ = false;   // repetir a seleção (ou tudo) até parar
    bool prerollWaiting_ = false, punchActive_ = false; // regravar trecho: ouvindo o que vem antes / gravando
    std::int64_t punchA_ = 0, punchB_ = -1;       // trecho a trocar (B = -1: sobrescreve a partir de A pelo tempo gravado)
    int resolveFps_ = 1;                  // índice em vc::frameRates()
    juce::String resolveStart_{"01:00:00:00"};

    JUCE_DECLARE_WEAK_REFERENCEABLE(RecorderPage)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RecorderPage)
};
