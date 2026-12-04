#include "Theme.h"

#include <SucuzinhoAssets.h>

namespace {
using juce::Colour;

const Colour kField = ui::kField;    // fundo de campos e trilhas
const Colour kButton = ui::kButton;  // botão normal
const Colour kText = ui::kText;

juce::String pickSansName() {
    const auto names = juce::Font::findAllTypefaceNames();
    for (const char* wanted : {"Segoe UI Variable Text", "Segoe UI"})
        if (names.contains(wanted))
            return wanted;
    return {};
}
} // namespace

VcLookAndFeel::VcLookAndFeel() {
    // Fontes embutidas (1.3): Manrope (texto; Medium no normal, Bold no negrito) e JetBrains Mono (tempos e números),
    // ambas SIL OFL 1.1 (assets/fonts). Se algo falhar ao carregar, fica a Segoe UI do Windows.
    sans_ = juce::Typeface::createSystemTypefaceFor(SucuzinhoAssets::ManropeMedium_ttf,
                                                    static_cast<size_t>(SucuzinhoAssets::ManropeMedium_ttfSize));
    sansBold_ = juce::Typeface::createSystemTypefaceFor(SucuzinhoAssets::ManropeBold_ttf,
                                                        static_cast<size_t>(SucuzinhoAssets::ManropeBold_ttfSize));
    mono_ = juce::Typeface::createSystemTypefaceFor(SucuzinhoAssets::JetBrainsMonoRegular_ttf,
                                                    static_cast<size_t>(SucuzinhoAssets::JetBrainsMonoRegular_ttfSize));
    if (sans_ == nullptr || sansBold_ == nullptr)
        if (const auto name = pickSansName(); name.isNotEmpty())
            setDefaultSansSerifTypefaceName(name);

    setColourScheme(ColourScheme(ui::kBg,      // janela
                                 kField,       // widget
                                 ui::kCard,    // menu
                                 ui::kLine,    // contorno
                                 kText,        // texto
                                 ui::kAccent,  // preenchimento
                                 ui::kOnAccent, ui::kAccent, kText));

    setColour(juce::TextButton::buttonColourId, kButton);
    setColour(juce::TextButton::buttonOnColourId, ui::kAccent);
    setColour(juce::TextButton::textColourOffId, kText);
    setColour(juce::TextButton::textColourOnId, ui::kOnAccent);
    setColour(juce::ToggleButton::textColourId, kText);
    setColour(juce::ToggleButton::tickColourId, ui::kAccent);
    setColour(juce::Label::textColourId, kText);

    setColour(juce::Slider::textBoxTextColourId, kText);
    setColour(juce::Slider::textBoxBackgroundColourId, kField);
    setColour(juce::Slider::textBoxOutlineColourId, ui::kLine);
    setColour(juce::Slider::textBoxHighlightColourId, ui::kAccent.withAlpha(0.5f));

    setColour(juce::ComboBox::backgroundColourId, kField);
    setColour(juce::ComboBox::outlineColourId, ui::kLine);
    setColour(juce::ComboBox::textColourId, kText);
    setColour(juce::ComboBox::arrowColourId, ui::kMuted);

    setColour(juce::TextEditor::backgroundColourId, kField);
    setColour(juce::TextEditor::outlineColourId, ui::kLine);
    setColour(juce::TextEditor::focusedOutlineColourId, ui::kAccent);
    setColour(juce::TextEditor::textColourId, kText);

    setColour(juce::PopupMenu::backgroundColourId, ui::kCard);
    setColour(juce::PopupMenu::textColourId, kText);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, ui::kAccent);
    setColour(juce::PopupMenu::highlightedTextColourId, ui::kOnAccent);

    setColour(juce::ListBox::backgroundColourId, ui::kCard);
    setColour(juce::ListBox::outlineColourId, ui::kLine);
    setColour(juce::ScrollBar::thumbColourId, Colour(0xff55486f));
    setColour(juce::TooltipWindow::backgroundColourId, ui::kButton);
    setColour(juce::TooltipWindow::textColourId, kText);
    setColour(juce::TooltipWindow::outlineColourId, ui::kLine);

    setColour(juce::AlertWindow::backgroundColourId, ui::kCard);
    setColour(juce::AlertWindow::textColourId, kText);
    setColour(juce::AlertWindow::outlineColourId, ui::kLine);
    setColour(juce::ProgressBar::backgroundColourId, kField);
    setColour(juce::ProgressBar::foregroundColourId, ui::kAccent);
}

juce::Typeface::Ptr VcLookAndFeel::getTypefaceForFont(const juce::Font& f) {
    const auto name = f.getTypefaceName();
    if (name == juce::Font::getDefaultSansSerifFontName() && sans_ != nullptr && sansBold_ != nullptr)
        return f.isBold() ? sansBold_ : sans_;
    if (name == juce::Font::getDefaultMonospacedFontName() && mono_ != nullptr)
        return mono_;
    return LookAndFeel_V4::getTypefaceForFont(f);
}

void VcLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const Colour& background,
                                         bool highlighted, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const float radius = 6.0f;
    auto fill = background;
    if (!b.isEnabled())
        fill = fill.withMultipliedAlpha(0.45f);
    else if (down)
        fill = fill.darker(0.25f);
    else if (highlighted)
        fill = fill.brighter(0.12f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, radius);
    // Botão ligado (destaque) não precisa de contorno; os demais têm um fio discreto.
    if (!b.getToggleState()) {
        g.setColour(ui::kLine.withMultipliedAlpha(b.isEnabled() ? 1.0f : 0.5f));
        g.drawRoundedRectangle(r, radius, 1.0f);
    }
    if (b.hasKeyboardFocus(true)) {
        g.setColour(ui::kAccent.withAlpha(0.8f));
        g.drawRoundedRectangle(r.expanded(1.0f), radius + 1.0f, 1.5f);
    }
}

void VcLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down) {
    const bool on = b.getToggleState();
    const bool enabled = b.isEnabled();
    auto area = b.getLocalBounds().toFloat();
    const float h = 18.0f, w = 32.0f;
    auto track = juce::Rectangle<float>(area.getX() + 2.0f, area.getCentreY() - h / 2.0f, w, h);

    auto trackColour = on ? ui::kAccent : Colour(0xff453a60);
    if (highlighted && enabled)
        trackColour = trackColour.brighter(0.1f);
    if (down && enabled)
        trackColour = trackColour.darker(0.1f);
    if (!enabled)
        trackColour = trackColour.withMultipliedAlpha(0.45f);
    g.setColour(trackColour);
    g.fillRoundedRectangle(track, h / 2.0f);

    const float knob = h - 6.0f;
    const float kx = on ? track.getRight() - 3.0f - knob : track.getX() + 3.0f;
    g.setColour(juce::Colours::white.withMultipliedAlpha(enabled ? 1.0f : 0.6f));
    g.fillEllipse(kx, track.getY() + 3.0f, knob, knob);

    if (b.hasKeyboardFocus(true)) {
        g.setColour(ui::kAccent.withAlpha(0.8f));
        g.drawRoundedRectangle(track.expanded(2.0f), h / 2.0f + 2.0f, 1.5f);
    }

    g.setColour(b.findColour(juce::ToggleButton::textColourId).withMultipliedAlpha(enabled ? 1.0f : 0.5f));
    // "vcBold": nome de módulo do Editor, em negrito
    g.setFont(b.getProperties().getWithDefault("vcBold", false) ? juce::FontOptions(15.0f, juce::Font::bold) : juce::FontOptions(14.0f));
    g.drawText(b.getButtonText(), area.withTrimmedLeft(w + 12.0f), juce::Justification::centredLeft, true);
}

void VcLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                     float minPos, float maxPos, juce::Slider::SliderStyle style,
                                     juce::Slider& s) {
    if (style != juce::Slider::LinearHorizontal) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minPos, maxPos, style, s);
        return;
    }
    const bool enabled = s.isEnabled();
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float trackH = 4.0f;
    const float left = static_cast<float>(x), right = static_cast<float>(x + width);
    juce::Rectangle<float> track(left, cy - trackH / 2.0f, right - left, trackH);

    g.setColour(Colour(0xff3a2f55).withMultipliedAlpha(enabled ? 1.0f : 0.5f));
    g.fillRoundedRectangle(track, trackH / 2.0f);

    // Parâmetros com zero no meio (tom, ganho de EQ...) preenchem a partir do zero; os demais, da esquerda.
    float from = left;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        from = minPos + static_cast<float>(s.valueToProportionOfLength(0.0)) * (maxPos - minPos);
    const float a = std::min(from, sliderPos), b = std::max(from, sliderPos);
    g.setColour(ui::kAccent.withMultipliedAlpha(enabled ? 1.0f : 0.4f));
    g.fillRoundedRectangle(juce::Rectangle<float>(a, track.getY(), std::max(b - a, 0.0f), trackH), trackH / 2.0f);

    const float r = static_cast<float>(getSliderThumbRadius(s));
    const bool active = s.isMouseOverOrDragging() && enabled;
    if (active) {
        g.setColour(ui::kAccent.withAlpha(0.25f));
        g.fillEllipse(sliderPos - r - 3.0f, cy - r - 3.0f, (r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f);
    }
    g.setColour(juce::Colours::white.withMultipliedAlpha(enabled ? 1.0f : 0.5f));
    g.fillEllipse(sliderPos - r, cy - r, r * 2.0f, r * 2.0f);
    if (s.hasKeyboardFocus(true)) {
        g.setColour(ui::kAccent);
        g.drawEllipse(sliderPos - r - 1.5f, cy - r - 1.5f, (r + 1.5f) * 2.0f, (r + 1.5f) * 2.0f, 1.5f);
    }
}

void VcLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool isDown, int, int, int, int,
                                 juce::ComboBox& box) {
    auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId).brighter(isDown ? 0.08f : 0.0f));
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(box.hasKeyboardFocus(true) ? ui::kAccent : box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(r, 6.0f, 1.0f);

    // seta (chevron) à direita
    const float cx = static_cast<float>(width) - 16.0f, cy = static_cast<float>(height) * 0.5f;
    juce::Path p;
    p.startNewSubPath(cx - 4.0f, cy - 2.0f);
    p.lineTo(cx, cy + 2.0f);
    p.lineTo(cx + 4.0f, cy - 2.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId).withMultipliedAlpha(box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void VcLookAndFeel::drawTabButton(juce::TabBarButton& b, juce::Graphics& g, bool over, bool down) {
    const bool front = b.isFrontTab();
    auto r = b.getLocalBounds().toFloat();
    if (over || down) {
        g.setColour(juce::Colours::white.withAlpha(down ? 0.08f : 0.05f));
        g.fillRoundedRectangle(r.reduced(4.0f, 5.0f), 6.0f);
    }
    g.setColour(front ? ui::kText : ui::kMuted);
    g.setFont(juce::FontOptions(15.0f, front ? juce::Font::bold : juce::Font::plain));
    g.drawText(b.getButtonText(), r, juce::Justification::centred, true);
    if (front) {
        g.setColour(ui::kAccent);
        g.fillRoundedRectangle(r.getX() + 14.0f, r.getBottom() - 3.0f, r.getWidth() - 28.0f, 3.0f, 1.5f);
    }
}

void VcLookAndFeel::drawTabAreaBehindFrontButton(juce::TabbedButtonBar&, juce::Graphics& g, int w, int h) {
    g.setColour(ui::kLine);
    g.fillRect(0, h - 1, w, 1);
}

void VcLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar& sb, int x, int y, int width, int height,
                                  bool vertical, int thumbStart, int thumbSize, bool over, bool down) {
    juce::ignoreUnused(sb);
    const auto thumb = vertical ? juce::Rectangle<float>(static_cast<float>(x) + 2.0f, static_cast<float>(thumbStart),
                                                         static_cast<float>(width) - 4.0f, static_cast<float>(thumbSize))
                                : juce::Rectangle<float>(static_cast<float>(thumbStart), static_cast<float>(y) + 2.0f,
                                                         static_cast<float>(thumbSize), static_cast<float>(height) - 4.0f);
    g.setColour(Colour(0xff55486f).brighter(down ? 0.3f : (over ? 0.15f : 0.0f)));
    g.fillRoundedRectangle(thumb, 3.0f);
}

void VcLookAndFeel::drawAlertBox(juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>&,
                                 juce::TextLayout& textLayout) {
    const auto bounds = alert.getLocalBounds().toFloat();
    g.setColour(ui::kCard);
    g.fillRoundedRectangle(bounds, 12.0f);
    g.setColour(ui::kLine.brighter(0.15f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 1.0f);

    // O AlertWindow reserva 80 px à esquerda quando há ícone: o ícone fica pequeno, centrado nessa faixa, na altura do título.
    int iconSpace = 0;
    const auto type = alert.getAlertType();
    if (type != juce::MessageBoxIconType::NoIcon) {
        iconSpace = 80;
        const bool warn = type == juce::MessageBoxIconType::WarningIcon;
        const auto colour = warn ? ui::kWarn : ui::kAccent;
        const juce::Rectangle<float> ic(26.0f, 28.0f, 36.0f, 36.0f);
        g.setColour(colour.withAlpha(0.16f));
        g.fillEllipse(ic);
        g.setColour(colour);
        g.drawEllipse(ic.reduced(0.75f), 1.5f);
        g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
        g.drawText(warn ? "!" : (type == juce::MessageBoxIconType::InfoIcon ? "i" : "?"), ic, juce::Justification::centred, false);
    }
    g.setColour(ui::kText);
    textLayout.draw(g, juce::Rectangle<float>(static_cast<float>(iconSpace) + 2.0f, 30.0f, bounds.getWidth(),
                                              bounds.getHeight() - static_cast<float>(getAlertWindowButtonHeight()) - 20.0f));

    // Primeiro botão (OK, Sim, Exportar...) é a ação principal: menta com texto escuro. Só ajusta uma vez.
    if (auto* b = alert.getButton(0); b != nullptr && b->findColour(juce::TextButton::buttonColourId) != ui::kAccent) {
        b->setColour(juce::TextButton::buttonColourId, ui::kAccent);
        b->setColour(juce::TextButton::textColourOffId, ui::kOnAccent);
    }
}

void VcLookAndFeel::drawProgressBar(juce::Graphics& g, juce::ProgressBar& bar, int width, int height,
                                    double progress, const juce::String& text) {
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(bar.findColour(juce::ProgressBar::backgroundColourId));
    g.fillRoundedRectangle(r, 4.0f);
    if (progress >= 0.0 && progress <= 1.0) {
        g.setColour(bar.findColour(juce::ProgressBar::foregroundColourId));
        g.fillRoundedRectangle(r.withWidth(std::max(8.0f, r.getWidth() * static_cast<float>(progress))), 4.0f);
    }
    if (text.isNotEmpty()) {
        g.setColour(kText);
        g.setFont(juce::FontOptions(12.0f));
        g.drawText(text, r, juce::Justification::centred);
    }
}
