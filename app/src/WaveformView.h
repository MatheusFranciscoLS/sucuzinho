#pragma once
// Forma de onda da gravação com régua de tempo, faixa de marcadores coloridos (como a "trilha de rótulos" do Audacity),
// cursor, seleção, cabeça de reprodução, zoom (Ctrl+roda) e rolagem. Só desenha e avisa; quem edita é a Recording.
#include "Ui.h"

#include <vc_core/Recording.h>

#include <functional>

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

    void zoomAll();
    void zoomSelection();
    void zoomBy(double factor, std::int64_t aroundFrame);
    void scrollToFrame(std::int64_t f); // deixa o ponto visível
    void modelChanged();                 // a gravação mudou (edição ou mais áudio)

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
    void notify();

    vc::Recording& rec_;
    juce::ScrollBar bar_{false};
    double fpp_ = 600.0; // amostras por pixel
    std::int64_t scroll_ = 0, cursor_ = 0, selA_ = 0, selB_ = 0, anchor_ = 0, play_ = -1;
    int selLabel_ = -1;
    bool follow_ = false, dragging_ = false;
};
