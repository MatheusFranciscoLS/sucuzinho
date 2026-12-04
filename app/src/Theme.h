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
    // Caixas de diálogo (1.3): cartão arredondado, ícone pequeno colorido e o primeiro botão em menta.
    void drawAlertBox(juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    int getAlertWindowButtonHeight() override { return 34; }
    juce::Font getAlertWindowTitleFont() override { return juce::Font(juce::FontOptions(17.0f, juce::Font::bold)); }
    juce::Font getAlertWindowMessageFont() override { return juce::Font(juce::FontOptions(14.0f)); }
    juce::Font getAlertWindowFont() override { return juce::Font(juce::FontOptions(14.0f)); }

private:
    juce::Typeface::Ptr sans_, sansBold_, mono_;
};
