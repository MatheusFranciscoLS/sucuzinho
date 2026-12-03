#include "EffectsPanel.h"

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
        s.toggle->onClick = [this, id, t = s.toggle.get()] { chain_.setEnabled(id, t->getToggleState()); };
        addAndMakeVisible(*s.toggle);

        s.reset = std::make_unique<juce::TextButton>(txt("Padrão"));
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
    int h = 0;
    for (auto& s : sections_)
        h += kHeadH + static_cast<int>(s.rows.size()) * kRowH + kSectionGap;
    contentHeight_ = h;
}

void EffectsPanel::resized() {
    auto r = getLocalBounds();
    for (auto& s : sections_) {
        auto head = r.removeFromTop(kHeadH);
        s.reset->setBounds(head.removeFromRight(70).reduced(0, 3));
        head.removeFromRight(4);
        s.down->setBounds(head.removeFromRight(30).reduced(0, 3));
        s.up->setBounds(head.removeFromRight(30).reduced(0, 3));
        s.toggle->setBounds(head);
        for (auto& row : s.rows) {
            auto line = r.removeFromTop(kRowH);
            line.removeFromLeft(14);
            row.label->setBounds(line.removeFromLeft(170));
            if (row.combo)
                row.combo->setBounds(line.removeFromLeft(260));
            else
                row.slider->setBounds(line);
        }
        r.removeFromTop(kSectionGap);
    }
}

void EffectsPanel::syncFromChain() {
    refreshOrder();
    for (auto& s : sections_) {
        s.toggle->setToggleState(chain_.isEnabled(s.id), juce::dontSendNotification);
        for (std::size_t p = 0; p < s.rows.size(); ++p)
            s.rows[p].setValue(chain_.effect(s.id).getParam(static_cast<int>(p)));
    }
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
    resized();
}
