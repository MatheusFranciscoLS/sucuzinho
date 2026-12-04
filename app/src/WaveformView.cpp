#include "WaveformView.h"

#include <algorithm>
#include <cmath>

namespace {
juce::Colour catColour(int c) { return juce::Colour(0xff000000u | vc::markerCategory(c).rgb); }
} // namespace

WaveformView::WaveformView(vc::Recording& rec) : rec_(rec) {
    addAndMakeVisible(bar_);
    bar_.addListener(this);
    bar_.setAutoHide(false);
    setWantsKeyboardFocus(true);
}

juce::String WaveformView::formatTime(double s, bool withMillis) {
    if (s < 0)
        s = 0;
    const int total = static_cast<int>(s);
    const int h = total / 3600, m = (total / 60) % 60, sec = total % 60;
    juce::String out;
    if (h > 0)
        out << h << ":" << juce::String(m).paddedLeft('0', 2) << ":";
    else
        out << m << ":";
    out << juce::String(sec).paddedLeft('0', 2);
    if (withMillis)
        out << "." << juce::String(static_cast<int>((s - total) * 1000.0)).paddedLeft('0', 3);
    return out;
}

juce::Rectangle<int> WaveformView::waveArea() const {
    return {0, kRuler + kLabels, getWidth(), std::max(0, getHeight() - kRuler - kLabels - kBar)};
}

std::int64_t WaveformView::visibleFrames() const {
    return std::max<std::int64_t>(1, static_cast<std::int64_t>(std::llround(getWidth() * fpp_)));
}
std::int64_t WaveformView::xToFrame(int x) const { return scroll_ + static_cast<std::int64_t>(std::llround(x * fpp_)); }
int WaveformView::frameToX(std::int64_t f) const {
    return static_cast<int>(std::llround(static_cast<double>(f - scroll_) / fpp_));
}

void WaveformView::clampScroll() {
    const auto maxScroll = std::max<std::int64_t>(0, rec_.frames() - visibleFrames() / 4);
    scroll_ = std::clamp<std::int64_t>(scroll_, 0, maxScroll);
}

void WaveformView::updateScrollBar() {
    const double total = static_cast<double>(std::max<std::int64_t>(rec_.frames(), visibleFrames()));
    bar_.setRangeLimits(0.0, total);
    bar_.setCurrentRange(static_cast<double>(scroll_), static_cast<double>(visibleFrames()), juce::dontSendNotification);
}

void WaveformView::resized() {
    bar_.setBounds(0, getHeight() - kBar, getWidth(), kBar);
    clampScroll();
    updateScrollBar();
}

void WaveformView::scrollBarMoved(juce::ScrollBar*, double newStart) {
    scroll_ = static_cast<std::int64_t>(newStart);
    follow_ = false;
    repaint();
}

void WaveformView::notify() {
    repaint();
    if (onViewChanged)
        onViewChanged();
}

void WaveformView::setCursor(std::int64_t f) {
    cursor_ = std::clamp<std::int64_t>(f, 0, rec_.frames());
    notify();
}
void WaveformView::setSelection(std::int64_t a, std::int64_t b) {
    if (a > b)
        std::swap(a, b);
    selA_ = std::clamp<std::int64_t>(a, 0, rec_.frames());
    selB_ = std::clamp<std::int64_t>(b, 0, rec_.frames());
    notify();
}
void WaveformView::clearSelection() {
    selA_ = selB_ = 0;
    notify();
}
void WaveformView::setPlayhead(std::int64_t f) {
    if (f == play_)
        return;
    play_ = f;
    repaint();
}
void WaveformView::setSelectedLabel(int i) {
    selLabel_ = i;
    repaint();
}

void WaveformView::zoomAll() {
    fpp_ = std::max(0.25, static_cast<double>(std::max<std::int64_t>(rec_.frames(), 1)) / std::max(100, getWidth()));
    scroll_ = 0;
    updateScrollBar();
    repaint();
}

void WaveformView::zoomSelection() {
    if (!hasSelection())
        return;
    fpp_ = std::max(0.25, static_cast<double>(selB_ - selA_) / std::max(100, getWidth() - 40));
    scroll_ = selA_ - static_cast<std::int64_t>(20 * fpp_);
    clampScroll();
    updateScrollBar();
    repaint();
}

void WaveformView::zoomBy(double factor, std::int64_t around) {
    const int x = frameToX(around);
    const double maxFpp = std::max(1.0, static_cast<double>(std::max<std::int64_t>(rec_.frames(), 48000)) / 100.0);
    fpp_ = std::clamp(fpp_ / factor, 0.25, maxFpp);
    scroll_ = around - static_cast<std::int64_t>(std::llround(x * fpp_));
    clampScroll();
    updateScrollBar();
    repaint();
}

void WaveformView::scrollToFrame(std::int64_t f) {
    if (f < scroll_ || f > scroll_ + visibleFrames()) {
        scroll_ = f - visibleFrames() / 4;
        clampScroll();
        updateScrollBar();
    }
    repaint();
}

void WaveformView::modelChanged() {
    const auto n = rec_.frames();
    selA_ = std::min(selA_, n);
    selB_ = std::min(selB_, n);
    cursor_ = std::min(cursor_, n);
    if (follow_) {
        // Durante a gravação a janela mostra a gravação inteira (mínimo 10 s) e, passando de 2 min, acompanha os últimos 2 min.
        const double sr = std::max(1.0, rec_.sampleRate());
        const double window = std::clamp(static_cast<double>(n) * 1.08, 10.0 * sr, 120.0 * sr);
        fpp_ = std::max(0.25, window / std::max(100, getWidth()));
        scroll_ = std::max<std::int64_t>(0, n - static_cast<std::int64_t>(window * 0.95));
        cursor_ = n;
    } else {
        clampScroll();
    }
    if (selLabel_ >= static_cast<int>(rec_.labels().size()))
        selLabel_ = -1;
    updateScrollBar();
    repaint();
}

int WaveformView::labelAtPoint(juce::Point<int> p) const {
    if (p.y < kRuler || p.y >= kRuler + kLabels)
        return -1;
    const auto& ls = rec_.labels();
    for (int i = static_cast<int>(ls.size()) - 1; i >= 0; --i) {
        const auto& l = ls[static_cast<std::size_t>(i)];
        if (l.take)
            continue;
        const int xs = frameToX(l.start), xe = frameToX(l.end);
        if (l.end > l.start ? (p.x >= xs && p.x <= std::max(xe, xs + 4)) : (p.x >= xs - 5 && p.x <= xs + 16))
            return i;
    }
    return -1;
}

// ---------------------------------------------------------------------------------------------------------------
void WaveformView::paint(juce::Graphics& g) {
    const auto w = getWidth();
    g.fillAll(ui::kField);
    const auto wave = waveArea();
    const double sr = rec_.sampleRate();

    // régua
    g.setColour(ui::kCard);
    g.fillRect(0, 0, w, kRuler);
    {
        static const double steps[] = {0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800};
        const double pxPerSec = sr / fpp_;
        double step = steps[std::size(steps) - 1];
        for (double s : steps)
            if (s * pxPerSec >= 80.0) {
                step = s;
                break;
            }
        g.setFont(juce::FontOptions(11.0f));
        const double t0 = static_cast<double>(scroll_) / sr;
        for (double t = std::floor(t0 / step) * step;; t += step) {
            const int x = frameToX(static_cast<std::int64_t>(t * sr));
            if (x > w)
                break;
            if (x < -60)
                continue;
            g.setColour(ui::kLine);
            g.drawVerticalLine(x, static_cast<float>(kRuler - 7), static_cast<float>(wave.getBottom()));
            g.setColour(ui::kMuted);
            g.drawText(formatTime(t, step < 1.0), x + 3, 0, 80, kRuler - 3, juce::Justification::centredLeft, false);
        }
    }

    // faixa de marcadores
    g.setColour(ui::kRowA);
    g.fillRect(0, kRuler, w, kLabels);
    g.setColour(ui::kLine);
    g.drawHorizontalLine(kRuler + kLabels - 1, 0.0f, static_cast<float>(w));

    // forma de onda
    g.setColour(ui::kBg);
    g.fillRect(wave);
    const float mid = static_cast<float>(wave.getCentreY()), half = static_cast<float>(wave.getHeight()) * 0.46f;
    g.setColour(ui::kLine);
    g.drawHorizontalLine(wave.getCentreY(), 0.0f, static_cast<float>(w));
    if (rec_.frames() > 0) {
        const auto cx = juce::Colour(ui::kAccent);
        for (int x = 0; x < w; ++x) {
            const auto from = xToFrame(x);
            if (from >= rec_.frames())
                break;
            auto to = xToFrame(x + 1);
            if (to <= from)
                to = from + 1;
            float mn, mx;
            rec_.minMax(from, to, mn, mx);
            const float y0 = mid - std::clamp(mx, -1.0f, 1.0f) * half, y1 = mid - std::clamp(mn, -1.0f, 1.0f) * half;
            const bool inSel = hasSelection() && from >= selA_ && from < selB_;
            g.setColour(inSel ? cx.brighter(0.5f) : cx);
            g.drawVerticalLine(x, y0, std::max(y1, y0 + 1.0f));
        }
    }

    // seleção
    if (hasSelection()) {
        const int x0 = std::max(0, frameToX(selA_)), x1 = std::min(w, frameToX(selB_));
        if (x1 > x0) {
            g.setColour(juce::Colours::white.withAlpha(0.13f));
            g.fillRect(x0, kRuler, x1 - x0, wave.getBottom() - kRuler);
            g.setColour(juce::Colours::white.withAlpha(0.6f));
            g.drawVerticalLine(x0, static_cast<float>(kRuler), static_cast<float>(wave.getBottom()));
            g.drawVerticalLine(x1 - 1, static_cast<float>(kRuler), static_cast<float>(wave.getBottom()));
        }
    }

    // marcadores (faixa + faixa translúcida sobre a onda)
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    const auto& ls = rec_.labels();
    for (int i = 0; i < static_cast<int>(ls.size()); ++i) {
        const auto& l = ls[static_cast<std::size_t>(i)];
        if (l.take)
            continue; // takes são desenhados abaixo
        const int xs = frameToX(l.start), xe = frameToX(l.end);
        if (xe < -20 || xs > w + 20)
            continue;
        const auto col = catColour(l.category);
        const bool region = l.end > l.start;
        const juce::String label = vc::markerCategory(l.category).name + juce::String(l.text.empty() ? "" : ": ") +
                                   juce::String::fromUTF8(l.text.c_str());
        if (region) {
            const int ww = std::max(xe - xs, 3);
            g.setColour(col.withAlpha(0.14f));
            g.fillRect(xs, wave.getY(), ww, wave.getHeight());
            const juce::Rectangle<int> r(xs, kRuler + 3, ww, kLabels - 7);
            g.setColour(col);
            g.fillRoundedRectangle(r.toFloat(), 4.0f);
            g.setColour(col.getPerceivedBrightness() > 0.62f ? juce::Colours::black : juce::Colours::white);
            g.drawText(label, r.reduced(4, 0), juce::Justification::centredLeft, true);
            if (i == selLabel_) {
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(r.toFloat(), 4.0f, 2.0f);
            }
        } else {
            g.setColour(col.withAlpha(0.7f));
            g.drawVerticalLine(xs, static_cast<float>(kRuler + 3), static_cast<float>(wave.getBottom()));
            const juce::Rectangle<int> r(xs, kRuler + 3, std::min(160, std::max(24, label.length() * 7 + 10)), kLabels - 7);
            g.setColour(col);
            g.fillRoundedRectangle(r.toFloat(), 4.0f);
            g.setColour(col.getPerceivedBrightness() > 0.62f ? juce::Colours::black : juce::Colours::white);
            g.drawText(label, r.reduced(4, 0), juce::Justification::centredLeft, true);
            if (i == selLabel_) {
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(r.toFloat(), 4.0f, 2.0f);
            }
        }
    }

    // takes (vozes gravadas): faixa numerada na base da onda, com linha na divisa entre uma voz e a seguinte
    {
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        const int bandY = wave.getBottom() - 20;
        for (const auto& l : ls) {
            if (!l.take)
                continue;
            const int xs = frameToX(l.start), xe = frameToX(l.end);
            if (xe < -20 || xs > w + 20)
                continue;
            if (l.start > 0) {
                g.setColour(juce::Colours::white.withAlpha(0.28f));
                g.drawVerticalLine(xs, static_cast<float>(kRuler + kLabels), static_cast<float>(wave.getBottom()));
            }
            const juce::Rectangle<int> r(std::max(xs, 0) + 1, bandY, std::max(std::min(xe, w) - std::max(xs, 0) - 2, 4), 18);
            g.setColour(juce::Colour(ui::kAccent).withAlpha(0.22f));
            g.fillRect(r);
            g.setColour(juce::Colours::white.withAlpha(0.9f));
            g.drawText(juce::String::fromUTF8(l.text.c_str()), r.reduced(5, 0), juce::Justification::centredLeft, true);
        }
    }

    // cursor e cabeça de reprodução
    if (!hasSelection()) {
        const int cx = frameToX(cursor_);
        if (cx >= 0 && cx < w) {
            g.setColour(juce::Colours::white);
            g.drawVerticalLine(cx, static_cast<float>(kRuler), static_cast<float>(wave.getBottom()));
        }
    }
    if (play_ >= 0) {
        const int px = frameToX(play_);
        if (px >= 0 && px < w) {
            g.setColour(ui::kGood);
            g.fillRect(px, kRuler, 2, wave.getBottom() - kRuler);
        }
    }

    if (rec_.frames() == 0) {
        auto box = wave.withSizeKeepingCentre(std::min(wave.getWidth() - 40, 520), 150);
        const auto dot = box.removeFromTop(54).withSizeKeepingCentre(54, 54).toFloat();
        g.setColour(ui::kDanger.withAlpha(0.12f));
        g.fillEllipse(dot);
        g.setColour(ui::kDanger.withAlpha(0.6f));
        g.drawEllipse(dot.reduced(0.75f), 1.5f);
        g.setColour(ui::kDanger);
        g.fillEllipse(dot.reduced(19.0f));
        box.removeFromTop(10);
        g.setColour(ui::kText);
        g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
        g.drawText(juce::String::fromUTF8("Pronto para gravar"), box.removeFromTop(28), juce::Justification::centred, false);
        box.removeFromTop(4);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(14.0f));
        g.drawFittedText(juce::String::fromUTF8("Aperte Gravar para começar a sua voz, já com os efeitos do preset ativo. Ou abra um arquivo de áudio no menu Arquivo."),
                         box, juce::Justification::centredTop, 3);
    }
}

// ---------------------------------------------------------------------------------------------------------------
void WaveformView::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    const auto p = e.getPosition();
    if (const int idx = labelAtPoint(p); idx >= 0) {
        selLabel_ = idx;
        const auto& l = rec_.labels()[static_cast<std::size_t>(idx)];
        if (l.end > l.start)
            setSelection(l.start, l.end);
        else {
            clearSelection();
            setCursor(l.start);
        }
        if (e.mods.isPopupMenu() && onLabelMenu)
            onLabelMenu(idx, e.getScreenPosition());
        else if (onLabelClicked)
            onLabelClicked(idx);
        repaint();
        return;
    }
    if (p.y >= getHeight() - kBar)
        return;
    selLabel_ = -1;
    const auto f = std::clamp<std::int64_t>(xToFrame(p.x), 0, rec_.frames());
    if (e.mods.isPopupMenu()) { // botão direito: quem decide o que fazer é a tela (apagar a voz, menu, nada...)
        if (onWaveMenu)
            onWaveMenu(f, e.getScreenPosition());
        return;
    }
    if (!e.mods.isShiftDown() && !e.mods.isCtrlDown() && f < rec_.frames()) {
        // Clique simples numa voz seleciona a voz inteira: as edições valem só para ela. Arrastar refaz a seleção.
        int idx = 0;
        for (const auto& t : rec_.takes()) {
            if (f >= t.start && f < t.end) {
                anchor_ = f;
                setSelection(t.start, t.end);
                cursor_ = f;
                dragging_ = true;
                if (onVoiceClicked)
                    onVoiceClicked(idx);
                return;
            }
            ++idx;
        }
    }
    if (e.mods.isShiftDown() && (hasSelection() || cursor_ != f)) {
        const auto base = hasSelection() ? anchor_ : cursor_;
        anchor_ = base;
        setSelection(base, f);
    } else {
        anchor_ = f;
        selA_ = selB_ = 0;
        setCursor(f);
    }
    dragging_ = true;
}

void WaveformView::mouseDrag(const juce::MouseEvent& e) {
    if (!dragging_)
        return;
    const auto p = e.getPosition();
    if (p.x < 0)
        scroll_ -= static_cast<std::int64_t>(std::min(40, -p.x) * fpp_);
    else if (p.x > getWidth())
        scroll_ += static_cast<std::int64_t>(std::min(40, p.x - getWidth()) * fpp_);
    clampScroll();
    updateScrollBar();
    const auto f = std::clamp<std::int64_t>(xToFrame(p.x), 0, rec_.frames());
    if (std::abs(e.getDistanceFromDragStartX()) > 3 || hasSelection()) {
        setSelection(anchor_, f);
        cursor_ = selA_;
    }
}

void WaveformView::mouseUp(const juce::MouseEvent&) { dragging_ = false; }

void WaveformView::mouseDoubleClick(const juce::MouseEvent& e) {
    if (const int idx = labelAtPoint(e.getPosition()); idx >= 0) {
        if (onLabelEdit)
            onLabelEdit(idx);
        return;
    }
    if (rec_.frames() > 0 && e.y >= kRuler + kLabels) {
        setSelection(0, rec_.frames()); // duplo clique na onda: seleciona tudo
    }
}

void WaveformView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& d) {
    if (e.mods.isCtrlDown()) {
        zoomBy(std::pow(1.35, d.deltaY * 4.0), xToFrame(e.x));
        return;
    }
    const float delta = std::abs(d.deltaX) > std::abs(d.deltaY) ? d.deltaX : d.deltaY;
    scroll_ -= static_cast<std::int64_t>(delta * 4.0 * getWidth() * fpp_ * 0.12);
    follow_ = false;
    clampScroll();
    updateScrollBar();
    repaint();
}
