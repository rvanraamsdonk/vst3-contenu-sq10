#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Brand.h"

/** The standalone app of a Contenu instrument: the Audio and MIDI settings panel and the app window's title bar,
    both in the house look. Everything here does nothing when the product runs as a plugin in a host.
    The app itself is JUCE's standalone wrapper: it keeps the sound (the plugin state), the audio device and the
    MIDI inputs between runs in <product>.settings. */
namespace contenu::standalone
{
    /** True when this is the standalone app (not a plugin in a host). */
    bool isStandalone();

    /** The Audio and MIDI settings panel: driver, output, sample rate, buffer, a test tone, the MIDI inputs
        (and the MIDI output when the product sends MIDI). Opens asynchronously, centred on the parent. */
    void showSettings (const brand::Product&, juce::Component* parent);
    std::unique_ptr<juce::Component> createSettingsPanel (const brand::Product&); // null when not standalone

    /** Adds "Audio and MIDI settings..." and a separator to the product's menu, in the standalone app only. */
    void addMenuItems (juce::PopupMenu&, const brand::Product&, juce::Component* parent);

    /** Dresses the app window while the editor lives: the title bar in token colours with the product badge,
        and JUCE's own "Options" button hidden (its settings are in the product's menu). On the first run it also
        switches every MIDI input on, so a keyboard plays without a visit to the settings.
        Keep one as a member of the editor. */
    class Window final : private juce::ComponentListener
    {
    public:
        Window (juce::Component& editor, const brand::Product&);
        ~Window() override;

    private:
        class Chrome;
        void componentParentHierarchyChanged (juce::Component&) override;
        void attach();

        juce::Component& editor;
        std::unique_ptr<Chrome> chrome;
        juce::Component::SafePointer<juce::Component> window;
        JUCE_DECLARE_WEAK_REFERENCEABLE (Window)
    };
}
