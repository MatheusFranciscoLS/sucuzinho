#pragma once
// Forma de onda da gravação com régua de tempo, faixa de marcadores coloridos (como a "trilha de rótulos" do Audacity),
// cursor, seleção, cabeça de reprodução, zoom (Ctrl+roda) e rolagem. Só desenha e avisa; quem edita é a Recording.
#include "Ui.h"

#include <vc_core/Recording.h>

#include <functional>
#include <map>

// Alças da voz selecionada (como o fade e o volume do clipe no DaVinci Resolve e no Premiere).
enum class HandleKind { None, FadeIn, FadeOut, Gain };

class WaveformView final : public juce::Component, private juce::ScrollBar::Listener {
public:
    explicit WaveformView(vc::Recording& rec);

    static juce::String formatTime(double seconds, bool withMillis = true); // 1:05.230

    // cursor e seleção, em amostras
    std::int64_t cursor() const noexcept { return cursor_; }
    void setCursor(std::int64_t f);
    bool hasSelection() const noexcept { return selB_ > selA_; }
    std::int64_t selStart() const noexcept { return selA_; }
    std::int64_t selEnd() const noexcept { return selB_; }
    void setSelection(std::int64_t a, std::int64_t b);
    void clearSelection();
    void setPlayhead(std::int64_t f); // -1 = escondida
    void setFollowEnd(bool on) noexcept { follow_ = on; }
    int selectedLabel() const noexcept { return selLabel_; }
    void setSelectedLabel(int i);

    // Alças: ao soltar, avisa o tipo, a voz (índice 0-based), e o valor (fades em amostras; ganho em dB). Quem aplica é a tela.
    std::function<void(HandleKind, int, double)> onHandleEdit;
    // Valores mostrados nas alças (o que já foi aplicado), por identificador da voz. Limpos quando o áudio muda por outro caminho.
    void setHandleValue(int takeId, HandleKind k, double value);
    void clearHandleValues() { hv_.clear(); repaint(); }

    // janela visível, em amostras (para a faixa de visão geral)
    std::int64_t viewStart() const noexcept { return scroll_; }
    std::int64_t viewLength() const noexcept { return visibleFrames(); }
    void setViewStart(std::int64_t f);
    std::int64_t playhead() const noexcept { return play_; }

    void zoomAll();
    void zoomSelection();
    void zoomBy(double factor, std::int64_t aroundFrame);
    void scrollToFrame(std::int64_t f); // deixa o ponto visível
    void modelChanged(bool keepHandles = false); // a gravação mudou (edição ou mais áudio)

    std::function<void()> onViewChanged;                     // cursor/seleção mudaram
    std::function<void(int)> onLabelClicked;                 // clique no marcador
    std::function<void(int)> onLabelEdit;                    // duplo clique
    std::function<void(int, juce::Point<int>)> onLabelMenu;  // botão direito
    std::function<void(int)> onVoiceClicked;                 // clique simples numa voz (índice 0-based entre as vozes)
    std::function<void(std::int64_t, juce::Point<int>)> onWaveMenu; // botão direito na onda: amostra clicada e posição na tela

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int kRuler = 22, kLabels = 30, kBar = 12;
    void scrollBarMoved(juce::ScrollBar*, double newStart) override;
    juce::Rectangle<int> waveArea() const;
    std::int64_t xToFrame(int x) const;
    int frameToX(std::int64_t f) const;
    std::int64_t visibleFrames() const;
    void clampScroll();
    void updateScrollBar();
    int labelAtPoint(juce::Point<int> p) const;
    // voz inteira selecionada (a seleção é exatamente uma voz)?
    bool selectedVoice(vc::Label& out, int& index) const;
    juce::Rectangle<int> handleRect(HandleKind k, const vc::Label& t, double fadeIn, double fadeOut, double gainDb) const;
    bool tryStartHandle(juce::Point<int> p);
    struct HVals { double fadeIn = 0, fadeOut = 0, gain = 0; };
    std::map<int, HVals> hv_;
    HandleKind hk_ = HandleKind::None;
    HVals hdrag_;
    int hdragIndex_ = -1, hdragId_ = 0;
    std::int64_t hdragLen_ = 0, hdragStart_ = 0;
    int hdragY0_ = 0;
    double hdragGain0_ = 0;
    void notify();

    vc::Recording& rec_;
    juce::ScrollBar bar_{false};
    double fpp_ = 600.0; // amostras por pixel
    std::int64_t scroll_ = 0, cursor_ = 0, selA_ = 0, selB_ = 0, anchor_ = 0, play_ = -1;
    int selLabel_ = -1;
    bool follow_ = false, dragging_ = false;
};

// Visão geral da trilha inteira, logo abaixo da onda: mostra todas as vozes, marcadores, seleção e a janela que a onda de
// cima está mostrando. Arrastar o retângulo da janela rola a onda; arrastar fora dele seleciona aquele trecho; um clique
// leva a janela até lá. Serve para achar um erro na trilha toda sem rolar.
class OverviewStrip final : public juce::Component, private juce::Timer {
public:
    OverviewStrip(vc::Recording& rec, WaveformView& view);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    std::int64_t xToFrame(int x) const;
    int frameToX(std::int64_t f) const;
    juce::Rectangle<int> windowRect() const;
    vc::Recording& rec_;
    WaveformView& view_;
    enum class Mode { None, Pan, Select } mode_ = Mode::None;
    std::int64_t anchor_ = 0, panOffset_ = 0;
    bool moved_ = false;
    std::int64_t lastKey_[6] = {};
};
