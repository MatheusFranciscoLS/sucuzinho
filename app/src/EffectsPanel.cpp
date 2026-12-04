#include "EffectsPanel.h"

#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace {
// Opções legíveis dos parâmetros discretos (valor 0, 1, 2...).
juce::StringArray optionNames(const char* effectId, const char* paramId) {
    const juce::String e(effectId), p(paramId);
    if (p == "keep")
        return {txt("Não"), "Sim"};
    if (e == "distortion" && p == "type")
        return {txt("Suave (arredondada)"), txt("Dura (corte)"), txt("Dobra (wavefold)")};
    if (e == "modulation" && p == "type")
        return {txt("Anel (voz de robô)"), txt("Tremolo (volume oscilando)")};
    return {};
}
} // namespace

EffectsPanel::EffectsPanel(vc::EffectChain& chain) : chain_(chain) {
    for (int id : vc::EffectChain::defaultOrder()) {
        auto& fx = chain_.effect(id);
        Section s;
        s.id = id;

        s.toggle = std::make_unique<juce::ToggleButton>(txt(fx.name()));
        s.toggle->setToggleState(chain_.isEnabled(id), juce::dontSendNotification);
        s.toggle->getProperties().set("vcBold", true);
        s.toggle->setTooltip(txt("Liga ou desliga este efeito. Desligado, o cartão fica recolhido."));
        s.toggle->onClick = [this, id, t = s.toggle.get()] {
            chain_.setEnabled(id, t->getToggleState());
            layout();
        };
        addAndMakeVisible(*s.toggle);

        s.reset = std::make_unique<juce::TextButton>(txt("Padrão"));
        s.reset->setTooltip(txt("Volta os ajustes deste efeito para os valores originais"));
        s.reset->onClick = [this, id] {
            chain_.effect(id).resetParams();
            for (auto& sec : sections_)
                if (sec.id == id)
                    for (int p = 0; p < chain_.effect(id).numParams(); ++p)
                        sec.rows[static_cast<size_t>(p)].setValue(chain_.effect(id).paramInfo(p).def);
        };
        addAndMakeVisible(*s.reset);

        s.up = std::make_unique<juce::TextButton>(txt("▲"));
        s.up->setTooltip(txt("Processar antes (sobe na ordem dos efeitos)"));
        s.up->onClick = [this, id] { move(id, -1); };
        addAndMakeVisible(*s.up);
        s.down = std::make_unique<juce::TextButton>(txt("▼"));
        s.down->setTooltip(txt("Processar depois (desce na ordem dos efeitos)"));
        s.down->onClick = [this, id] { move(id, +1); };
        addAndMakeVisible(*s.down);

        for (int p = 0; p < fx.numParams(); ++p) {
            const auto& info = fx.paramInfo(p);
            Row r;
            r.label = std::make_unique<juce::Label>();
            const auto options = optionNames(fx.id(), info.id);
            r.label->setText(options.isEmpty() ? txt(info.name) : txt(info.name).upToFirstOccurrenceOf(" (", false, false),
                             juce::dontSendNotification);
            r.label->setFont(juce::FontOptions(13.0f));
            r.label->setColour(juce::Label::textColourId, ui::kMuted);
            addAndMakeVisible(*r.label);

            if (!options.isEmpty()) {
                r.combo = std::make_unique<juce::ComboBox>();
                for (int o = 0; o < options.size(); ++o)
                    r.combo->addItem(options[o], o + 1);
                r.combo->setSelectedId(juce::roundToInt(fx.getParam(p)) + 1, juce::dontSendNotification);
                r.combo->onChange = [this, id, p, cb = r.combo.get()] {
                    chain_.effect(id).setParam(p, static_cast<float>(cb->getSelectedId() - 1));
                };
                addAndMakeVisible(*r.combo);
                s.rows.push_back(std::move(r));
                continue;
            }
            r.slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            const bool discrete = !info.smooth;
            const double range = static_cast<double>(info.max) - info.min;
            r.slider->setRange(info.min, info.max, discrete ? 1.0 : (range > 100.0 ? 0.1 : 0.01));
            if (!discrete && info.min > 0.0f && info.max / info.min > 20.0f) // Hz e ms: escala logarítmica
                r.slider->setSkewFactorFromMidPoint(std::sqrt(static_cast<double>(info.min) * info.max));
            r.slider->setNumDecimalPlacesToDisplay(discrete ? 0 : (range > 100.0 ? 0 : 2));
            r.slider->setTextValueSuffix(info.unit[0] != 0 ? juce::String(" ") + txt(info.unit) : juce::String());
            r.slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 90, 20);
            r.slider->setValue(fx.getParam(p), juce::dontSendNotification);
            r.slider->setDoubleClickReturnValue(true, info.def);
            r.slider->onValueChange = [this, id, p, sl = r.slider.get()] {
                chain_.effect(id).setParam(p, static_cast<float>(sl->getValue()));
            };
            addAndMakeVisible(*r.slider);
            s.rows.push_back(std::move(r));
        }
        sections_.push_back(std::move(s));
    }

    refreshOrder();
}

int EffectsPanel::moduleTop(int id) const {
    for (const auto& s : sections_)
        if (s.id == id)
            return s.box.getY();
    return -1;
}

void EffectsPanel::layout() {
    int y = 0;
    for (auto& s : sections_) {
        const bool on = s.toggle->getToggleState();
        const int h = kHeadH + (on && !s.rows.empty() ? static_cast<int>(s.rows.size()) * kRowH + kPadB : 0);
        s.box = {0, y, getWidth(), h};
        s.toggle->setColour(juce::ToggleButton::textColourId, on ? ui::kText : ui::kMuted);
        for (auto& row : s.rows) {
            row.label->setVisible(on);
            row.control().setVisible(on);
        }
        y += h + kGap;
    }
    contentHeight_ = std::max(0, y - kGap);
    if (getWidth() > 0 && getHeight() != contentHeight_)
        setSize(getWidth(), contentHeight_); // chama resized()
    else
        resized();
    repaint();
    if (onLayoutChanged)
        onLayoutChanged();
}

void EffectsPanel::paint(juce::Graphics& g) {
    for (std::size_t i = 0; i < sections_.size(); ++i) {
        const auto& s = sections_[i];
        const bool on = s.toggle->getToggleState();
        const auto b = s.box.toFloat().reduced(0.5f);
        g.setColour(on ? ui::kCard : ui::kRowA);
        g.fillRoundedRectangle(b, 10.0f);
        g.setColour(on ? ui::kAccent.withAlpha(0.35f) : ui::kLine);
        g.drawRoundedRectangle(b, 10.0f, 1.0f);
        if (on) {
            g.setColour(ui::kAccent);
            g.fillRoundedRectangle(b.getX() + 1.0f, b.getY() + 12.0f, 3.0f, static_cast<float>(kHeadH) - 24.0f, 1.5f);
        }
        g.setColour(on ? ui::kAccent : ui::kMuted.withAlpha(0.7f));
        g.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
        g.drawText(juce::String(static_cast<int>(i) + 1).paddedLeft('0', 2), s.box.getX() + 14, s.box.getY(), 26, kHeadH,
                   juce::Justification::centredLeft, false);
        if (on && !s.rows.empty()) {
            g.setColour(ui::kLine.withAlpha(0.7f));
            g.fillRect(s.box.getX() + 14, s.box.getY() + kHeadH - 4, s.box.getWidth() - 28, 1);
        }
    }
}

void EffectsPanel::resized() {
    for (auto& s : sections_) {
        s.box.setWidth(getWidth());
        auto head = s.box.withHeight(kHeadH).reduced(14, 9);
        head.removeFromLeft(30);
        s.reset->setBounds(head.removeFromRight(78));
        head.removeFromRight(8);
        s.down->setBounds(head.removeFromRight(30));
        head.removeFromRight(4);
        s.up->setBounds(head.removeFromRight(30));
        head.removeFromRight(10);
        s.toggle->setBounds(head);
        int y = s.box.getY() + kHeadH;
        for (auto& row : s.rows) {
            auto line = juce::Rectangle<int>(s.box.getX() + 44, y, s.box.getWidth() - 44 - 16, kRowH).reduced(0, 2);
            y += kRowH;
            row.label->setBounds(line.removeFromLeft(180));
            if (row.combo)
                row.combo->setBounds(line.removeFromLeft(260));
            else
                row.slider->setBounds(line);
        }
    }
}

void EffectsPanel::syncFromChain() {
    for (auto& s : sections_) {
        s.toggle->setToggleState(chain_.isEnabled(s.id), juce::dontSendNotification);
        for (std::size_t p = 0; p < s.rows.size(); ++p)
            s.rows[p].setValue(chain_.effect(s.id).getParam(static_cast<int>(p)));
    }
    refreshOrder();
}

void EffectsPanel::move(int id, int direction) {
    auto order = chain_.order();
    const auto it = std::find(order.begin(), order.end(), id);
    const auto other = it + direction;
    if (it == order.end() || other < order.begin() || other >= order.end())
        return;
    std::iter_swap(it, other);
    chain_.setOrder(order);
    refreshOrder();
}

void EffectsPanel::refreshOrder() {
    const auto order = chain_.order();
    std::stable_sort(sections_.begin(), sections_.end(), [&](const Section& a, const Section& b) {
        return std::find(order.begin(), order.end(), a.id) < std::find(order.begin(), order.end(), b.id);
    });
    for (std::size_t i = 0; i < sections_.size(); ++i) {
        sections_[i].up->setEnabled(i > 0);
        sections_[i].down->setEnabled(i + 1 < sections_.size());
    }
    layout();
}
