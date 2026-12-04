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

void askText(juce::Component* parent, const juce::String& title, const juce::String& message,
             const juce::String& initial, std::function<void(juce::String)> onOk) {
    auto* w = new juce::AlertWindow(title, message, juce::MessageBoxIconType::NoIcon, parent);
    w->addTextEditor("text", initial, {});
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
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

} // namespace ui
