#include "MainComponent.h"
#include "SideNav.h"
#include "SelfTest.h"
#include "DiagnosticReport.h"
#include "SetupGuide.h"
#include "Theme.h"

#include <SucuzinhoAssets.h>

#include <juce_gui_extra/juce_gui_extra.h>

namespace {
// Ícone do app (janela e bandeja): o copo de suco da logo, embutido no programa (assets/icon-256.png).
juce::Image makeAppIcon(int size) {
    const auto img = juce::ImageFileFormat::loadFrom(SucuzinhoAssets::icon256_png, SucuzinhoAssets::icon256_pngSize);
    return img.isValid() ? img.rescaled(size, size, juce::Graphics::highResamplingQuality) : juce::Image();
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
    // Só para desenvolvimento: "--instancia-teste" abre uma segunda janela (título com [teste]) sem fechar a do uso diário.
    static bool testInstance() { return juce::JUCEApplicationBase::getCommandLineParameters().contains("--instancia-teste"); }
    bool moreThanOneInstanceAllowed() override { return testInstance(); }

    void initialise(const juce::String& commandLine) override {
        // Desenvolvimento: "--gerar-icone <pasta>" grava icon-<N>.png (16 a 256 px) a partir da marca vetorial e sai.
        if (const auto i = commandLine.indexOf("--gerar-icone"); i >= 0) {
            const juce::File dir(commandLine.substring(i + 13).upToFirstOccurrenceOf(" --", false, false).trim().unquoted());
            dir.createDirectory();
            for (int size : {16, 20, 24, 32, 40, 48, 64, 128, 256}) {
                juce::Image img(juce::Image::ARGB, size, size, true);
                {
                    juce::Graphics g(img);
                    SideNav::drawBrand(g, juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(size), static_cast<float>(size)));
                }
                juce::PNGImageFormat png;
                const auto out = dir.getChildFile("icon-" + juce::String(size) + ".png");
                out.deleteFile();
                if (auto stream = out.createOutputStream())
                    png.writeImageToStream(img, *stream);
            }
            quit();
            return;
        }
        if (const auto i = commandLine.indexOf("--autoteste-onda"); i >= 0) {
            runWaveSelfTest(juce::File(commandLine.substring(i + 16).trim().unquoted()));
            quit();
            return;
        }
        if (const auto i = commandLine.indexOf("--definir-padrao"); i >= 0) {
            runDefaultMicSet(commandLine.substring(i + 16).trim().unquoted());
            quit();
            return;
        }
        if (const auto i = commandLine.indexOf("--ler-padrao"); i >= 0) {
            runDefaultMicRead(juce::File(commandLine.substring(i + 12).trim().unquoted()));
            quit();
            return;
        }
        if (const auto i = commandLine.indexOf("--autoteste-padrao"); i >= 0) {
            runDefaultMicSelfTest(juce::File(commandLine.substring(i + 18).trim().unquoted()));
            quit();
            return;
        }
        if (const auto i = commandLine.indexOf("--autoteste-colar"); i >= 0) {
            runPasteSelfTest(juce::File(commandLine.substring(i + 17).trim().unquoted()));
            quit();
            return;
        }
        if (const auto i = commandLine.indexOf("--autoteste-exportar"); i >= 0) {
            runExportSelfTest(juce::File(commandLine.substring(i + 20).trim().unquoted()));
            quit();
            return;
        }
        migrateFromOldName();
        const auto longIdx = commandLine.indexOf("--autoteste-longa");
        juce::Desktop::getInstance().setDefaultLookAndFeel(&lookAndFeel_);
        mainWindow_ = std::make_unique<MainWindow>(getApplicationName() + " " + getApplicationVersion() + (testInstance() ? " [teste]" : ""),
                                                   commandLine.contains("--minimizado"));
        tray_ = std::make_unique<Tray>(*mainWindow_);
        if (const auto i = commandLine.indexOf("--autoteste-queda"); i >= 0) { // desenvolvimento: grava, derruba o áudio no meio e confere que a gravação parou sozinha
            const juce::File out(commandLine.substring(i + 17).trim().unquoted());
            juce::Timer::callAfterDelay(6000, [this] { mainWindow_->content().recorder().toggleRecordFromOutside(); });
            juce::Timer::callAfterDelay(9000, [this] {
                auto c = mainWindow_->content().state().engine().choice();
                c.input = {}; // some o microfone: o motor fecha e para de rodar
                mainWindow_->content().state().engine().setChoice(c);
            });
            juce::Timer::callAfterDelay(14000, [this, out] {
                auto& rec = mainWindow_->content().recorder();
                juce::String r;
                r << "gravando_no_fim: " << (rec.isRecording() ? "sim" : "nao") << "\n"
                  << "ultimo_aviso: " << rec.lastToast() << "\n"
                  << "audio_rodando: " << (mainWindow_->content().state().engine().running() ? "sim" : "nao") << "\n"
                  << "tem_gravacao_guardada: " << (rec.hasUnsaved() ? "sim" : "nao") << "\n";
                out.replaceWithText(r);
                juce::JUCEApplication::getInstance()->quit();
            });
        }
        if (const auto i = commandLine.indexOf("--relatorio-em"); i >= 0) { // desenvolvimento: "--relatorio-em <segundos> <arquivo>" grava o relatório de diagnóstico e sai
            const auto a = juce::StringArray::fromTokens(commandLine.substring(i + 14).trim(), " ", "\"");
            if (a.size() >= 2) {
                const juce::File out(a[1].unquoted());
                juce::Timer::callAfterDelay(a[0].getIntValue() * 1000, [this, out] {
                    out.replaceWithText(buildDiagnosticReport(mainWindow_->content().state()));
                    juce::JUCEApplication::getInstance()->quit();
                });
            }
        }
        if (const auto i = commandLine.indexOf("--sair-em"); i >= 0) { // desenvolvimento: faz o mesmo que "Sair" da bandeja depois de N segundos
            const int segundos = commandLine.substring(i + 9).trim().getIntValue();
            juce::Timer::callAfterDelay(segundos * 1000, [] { juce::JUCEApplication::getInstance()->systemRequestedQuit(); });
        }
        if (const auto i = commandLine.indexOf("--capturar-telas"); i >= 0) { // desenvolvimento: "--instancia-teste --capturar-telas <pasta>"
            const juce::File dir(commandLine.substring(i + 16).trim().unquoted());
            mainWindow_->setContentComponentSize(1280, 800);
            juce::MessageManager::callAsync([this, dir] {
                mainWindow_->content().captureScreens(dir, [] { juce::MessageManager::callAsync([] { juce::JUCEApplication::getInstance()->quit(); }); });
            });
        }
        if (longIdx >= 0) { // desenvolvimento: "--autoteste-longa <minutos> <relatorio>"
            juce::StringArray a = juce::StringArray::fromTokens(commandLine.substring(longIdx + 17).trim(), " ", "\"");
            if (a.size() >= 2)
                longTest_ = std::make_unique<LongRecordingSelfTest>(mainWindow_->content().state().engine(), a[0].getDoubleValue(), juce::File(a[1].unquoted()),
                                                                    [] { juce::MessageManager::callAsync([] { juce::JUCEApplication::getInstance()->quit(); }); });
        }
    }
    void shutdown() override {
        longTest_ = nullptr;
        tray_ = nullptr;
        mainWindow_ = nullptr;
        juce::Desktop::getInstance().setDefaultLookAndFeel(nullptr);
    }
    void systemRequestedQuit() override {
        if (mainWindow_ && mainWindow_->content().hasUnsavedRecording()) {
            mainWindow_->showAndRaise();
            ui::confirm(juce::String::fromUTF8("Gravação não salva"),
                        juce::String::fromUTF8("Há uma gravação ou edição que ainda não foi salva no Gravador. Sair mesmo? A gravação original fica guardada e o Sucuzinho oferece recuperá-la na próxima abertura, mas as edições feitas depois dela se perdem."),
                        [] { juce::JUCEApplication::getInstance()->quit(); });
            return;
        }
        quit();
    }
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
            setResizeLimits(1044, 640, 3000, 2000); // 980 de tela + 64 da barra lateral estreita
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
    std::unique_ptr<LongRecordingSelfTest> longTest_;
};

START_JUCE_APPLICATION(VoiceChangerApplication)
