#pragma once
// Aparência do app (1.3, "Signal Studio"): tema escuro roxo com destaque menta, vetorial e plano.
// Fontes embutidas: Manrope (texto) e JetBrains Mono (números); reserva: Segoe UI do Windows.
#include "Ui.h"

#include <juce_gui_basics/juce_gui_basics.h>

class VcLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    VcLookAndFeel();

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour& background, bool highlighted,
                              bool down) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minPos,
                          float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius(juce::Slider&) override { return 7; }
    void drawComboBox(juce::Graphics&, int width, int height, bool isDown, int bx, int by, int bw, int bh,
                      juce::ComboBox&) override;
    void drawTabButton(juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
    void drawTabAreaBehindFrontButton(juce::TabbedButtonBar&, juce::Graphics&, int w, int h) override;
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool vertical,
                       int thumbStart, int thumbSize, bool mouseOver, bool mouseDown) override;
    int getDefaultScrollbarWidth() override { return 10; }
    void drawProgressBar(juce::Graphics&, juce::ProgressBar&, int width, int height, double progress,
                         const juce::String& textToShow) override;
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font&) override;

private:
    juce::Typeface::Ptr sans_, sansBold_, mono_;
};
