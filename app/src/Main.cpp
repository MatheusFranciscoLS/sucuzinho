#include "MainComponent.h"
#include "SetupGuide.h"
#include "Theme.h"

#include <juce_gui_extra/juce_gui_extra.h>

namespace {
// Ícone do app (janela e bandeja), desenhado em código: círculo azul com um microfone branco.
juce::Image makeAppIcon(int size) {
    juce::Image img(juce::Image::ARGB, size, size, true);
    juce::Graphics g(img);
    const auto s = static_cast<float>(size);
    g.setColour(ui::kAccent);
    g.fillEllipse(0.0f, 0.0f, s, s);
    g.setColour(juce::Colours::white);
    const float cw = s * 0.26f, ch = s * 0.40f, cx = s * 0.5f;
    g.fillRoundedRectangle(cx - cw / 2, s * 0.17f, cw, ch, cw / 2);
    g.drawEllipse(cx - s * 0.2f, s * 0.26f, s * 0.4f, s * 0.38f, s * 0.05f); // arco do suporte
    g.fillRect(cx - s * 0.025f, s * 0.64f, s * 0.05f, s * 0.12f);
    g.fillRect(cx - s * 0.12f, s * 0.75f, s * 0.24f, s * 0.05f);
    return img;
}

// O app se chamava VoiceChanger: traz presets, favoritos, sons e configurações da pasta antiga para a nova (uma vez só),
// e troca a entrada "iniciar com o Windows" do nome antigo para o novo.
void migrateFromOldName() {
    const auto appData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    const auto oldDir = appData.getChildFile("VoiceChanger");
    const auto newDir = appData.getChildFile("Sucuzinho");
    if (oldDir.isDirectory() && !newDir.exists()) {
        const bool moved = oldDir.moveFileTo(newDir) || oldDir.copyDirectoryTo(newDir); // sem conseguir mover, copia e deixa a antiga
        const auto oldSettings = newDir.getChildFile("VoiceChanger.settings");
        if (moved && oldSettings.existsAsFile())
            oldSettings.moveFileTo(newDir.getChildFile("Sucuzinho.settings"));
    }
    const juce::String runBase = R"(HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run\)";
    if (juce::WindowsRegistry::getValue(runBase + "VoiceChanger").isNotEmpty()) {
        juce::WindowsRegistry::deleteValue(runBase + "VoiceChanger");
        juce::WindowsRegistry::setValue(runBase + "Sucuzinho",
                                        "\"" + juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName() +
                                            "\" --minimizado");
    }
}
} // namespace

class VoiceChangerApplication final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String& commandLine) override {
        migrateFromOldName();
        juce::Desktop::getInstance().setDefaultLookAndFeel(&lookAndFeel_);
        mainWindow_ = std::make_unique<MainWindow>(getApplicationName() + " " + getApplicationVersion(),
                                                   commandLine.contains("--minimizado"));
        tray_ = std::make_unique<Tray>(*mainWindow_);
    }
    void shutdown() override {
        tray_ = nullptr;
        mainWindow_ = nullptr;
        juce::Desktop::getInstance().setDefaultLookAndFeel(nullptr);
    }
    void systemRequestedQuit() override { quit(); }
    // Segunda abertura (atalho, instalador): em vez de abrir outro app, traz a janela que já existe.
    void anotherInstanceStarted(const juce::String&) override {
        if (mainWindow_)
            mainWindow_->showAndRaise();
    }

private:
    class MainWindow final : public juce::DocumentWindow {
    public:
        MainWindow(const juce::String& name, bool startHidden)
            : DocumentWindow(name, ui::kBg, DocumentWindow::allButtons) {
            setUsingNativeTitleBar(true);
            content_ = new MainComponent();
            setContentOwned(content_, true);
            setResizable(true, true);
            setResizeLimits(980, 640, 3000, 2000);
            centreWithSize(getWidth(), getHeight());
            setIcon(makeAppIcon(64));
            if (auto* peer = getPeer())
                peer->setIcon(makeAppIcon(64));
            setVisible(!startHidden);
            // Primeira vez que o app abre: mostra o guia de configuração (some sozinho depois).
            if (!startHidden && !content_->state().engine().settings().getBoolValue("firstRunDone", false))
                juce::MessageManager::callAsync([this] { SetupGuide::show(content_->state()); });
        }
        // Fechar a janela só esconde (a voz continua funcionando na bandeja); "Sair" fica no menu da bandeja.
        void closeButtonPressed() override {
            if (content_->state().engine().settings().getBoolValue("closeToTray", true))
                setVisible(false);
            else
                juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
        void showAndRaise() {
            setVisible(true);
            if (isMinimised())
                setMinimised(false);
            toFront(true);
        }
        MainComponent& content() { return *content_; }

    private:
        MainComponent* content_ = nullptr;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
    };

    class Tray final : public juce::SystemTrayIconComponent {
    public:
        explicit Tray(MainWindow& w) : window_(w) {
            setIconImage(makeAppIcon(32), makeAppIcon(64));
            setIconTooltip("Sucuzinho");
        }
        void mouseUp(const juce::MouseEvent& e) override {
            if (e.mods.isRightButtonDown() || e.mods.isPopupMenu())
                return;
            window_.showAndRaise();
        }
        void mouseDown(const juce::MouseEvent& e) override {
            if (!e.mods.isPopupMenu())
                return;
            auto& eng = window_.content().state().engine();
            juce::PopupMenu m;
            m.addItem(1, juce::String::fromUTF8("Abrir o Sucuzinho"));
            m.addSeparator();
            m.addItem(2, juce::String::fromUTF8("Voz alterada ligada"), true, eng.effectsEnabled());
            m.addItem(3, juce::String::fromUTF8("Mudo"), true, eng.muted());
            m.addSeparator();
            m.addItem(4, juce::String::fromUTF8("Sair"));
            m.showMenuAsync(juce::PopupMenu::Options(), [this](int r) {
                auto& en = window_.content().state().engine();
                if (r == 1)
                    window_.showAndRaise();
                else if (r == 2)
                    en.setEffectsEnabled(!en.effectsEnabled());
                else if (r == 3)
                    en.setMuted(!en.muted());
                else if (r == 4)
                    juce::JUCEApplication::getInstance()->systemRequestedQuit();
            });
        }

    private:
        MainWindow& window_;
    };

    VcLookAndFeel lookAndFeel_;
    std::unique_ptr<MainWindow> mainWindow_;
    std::unique_ptr<Tray> tray_;
};

START_JUCE_APPLICATION(VoiceChangerApplication)
