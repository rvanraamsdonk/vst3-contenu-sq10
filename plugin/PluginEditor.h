#pragma once

#include "PluginProcessor.h"
#include "Layout.h"
#include "contenu/ui/Brand.h"
#include "contenu/ui/Standalone.h"

contenu::brand::Product sq10Product();

// The editor: the unit's two faces under the Contenu bar, with the cables on top. Below them sits the
// host interface: the two side-chain voltages as jacks, and what the plugin's outputs carry.
class Sq10Editor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Sq10Editor (Sq10Processor&);
    ~Sq10Editor() override;
    void resized() override;
    void showSettings (bool on);          // for the snapshot tool
    void showRear (bool on);              // for the snapshot tool
    bool isInterestedInFileDrag (const juce::StringArray&) override;   // a MIDI clip dropped on the plugin
    void filesDropped (const juce::StringArray&, int, int) override;
    void refreshNow() { timerCallback(); } // what the timer does 30 times a second

    static constexpr int baseWidth = layout::kEditorWidth;   // editor units: the MS-50's, 1085 at 100%
    static constexpr int sizeSteps[] = { 60, 75, 85, 100, 110, 125, 150, 175, 200 };

private:
    class Panel;
    void timerCallback() override;
    int baseHeight() const;
    void applyLayout();
    void promptSavePreset();
    void showMenu (juce::Component& target);
    bool sizeFits (int percent) const;
    void zeroSteps();
    void exportClip();
    void importClip();
    std::unique_ptr<juce::FileChooser> chooser;

    Sq10Processor& processor;
    struct DarkTheme { DarkTheme(); } darkTheme;   // the Contenu kit in its dark palette, before its look is built
    contenu::brand::LookAndFeel brandLook;         // menus and dialogs, as in every Contenu product
    std::unique_ptr<Panel> panel;
    contenu::standalone::Window appWindow;         // the standalone app's title bar; nothing in a host

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sq10Editor)
};

std::unique_ptr<juce::Component> createSq10StoryPanel();   // "How this was made", for the About box and the snapshot tool
