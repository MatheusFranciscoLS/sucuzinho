#include "SideNav.h"

#include "Text.h"
#include "Ui.h"

namespace {
constexpr int kLogoH = 72, kItemH = 40, kGroupH = 26, kStatusH = 84;

const char* groupName(int g) {
    switch (g) {
    case 0: return "VOZ";
    case 1: return "PRODU\xc3\x87\xc3\x83O";
    default: return "SISTEMA";
    }
}

// Ícones de linha, desenhados num quadrado de 18 px (traço de 1,6 px), na cor do texto do item.
void drawIcon(juce::Graphics& g, SideNav::Icon icon, juce::Rectangle<float> r, juce::Colour c) {
    using I = SideNav::Icon;
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    const juce::PathStrokeType stroke(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path p;
    g.setColour(c);
    switch (icon) {
    case I::Gauge: { // mostrador com ponteiro
        p.addCentredArc(x + w * 0.5f, y + h * 0.62f, w * 0.44f, h * 0.44f, 0.0f, -2.2f, 2.2f, true);
        p.startNewSubPath(x + w * 0.5f, y + h * 0.62f);
        p.lineTo(x + w * 0.74f, y + h * 0.36f);
        g.strokePath(p, stroke);
        g.fillEllipse(x + w * 0.5f - 1.8f, y + h * 0.62f - 1.8f, 3.6f, 3.6f);
        break;
    }
    case I::Library: // três lombadas, a última inclinada
        p.addRoundedRectangle(x + w * 0.08f, y + h * 0.14f, w * 0.18f, h * 0.74f, 1.5f);
        p.addRoundedRectangle(x + w * 0.34f, y + h * 0.14f, w * 0.18f, h * 0.74f, 1.5f);
        {
            juce::Path t;
            t.addRoundedRectangle(x + w * 0.62f, y + h * 0.16f, w * 0.18f, h * 0.72f, 1.5f);
            t.applyTransform(juce::AffineTransform::rotation(-0.32f, x + w * 0.71f, y + h * 0.88f));
            p.addPath(t);
        }
        g.strokePath(p, stroke);
        break;
    case I::Sliders: // três faders
        for (int i = 0; i < 3; ++i) {
            const float cx = x + w * (0.2f + 0.3f * static_cast<float>(i));
            const float ky = y + h * (i == 0 ? 0.62f : i == 1 ? 0.3f : 0.52f);
            p.startNewSubPath(cx, y + h * 0.08f);
            p.lineTo(cx, y + h * 0.92f);
            g.strokePath(p, stroke);
            p.clear();
            g.fillRoundedRectangle(cx - 3.2f, ky - 2.2f, 6.4f, 4.4f, 1.5f);
        }
        break;
    case I::Record: // anel com ponto
        g.drawEllipse(r.reduced(1.5f), 1.6f);
        g.fillEllipse(r.reduced(w * 0.3f));
        break;
    case I::Pads: // pads 2x2
        for (int i = 0; i < 4; ++i)
            p.addRoundedRectangle(x + (i % 2 ? w * 0.56f : w * 0.06f), y + (i / 2 ? h * 0.56f : h * 0.06f), w * 0.38f,
                                  h * 0.38f, 2.0f);
        g.strokePath(p, stroke);
        break;
    case I::Keys: // teclado
        p.addRoundedRectangle(x + 0.5f, y + h * 0.2f, w - 1.0f, h * 0.6f, 2.5f);
        g.strokePath(p, stroke);
        for (int i = 0; i < 4; ++i)
            g.fillRect(x + w * (0.18f + 0.2f * static_cast<float>(i)) - 1.0f, y + h * 0.36f, 2.0f, 2.0f);
        g.fillRoundedRectangle(x + w * 0.28f, y + h * 0.58f, w * 0.44f, 2.0f, 1.0f);
        break;
    case I::Gear: { // engrenagem: anel e oito dentes
        const float cx = x + w * 0.5f, cy = y + h * 0.5f;
        g.drawEllipse(cx - w * 0.26f, cy - h * 0.26f, w * 0.52f, h * 0.52f, 1.6f);
        g.drawEllipse(cx - w * 0.09f, cy - h * 0.09f, w * 0.18f, h * 0.18f, 1.4f);
        for (int i = 0; i < 8; ++i) {
            const float a = juce::MathConstants<float>::twoPi * static_cast<float>(i) / 8.0f;
            p.startNewSubPath(cx + std::cos(a) * w * 0.3f, cy + std::sin(a) * h * 0.3f);
            p.lineTo(cx + std::cos(a) * w * 0.46f, cy + std::sin(a) * h * 0.46f);
        }
        g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        break;
    }
    }
}
// Marca simplificada do logo (o suquinho), desenhada em vetor para ficar nítida em tamanho pequeno:
// pôr do sol rosa e laranja, copo laranja com óculos, canudo rosa e fone menta.
void drawBrandMark(juce::Graphics& g, juce::Rectangle<float> r) {
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    const juce::Colour ink{0xff2a0f3a};
    g.setColour(juce::Colour(0xff241736));
    g.fillRoundedRectangle(r, w * 0.24f);

    // sol
    const float sr = w * 0.27f, scx = x + w * 0.5f, scy = y + h * 0.42f;
    g.setGradientFill(juce::ColourGradient(ui::kPink, scx, scy - sr, ui::kOrange, scx, scy + sr, false));
    g.fillEllipse(scx - sr, scy - sr, sr * 2.0f, sr * 2.0f);

    // canudo
    juce::Path straw;
    straw.startNewSubPath(x + w * 0.58f, y + h * 0.46f);
    straw.lineTo(x + w * 0.68f, y + h * 0.10f);
    straw.lineTo(x + w * 0.82f, y + h * 0.07f);
    g.setColour(ink);
    g.strokePath(straw, juce::PathStrokeType(w * 0.11f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(ui::kPink.brighter(0.15f));
    g.strokePath(straw, juce::PathStrokeType(w * 0.06f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // rodela de limão na borda do copo
    g.setColour(juce::Colour(0xff9be15d));
    g.fillEllipse(x + w * 0.17f, y + h * 0.24f, w * 0.24f, h * 0.24f);
    g.setColour(ink);
    g.drawEllipse(x + w * 0.17f, y + h * 0.24f, w * 0.24f, h * 0.24f, w * 0.035f);

    // copo
    juce::Path glass;
    glass.startNewSubPath(x + w * 0.27f, y + h * 0.40f);
    glass.lineTo(x + w * 0.73f, y + h * 0.40f);
    glass.lineTo(x + w * 0.68f, y + h * 0.86f);
    glass.lineTo(x + w * 0.32f, y + h * 0.86f);
    glass.closeSubPath();
    const auto glassR = glass.createPathWithRoundedCorners(w * 0.06f);
    g.setColour(juce::Colour(0xffffa94d));
    g.fillPath(glassR);
    g.setColour(ink);
    g.strokePath(glassR, juce::PathStrokeType(w * 0.045f));

    // óculos
    g.setColour(ink);
    g.fillRoundedRectangle(x + w * 0.31f, y + h * 0.53f, w * 0.17f, h * 0.1f, w * 0.03f);
    g.fillRoundedRectangle(x + w * 0.52f, y + h * 0.53f, w * 0.17f, h * 0.1f, w * 0.03f);
    g.fillRect(x + w * 0.46f, y + h * 0.555f, w * 0.08f, h * 0.025f);

    // sorriso
    juce::Path smile;
    smile.addCentredArc(x + w * 0.5f, y + h * 0.69f, w * 0.08f, h * 0.06f, 0.0f, 1.9f, 4.4f, true);
    g.strokePath(smile, juce::PathStrokeType(w * 0.035f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // fone: arco e conchas
    juce::Path band;
    band.addCentredArc(x + w * 0.5f, y + h * 0.58f, w * 0.33f, h * 0.30f, 0.0f, -1.75f, 1.75f, true);
    g.setColour(ui::kAccent);
    g.strokePath(band, juce::PathStrokeType(w * 0.06f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (float cx : {0.17f, 0.83f}) {
        const auto cup = juce::Rectangle<float>(x + w * (cx - 0.08f), y + h * 0.5f, w * 0.16f, h * 0.24f);
        g.setColour(ui::kAccent);
        g.fillRoundedRectangle(cup, w * 0.06f);
        g.setColour(ink);
        g.drawRoundedRectangle(cup, w * 0.06f, w * 0.03f);
    }
}
} // namespace

void SideNav::drawBrand(juce::Graphics& g, juce::Rectangle<float> r) { drawBrandMark(g, r); }

// Cada tela é um botão de verdade: recebe foco pelo teclado e aparece para leitores de tela pelo nome.
class SideNav::Item final : public juce::Button {
public:
    Item(SideNav& nav, int index) : juce::Button(nav.entries_[static_cast<size_t>(index)].label), nav_(nav), index_(index) {
        setClickingTogglesState(false);
        setTriggeredOnMouseDown(true);
        setMouseClickGrabsKeyboardFocus(false); // o contorno de foco fica só para quem navega pelo teclado
        onClick = [this] {
            if (nav_.onSelect)
                nav_.onSelect(index_);
        };
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override {
        const bool active = nav_.current_ == index_;
        auto r = getLocalBounds().toFloat().reduced(nav_.compact_ ? 8.0f : 10.0f, 2.0f);
        if (active) {
            g.setColour(ui::kAccent.withAlpha(0.14f));
            g.fillRoundedRectangle(r, 8.0f);
            g.setColour(ui::kAccent);
            g.fillRoundedRectangle(r.getX(), r.getY() + 9.0f, 3.0f, r.getHeight() - 18.0f, 1.5f);
        } else if (over || down) {
            g.setColour(juce::Colours::white.withAlpha(down ? 0.08f : 0.05f));
            g.fillRoundedRectangle(r, 8.0f);
        }
        if (hasKeyboardFocus(false)) {
            g.setColour(ui::kAccent.withAlpha(0.8f));
            g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.4f);
        }
        const auto colour = active ? ui::kAccent : (over ? ui::kText : ui::kMuted);
        const float iconX = nav_.compact_ ? r.getCentreX() - 9.0f : r.getX() + 14.0f;
        drawIcon(g, nav_.entries_[static_cast<size_t>(index_)].icon, {iconX, r.getCentreY() - 9.0f, 18.0f, 18.0f}, colour);
        if (!nav_.compact_) {
            g.setColour(active ? ui::kText : (over ? ui::kText : ui::kMuted));
            g.setFont(juce::FontOptions(14.5f, active ? juce::Font::bold : juce::Font::plain));
            g.drawText(getButtonText(), r.withTrimmedLeft(46.0f), juce::Justification::centredLeft, true);
        }
    }

private:
    SideNav& nav_;
    int index_;
};

SideNav::SideNav(AppState& s, std::vector<Entry> entries) : s_(s), entries_(std::move(entries)) {
    for (int i = 0; i < static_cast<int>(entries_.size()); ++i) {
        items_.push_back(std::make_unique<Item>(*this, i));
        addAndMakeVisible(*items_.back());
    }
    setCompact(false);
    timerCallback();
    startTimerHz(4);
}

SideNav::~SideNav() { stopTimer(); }

void SideNav::setCurrent(int index) {
    current_ = index;
    for (auto& it : items_)
        it->repaint();
}

void SideNav::setCompact(bool compact) {
    compact_ = compact;
    for (auto& it : items_)
        it->setTooltip(compact ? it->getButtonText() : juce::String());
    resized();
    repaint();
}

juce::Rectangle<int> SideNav::statusArea() const {
    return getLocalBounds().removeFromBottom(kStatusH).reduced(compact_ ? 8 : 12, 10);
}

void SideNav::resized() {
    int y = kLogoH + 6;
    int lastGroup = -1;
    for (size_t i = 0; i < items_.size(); ++i) {
        if (entries_[i].group != lastGroup) {
            if (lastGroup >= 0 || !compact_)
                y += compact_ ? 10 : kGroupH;
            lastGroup = entries_[i].group;
        }
        items_[i]->setBounds(0, y, getWidth(), kItemH);
        y += kItemH;
    }
}

void SideNav::paint(juce::Graphics& g) {
    g.fillAll(ui::kField);
    g.setColour(ui::kLine);
    g.fillRect(getWidth() - 1, 0, 1, getHeight());

    // logo e nome
    auto top = getLocalBounds().removeFromTop(kLogoH);
    if (compact_) {
        drawBrandMark(g, top.withSizeKeepingCentre(38, 38).toFloat());
    } else {
        auto lr = top.reduced(14, 0);
        drawBrandMark(g, lr.removeFromLeft(38).withSizeKeepingCentre(38, 38).toFloat());
        lr.removeFromLeft(10);
        const int cy = lr.getCentreY();
        g.setColour(ui::kText);
        g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
        g.drawText("Sucuzinho", lr.getX(), cy - 20, lr.getWidth(), 24, juce::Justification::bottomLeft, false);
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(11.5f));
        g.drawText(txt("versão ") + JUCE_APPLICATION_VERSION_STRING, lr.getX(), cy + 5, lr.getWidth(), 15,
                   juce::Justification::centredLeft, false);
    }
    g.setColour(ui::kLine);
    g.fillRect(compact_ ? 10 : 14, kLogoH, getWidth() - (compact_ ? 20 : 28), 1);

    // nomes dos grupos (só na barra larga)
    if (!compact_) {
        int lastGroup = -1;
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold).withKerningFactor(0.08f));
        for (size_t i = 0; i < items_.size(); ++i)
            if (entries_[i].group != lastGroup) {
                lastGroup = entries_[i].group;
                g.setColour(ui::kMuted.withAlpha(0.75f));
                g.drawText(txt(groupName(lastGroup)), 24, items_[i]->getY() - kGroupH + 4, getWidth() - 30, kGroupH - 6,
                           juce::Justification::centredLeft, false);
            }
    }

    // estado do áudio
    const auto st = statusArea();
    const auto dot = running_ ? (clipping_ || mode_ == 2 ? ui::kDanger : ui::kGood) : ui::kWarn;
    if (compact_) {
        g.setColour(dot);
        g.fillEllipse(st.toFloat().withSizeKeepingCentre(12.0f, 12.0f));
        return;
    }
    g.setColour(ui::kCard);
    g.fillRoundedRectangle(st.toFloat(), 10.0f);
    g.setColour(ui::kLine);
    g.drawRoundedRectangle(st.toFloat().reduced(0.5f), 10.0f, 1.0f);
    auto in = st.reduced(12, 9);
    auto row = in.removeFromTop(20);
    g.setColour(dot);
    g.fillEllipse(row.removeFromLeft(10).toFloat().withSizeKeepingCentre(8.0f, 8.0f));
    row.removeFromLeft(8);
    g.setColour(ui::kText);
    g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
    g.drawText(statusLine_, row, juce::Justification::centredLeft, true);
    g.setColour(ui::kMuted);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText(presetLine_, in.removeFromTop(18), juce::Justification::centredLeft, true);
    const char* modeText = mode_ == 2 ? "Microfone mudo" : (mode_ == 1 ? "Voz original" : "Voz modificada");
    g.setColour(mode_ == 0 ? ui::kAccent : (mode_ == 2 ? ui::kDanger : ui::kOrange));
    g.drawText(txt(modeText), in.removeFromTop(18), juce::Justification::centredLeft, true);
}

void SideNav::mouseUp(const juce::MouseEvent& e) {
    if (statusArea().contains(e.getPosition()) && onSelect)
        onSelect(0); // o cartão de estado leva ao Painel
}

void SideNav::timerCallback() {
    const auto st = s_.engine().status();
    const bool running = st.running;
    const int mode = s_.engine().muted() ? 2 : (s_.engine().effectsEnabled() ? 0 : 1);
    const auto* e = s_.current();
    const juce::String preset = e ? AppState::fromUtf8(e->preset.name) : txt("Nenhum preset");
    // Estouro real (sequência no teto) na entrada ou na saída: o ponto fica vermelho por 3 s, em qualquer tela.
    const auto clips = s_.engine().inputClips().events() + s_.engine().outputClips().events();
    const auto nowMs = juce::Time::getMillisecondCounter();
    if (clips != seenClips_) {
        if (clips > seenClips_) // o Limpar do Painel zera a contagem: só conta se subiu
            clipSince_ = nowMs;
        seenClips_ = clips;
    }
    const bool clipping = running && clipSince_ != 0 && nowMs - clipSince_ < 3000;
    const juce::String line = !running ? txt("Áudio parado") : (clipping ? txt("Sinal estourando") : txt("Áudio ligado"));
    if (running == running_ && clipping == clipping_ && mode == mode_ && preset == presetLine_ && line == statusLine_)
        return;
    clipping_ = clipping;
    running_ = running;
    mode_ = mode;
    presetLine_ = preset;
    statusLine_ = line;
    setTooltip(running ? txt("Ligado: ") + s_.engine().choice().input + "  ->  " + s_.engine().choice().output
                       : (st.message.isNotEmpty() ? st.message : txt("Áudio parado")));
    repaint(statusArea());
}
