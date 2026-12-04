#pragma once
// Aba Gravador: grava a voz (a que sai para o Discord ou a original), edita (cortar, apagar, silenciar, fade, ganho,
// normalizar, aplicar preset), marca trechos com as 16 categorias coloridas e exporta. A lógica de edição, desfazer
// e marcadores está em vc_core (Recording); aqui fica só a interface.
#include "AppState.h"
#include "Ui.h"
#include "WaveformView.h"

#include <vc_core/Recording.h>

#include <memory>

class RecorderPage final : public juce::Component, private juce::Timer {
public:
    explicit RecorderPage(AppState& state);
    ~RecorderPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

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

    // ---- marcadores
    void addMarker(int category);
    void editLabel(int index);
    void labelMenu(int index, juce::Point<int> screenPos);
    void removeSelectedLabel();
    void pickLabel(int index);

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
                   std::vector<std::pair<juce::File, juce::String>> texts);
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

    AppState& s_;
    vc::Recording rec_;
    WaveformView view_{rec_};
    std::unique_ptr<LabelList> labelModel_;
    juce::ListBox labelList_;
    juce::Label info_, status_, listTitle_, markTitle_;
    juce::TextButton record_{juce::String::fromUTF8("● Gravar")}, play_{juce::String::fromUTF8("▶ Tocar")};
    juce::ComboBox source_;
    juce::TextButton undo_{juce::String::fromUTF8("↶ Desfazer")}, redo_{juce::String::fromUTF8("↷ Refazer")},
        cut_{"Cortar"}, copy_{"Copiar"}, paste_{"Colar"}, delete_{"Apagar"}, silence_{"Silenciar"},
        trim_{juce::String::fromUTF8("Manter só a seleção")}, fadeIn_{"Fade in"}, fadeOut_{"Fade out"},
        gain_{juce::String::fromUTF8("Ganho…")}, normalize_{"Normalizar"}, reverse_{"Inverter"},
        applyPreset_{juce::String::fromUTF8("Aplicar preset ativo")}, zoomIn_{"Zoom +"}, zoomOut_{"Zoom -"},
        zoomAll_{"Tudo"}, zoomSel_{juce::String::fromUTF8("Seleção")}, new_{"Novo"},
        openAudio_{juce::String::fromUTF8("Abrir áudio…")},
        openProject_{juce::String::fromUTF8("Abrir projeto…")}, save_{"Salvar projeto"},
        saveAs_{juce::String::fromUTF8("Salvar como…")}, revert_{"Reverter"}, export_{juce::String::fromUTF8("Exportar…")},
        labelsSave_{juce::String::fromUTF8("Salvar marcadores")},
        labelsLoad_{juce::String::fromUTF8("Carregar marcadores")}, labelEdit_{juce::String::fromUTF8("Editar…")},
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

    JUCE_DECLARE_WEAK_REFERENCEABLE(RecorderPage)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RecorderPage)
};
