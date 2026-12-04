#include "VoiceGrid.h"

#include <algorithm>

namespace {
constexpr int kGap = 6, kNameH = 32, kPad = 6;
}

void VoiceGrid::setTiles(std::vector<Tile> tiles) {
    tiles_ = std::move(tiles);
    if (std::none_of(tiles_.begin(), tiles_.end(), [&](const Tile& t) { return t.id == selected_; }))
        selected_.clear();
    layoutFor(getWidth() > 0 ? getWidth() : 300);
    repaint();
}

void VoiceGrid::layoutFor(int width) {
    width = std::max(width, 120);
    cols_ = std::max(2, width / 104);
    tileW_ = (width - kGap * (cols_ + 1)) / cols_;
    tileH_ = tileW_ + kNameH;
    const int rows = (static_cast<int>(tiles_.size()) + cols_ - 1) / cols_;
    setSize(width, std::max(40, kGap + rows * (tileH_ + kGap)));
}

juce::Rectangle<int> VoiceGrid::tileRect(int i) const {
    const int r = i / cols_, c = i % cols_;
    return {kGap + c * (tileW_ + kGap), kGap + r * (tileH_ + kGap), tileW_, tileH_};
}

int VoiceGrid::tileAt(juce::Point<int> p) const {
    for (int i = 0; i < static_cast<int>(tiles_.size()); ++i)
        if (tileRect(i).contains(p))
            return i;
    return -1;
}

void VoiceGrid::paint(juce::Graphics& g) {
    if (tiles_.empty()) {
        g.setColour(ui::kMuted);
        g.setFont(juce::FontOptions(13.0f));
        g.drawFittedText(juce::String::fromUTF8("Nenhuma voz nesta pasta. Escolha uma voz em outra pasta, ajuste e use Salvar aqui."),
                         getLocalBounds().reduced(14, 18), juce::Justification::topLeft, 4);
        return;
    }
    for (int i = 0; i < static_cast<int>(tiles_.size()); ++i) {
        const auto& t = tiles_[static_cast<std::size_t>(i)];
        const auto r = tileRect(i);
        if (!r.intersects(g.getClipBounds()))
            continue;
        const bool current = t.id == current_, sel = t.id == selected_;
        g.setColour(current ? juce::Colour(ui::kAccent).withAlpha(0.20f) : sel ? juce::Colours::white.withAlpha(0.12f) : i == hover_ ? juce::Colours::white.withAlpha(0.07f) : juce::Colours::white.withAlpha(0.03f));
        g.fillRoundedRectangle(r.toFloat(), 8.0f);
        if (current) {
            g.setColour(juce::Colour(ui::kAccent));
            g.drawRoundedRectangle(r.toFloat().reduced(0.7f), 8.0f, 1.6f);
        } else if (sel) {
            g.setColour(juce::Colours::white.withAlpha(0.45f));
            g.drawRoundedRectangle(r.toFloat().reduced(0.7f), 8.0f, 1.0f);
        }
        const auto thumb = juce::Rectangle<float>(static_cast<float>(r.getX() + kPad), static_cast<float>(r.getY() + kPad),
                                                  static_cast<float>(r.getWidth() - 2 * kPad), static_cast<float>(r.getWidth() - 2 * kPad));
        ui::drawIcon(g, thumb, t.icon, lib_);
        if (t.favorite) {
            g.setColour(ui::kOrange);
            g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
            g.drawText(juce::String::fromUTF8("★"), thumb.removeFromTop(18).removeFromRight(18).toNearestInt(), juce::Justification::centred, false);
        }
        g.setColour(current ? juce::Colours::white : ui::kText);
        g.setFont(juce::FontOptions(12.0f, current ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText(juce::String::fromUTF8(t.name.c_str()), r.getX() + 4, r.getY() + r.getWidth() - kPad + 2, r.getWidth() - 8, kNameH - 2,
                         juce::Justification::centredTop, 2, 0.9f);
    }
}

void VoiceGrid::mouseMove(const juce::MouseEvent& e) {
    const int h = tileAt(e.getPosition());
    if (h != hover_) {
        hover_ = h;
        repaint();
    }
}

void VoiceGrid::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    const int i = tileAt(e.getPosition());
    if (i < 0)
        return;
    const auto id = tiles_[static_cast<std::size_t>(i)].id;
    selected_ = id;
    repaint();
    if (e.mods.isPopupMenu()) {
        if (onMenu)
            onMenu(id, e.getScreenPosition());
    } else if (onPick)
        onPick(id);
}

bool VoiceGrid::keyPressed(const juce::KeyPress& k) {
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'V' || k.getKeyCode() == 'v')) {
        if (!selected_.empty() && onPaste)
            onPaste(selected_);
        return true;
    }
    return false;
}
