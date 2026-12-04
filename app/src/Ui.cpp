#include "Ui.h"

#include <map>

namespace ui {

namespace {
const char* glyph(const std::string& id) {
    static const std::map<std::string, const char*> m = {
        {"mic", "🎤"},        {"male", "👨"},    {"female", "👩"},    {"child", "🧒"},     {"robot", "🤖"},
        {"alien", "👽"},      {"monster", "👹"}, {"giant", "🗿"},     {"cartoon", "🐭"},   {"synth", "🎹"},
        {"narrator", "🎙"},   {"distortion", "⚡"}, {"radio", "📻"},   {"megaphone", "📣"}, {"phone", "☎"},
        {"echo", "🔁"},       {"reverb", "🏛"},  {"wave", "〰"},      {"water", "🌊"},     {"space", "🚀"},
        {"metal", "⚙"},       {"creature", "🐉"}, {"tape", "📼"},     {"ghost", "👻"},     {"star", "⭐"},
        {"heart", "❤"},       {"fire", "🔥"},    {"bolt", "⚡"},      {"music", "🎵"},     {"skull", "💀"},
        {"computer", "💻"},   {"game", "🎮"},     {"clone", "👥"},     {"wizard", "🧙"},    {"stadium", "🏟"},  {"whisper", "🤫"}};
    const auto it = m.find(id);
    return it == m.end() ? "🎤" : it->second;
}

juce::Image loadImage(const std::filesystem::path& p) {
    static std::map<std::string, juce::Image> cache;
    const auto key = p.string();
    if (const auto it = cache.find(key); it != cache.end())
        return it->second;
    auto img = juce::ImageFileFormat::loadFrom(juce::File(juce::String(p.wstring().c_str())));
    cache[key] = img;
    return img;
}
} // namespace

void drawIcon(juce::Graphics& g, juce::Rectangle<float> r, const std::string& iconRef, vc::PresetLibrary& lib) {
    if (iconRef.rfind("file:", 0) == 0) {
        if (const auto path = lib.iconPath(iconRef)) {
            const auto img = loadImage(*path);
            if (img.isValid()) {
                g.saveState();
                juce::Path clip;
                clip.addRoundedRectangle(r, 6.0f);
                g.reduceClipRegion(clip);
                g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
                g.restoreState();
                return;
            }
        }
    }
    const std::string name = iconRef.rfind("builtin:", 0) == 0 ? iconRef.substr(8) : "mic";
    const auto hue = static_cast<float>(std::hash<std::string>{}(name) % 360) / 360.0f;
    g.setColour(juce::Colour::fromHSV(hue, 0.45f, 0.38f, 1.0f));
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(r.getHeight() * 0.55f));
    g.drawText(juce::String::fromUTF8(glyph(name)), r, juce::Justification::centred, false);
}

void drawCard(juce::Graphics& g, juce::Rectangle<float> r) {
    g.setColour(kCard);
    g.fillRoundedRectangle(r, 12.0f);
    g.setColour(kLine);
    g.drawRoundedRectangle(r.reduced(0.5f), 12.0f, 1.0f);
}

float chipWidth(const juce::String& text) {
    return juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)), text) + 16.0f;
}

float drawChip(juce::Graphics& g, float x, float y, const juce::String& text, juce::Colour colour, float h) {
    const float w = chipWidth(text);
    g.setColour(colour.withAlpha(0.16f));
    g.fillRoundedRectangle(x, y, w, h, h / 2.0f);
    g.setColour(colour);
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.drawText(text, juce::Rectangle<float>(x, y, w, h), juce::Justification::centred, false);
    return w;
}

namespace {
juce::StringArray keyParts(const juce::String& combo) {
    juce::StringArray parts;
    parts.addTokens(combo, "+", {});
    parts.trim();
    parts.removeEmptyStrings();
    if (combo.trim().endsWith("+")) // a própria tecla "+"
        parts.add("+");
    return parts;
}
juce::Font keyFont(float h) { return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), h * 0.55f, juce::Font::plain)); }
} // namespace

float keycapsWidth(const juce::String& combo, float h) {
    float w = 0.0f;
    for (const auto& p : keyParts(combo))
        w += std::max(h, juce::GlyphArrangement::getStringWidth(keyFont(h), p) + h * 0.6f) + 5.0f;
    return std::max(0.0f, w - 5.0f);
}

float drawKeycaps(juce::Graphics& g, float x, float cy, const juce::String& combo, float h) {
    const float x0 = x;
    const auto font = keyFont(h);
    for (const auto& p : keyParts(combo)) {
        const float w = std::max(h, juce::GlyphArrangement::getStringWidth(font, p) + h * 0.6f);
        const juce::Rectangle<float> k(x, cy - h / 2.0f, w, h);
        g.setColour(kButton);
        g.fillRoundedRectangle(k, 5.0f);
        g.setColour(kLine.brighter(0.25f));
        g.drawRoundedRectangle(k.reduced(0.5f), 5.0f, 1.0f);
        g.setColour(kLine.brighter(0.25f));
        g.fillRect(k.getX() + 3.0f, k.getBottom() - 2.0f, k.getWidth() - 6.0f, 1.0f); // "base" da tecla
        g.setColour(kText);
        g.setFont(font);
        g.drawText(p, k.withTrimmedBottom(1.0f), juce::Justification::centred, false);
        x += w + 5.0f;
    }
    return std::max(0.0f, x - x0 - 5.0f);
}

void KeyButton::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(down ? kField.brighter(0.05f) : kField);
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(waiting_ ? kWarn : (highlighted && isEnabled() ? kAccent.withAlpha(0.7f) : kLine));
    g.drawRoundedRectangle(r, 8.0f, waiting_ ? 1.5f : 1.0f);
    if (hasKeyboardFocus(true)) {
        g.setColour(kAccent.withAlpha(0.8f));
        g.drawRoundedRectangle(r.expanded(1.0f), 9.0f, 1.5f);
    }
    const auto label = getButtonText();
    const auto inner = r.reduced(10.0f, 0.0f);
    if (waiting_ || !isEnabled() || label.isEmpty() || label.startsWithChar('(') || label == "-") {
        g.setColour(waiting_ ? kWarn : kMuted.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f));
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(waiting_ ? label : txt("sem atalho"), inner, juce::Justification::centredLeft, true);
        return;
    }
    drawKeycaps(g, inner.getX(), inner.getCentreY(), label, std::min(22.0f, r.getHeight() - 8.0f));
}

void askText(juce::Component* parent, const juce::String& title, const juce::String& message,
             const juce::String& initial, std::function<void(juce::String)> onOk) {
    auto* w = new juce::AlertWindow(title, message, juce::MessageBoxIconType::NoIcon, parent);
    w->addTextEditor("text", initial, {});
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    focusFirstField(w);
    juce::Component::SafePointer<juce::Component> self(parent);
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create([self, w, onOk = std::move(onOk)](int result) {
                           if (result != 1)
                               return;
                           const auto text = w->getTextEditorContents("text").trim();
                           if (text.isNotEmpty())
                               onOk(text);
                       }),
                       true);
}

void confirm(const juce::String& title, const juce::String& message, std::function<void()> onYes) {
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                     .withTitle(title)
                                     .withMessage(message)
                                     .withButton(juce::String("Sim"), 1)
                                     .withButton(juce::String::fromUTF8("Não"), 0),
                                 [onYes = std::move(onYes)](int result) {
                                     if (result == 1)
                                         onYes();
                                 });
}

void showMessage(const juce::String& title, const juce::String& message, bool error) {
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(error ? juce::MessageBoxIconType::WarningIcon
                                                         : juce::MessageBoxIconType::InfoIcon)
                                     .withTitle(title)
                                     .withMessage(message)
                                     .withButton(juce::String("OK"), 1),
                                 nullptr);
}

void focusFirstField(juce::AlertWindow* window) {
    juce::Component::SafePointer<juce::AlertWindow> safe(window);
    juce::MessageManager::callAsync([safe] {
        if (safe == nullptr)
            return;
        for (auto* c : safe->getChildren())
            if (auto* editor = dynamic_cast<juce::TextEditor*>(c)) {
                editor->grabKeyboardFocus();
                editor->selectAll();
                return;
            }
    });
}

} // namespace ui
