#pragma once
#include "AppState.h"
#include "AudioEngine.h"
#include "DashboardPage.h"
#include "EditorPage.h"
#include "Hotkeys.h"
#include "HotkeysPage.h"
#include "LibraryPage.h"
#include "RecorderPage.h"
#include "SettingsPage.h"
#include "SideNav.h"
#include "Text.h"
#include "SoundboardPage.h"

#include <juce_gui_basics/juce_gui_basics.h>

class MainComponent final : public juce::Component, public juce::DragAndDropContainer {
public:
    MainComponent();
    ~MainComponent() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    AppState& state() { return state_; }
    RecorderPage& recorder() { return recorder_; } // só para os autotestes de desenvolvimento
    bool hasUnsavedRecording() const { return recorder_.hasUnsaved(); }
    // Desenvolvimento: salva um PNG de cada tela (e de cada categoria das Configurações) em <pasta>, sem usar o mouse.
    void captureScreens(const juce::File& dir, std::function<void()> done);

private:
    AudioEngine engine_;
    AppState state_{engine_};
    DashboardPage dashboard_{state_};
    LibraryPage library_{state_};
    EditorPage editor_{state_};
    Hotkeys hotkeys_{state_};
    RecorderPage recorder_{state_, hotkeys_};
    SoundboardPage soundboardPage_{state_, hotkeys_};
    HotkeysPage hotkeysPage_{state_, hotkeys_};
    SettingsPage settings_{state_};
    SideNav nav_{state_,
                 {{txt("Painel"), SideNav::Icon::Gauge, 0},
                  {"Biblioteca", SideNav::Icon::Library, 0},
                  {"Editor", SideNav::Icon::Sliders, 0},
                  {"Gravador", SideNav::Icon::Record, 1},
                  {"Soundboard", SideNav::Icon::Pads, 1},
                  {txt("Atalhos"), SideNav::Icon::Keys, 2},
                  {txt("Configurações"), SideNav::Icon::Gear, 2}}};
    std::vector<juce::Component*> pages_;

    void showPage(int index);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
