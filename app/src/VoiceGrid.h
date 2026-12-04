#pragma once
// Grade de vozes (presets) para o Gravador: quadrados com a miniatura em cima e o nome embaixo, fácil de achar no meio
// de muitas vozes. Clicar aplica a voz; botão direito abre o menu; Ctrl+V cola a imagem copiada como foto da voz.
#include "Ui.h"

#include <vc_core/PresetLibrary.h>

#include <functional>
#include <string>
#include <vector>

class VoiceGrid final : public juce::Component {
public:
    explicit VoiceGrid(vc::PresetLibrary& lib) : lib_(lib) { setWantsKeyboardFocus(true); }

    struct Tile {
        std::string id, name, icon;
        bool favorite = false;
    };
    void setTiles(std::vector<Tile> tiles);
    void setCurrent(const std::string& id) {
        if (id != current_) {
            current_ = id;
            repaint();
        }
    }
    const std::string& selectedId() const noexcept { return selected_; }
    void select(const std::string& id) {
        selected_ = id;
        repaint();
    }
    // Ajusta a altura à largura disponível (a grade fica dentro de um Viewport).
    void layoutFor(int width);

    std::function<void(const std::string&)> onPick;                        // clique: aplicar a voz
    std::function<void(const std::string&, juce::Point<int>)> onMenu;      // botão direito
    std::function<void(const std::string&)> onPaste;                       // Ctrl+V

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override {
        hover_ = -1;
        repaint();
    }
    bool keyPressed(const juce::KeyPress&) override;

private:
    int tileAt(juce::Point<int> p) const;
    juce::Rectangle<int> tileRect(int i) const;
    vc::PresetLibrary& lib_;
    std::vector<Tile> tiles_;
    std::string current_, selected_;
    int cols_ = 3, tileW_ = 100, tileH_ = 130, hover_ = -1;
};
