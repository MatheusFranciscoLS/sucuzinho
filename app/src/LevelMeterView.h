#pragma once
// Medidor de nível horizontal (-60 dB a 0 dB): barra RMS com degradê verde/amarelo/vermelho, pico com queda suave,
// traço de pico retido (~1,2 s), marcas de dB e aviso de estouro (>= -0,5 dB) que fica aceso por 1,5 s.
// Recebe valores pela thread de mensagens.
#include "Ui.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <vc_dsp/LevelMeter.h>

#include <algorithm>

class LevelMeterView final : public juce::Component {
public:
    explicit LevelMeterView(juce::String label) : label_(std::move(label)) {
        setInterceptsMouseClicks(false, false);
    }

    // Chamado ~30x/s. Queda suave para a barra não piscar.
    void update(vc::Levels lv) {
        const auto now = juce::Time::getMillisecondCounter();
        peak_ = std::max(lv.peak, peak_ * 0.85f);
        rms_ = std::max(lv.rms, rms_ * 0.85f);
        if (lv.peak >= hold_ || now - holdSince_ > 1200) {
            hold_ = lv.peak;
            holdSince_ = now;
        }
        if (vc::gainToDecibels(lv.peak) >= -0.5f)
            clipSince_ = now;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        auto text = r.removeFromLeft(70.0f);
        auto value = r.removeFromRight(80.0f);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(label_, text, juce::Justification::centredLeft);

        const auto track = r.withSizeKeepingCentre(r.getWidth(), std::min(r.getHeight(), 12.0f));
        g.setColour(juce::Colour(0xff0e1013));
        g.fillRoundedRectangle(track, 3.0f);

        const auto toX = [&](float gain) {
            const float db = vc::gainToDecibels(gain);
            const float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
            return track.getX() + norm * track.getWidth();
        };

        // Degradê fixo na régua de dB: verde até -18, amarelo até -6, vermelho perto de 0.
        juce::ColourGradient grad(juce::Colour(0xff3ccf7a), track.getX(), 0.0f, juce::Colour(0xffff4d4d),
                                  track.getRight(), 0.0f, false);
        grad.addColour(0.60, juce::Colour(0xff3ccf7a));  // -24 dB
        grad.addColour(0.80, juce::Colour(0xffe8d44d));  // -12 dB
        grad.addColour(0.93, juce::Colour(0xffff9f43));  //  -4 dB
        g.saveState();
        juce::Path clip;
        clip.addRoundedRectangle(track, 3.0f);
        g.reduceClipRegion(clip);
        g.setGradientFill(grad);
        g.setOpacity(0.35f);
        g.fillRect(juce::Rectangle<float>(track.getX(), track.getY(), toX(peak_) - track.getX(), track.getHeight()));
        g.setGradientFill(grad);
        g.fillRect(juce::Rectangle<float>(track.getX(), track.getY(), toX(rms_) - track.getX(), track.getHeight()));
        g.restoreState();

        // marcas de dB
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        for (const float db : {-48.0f, -36.0f, -24.0f, -12.0f, -6.0f}) {
            const float x = track.getX() + (db + 60.0f) / 60.0f * track.getWidth();
            g.fillRect(x, track.getY(), 1.0f, track.getHeight());
        }

        // pico retido
        const auto now = juce::Time::getMillisecondCounter();
        if (hold_ > 0.0005f && now - holdSince_ <= 1200) {
            g.setColour(juce::Colours::white.withAlpha(0.9f));
            g.fillRect(toX(hold_) - 1.0f, track.getY() - 1.0f, 2.0f, track.getHeight() + 2.0f);
        }

        const bool clipped = now - clipSince_ < 1500 && clipSince_ != 0;
        const float peakDb = vc::gainToDecibels(peak_);
        g.setColour(clipped ? juce::Colour(0xffff4d4d) : juce::Colours::white);
        g.setFont(juce::FontOptions(13.0f, clipped ? juce::Font::bold : juce::Font::plain));
        g.drawText(clipped ? juce::String("ESTOUROU")
                           : (peakDb <= vc::kMinDecibels ? juce::String("-inf dB") : juce::String(peakDb, 1) + " dB"),
                   value, juce::Justification::centredRight);
    }

private:
    juce::String label_;
    float peak_ = 0.0f, rms_ = 0.0f, hold_ = 0.0f;
    juce::uint32 holdSince_ = 0, clipSince_ = 0;
};
