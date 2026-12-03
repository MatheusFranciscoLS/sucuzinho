#pragma once
// Barra de nível horizontal (-60 dB a 0 dB) com pico e RMS. Recebe valores pela thread de mensagens.
#include <juce_gui_basics/juce_gui_basics.h>
#include <vc_dsp/LevelMeter.h>

#include <algorithm>

class LevelMeterView final : public juce::Component {
public:
    explicit LevelMeterView(juce::String label) : label_(std::move(label)) {}

    // Chamado ~30x/s. Queda suave para a barra não piscar.
    void update(vc::Levels lv) {
        peak_ = std::max(lv.peak, peak_ * 0.85f);
        rms_ = std::max(lv.rms, rms_ * 0.85f);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        auto text = r.removeFromLeft(70.0f);
        auto value = r.removeFromRight(80.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(14.0f));
        g.drawText(label_, text, juce::Justification::centredLeft);

        g.setColour(juce::Colour(0xff202428));
        g.fillRoundedRectangle(r, 3.0f);

        const auto toX = [&](float gain) {
            const float db = vc::gainToDecibels(gain);
            const float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
            return r.getX() + norm * r.getWidth();
        };
        const float peakDb = vc::gainToDecibels(peak_);
        const auto colour = peakDb > -3.0f ? juce::Colours::red
                            : peakDb > -12.0f ? juce::Colours::yellow
                                              : juce::Colour(0xff35c46a);
        g.setColour(colour.withAlpha(0.55f));
        g.fillRect(juce::Rectangle<float>(r.getX(), r.getY(), toX(peak_) - r.getX(), r.getHeight()));
        g.setColour(colour);
        g.fillRect(juce::Rectangle<float>(r.getX(), r.getY(), toX(rms_) - r.getX(), r.getHeight()));

        g.setColour(juce::Colours::white);
        g.drawText(peakDb <= vc::kMinDecibels ? juce::String("-inf dB") : juce::String(peakDb, 1) + " dB", value,
                   juce::Justification::centredRight);
    }

private:
    juce::String label_;
    float peak_ = 0.0f, rms_ = 0.0f;
};
