#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Contenu brand: typefaces (Inter, Inter Display, JetBrains Mono; OFL) and the ring mark (an open ring with a dot). */
namespace contenu::brand
{
    juce::Typeface::Ptr sans();     // Inter Regular
    juce::Typeface::Ptr sansBold(); // Inter SemiBold (for bold UI text)
    juce::Typeface::Ptr display();  // Inter Display SemiBold (badges, wordmark)
    juce::Typeface::Ptr mono();     // JetBrains Mono Medium (LCD)

    /** Letter-spaced badge text ("LYRICSRADAR", "contenu"). */
    juce::Font displayFont (float height, float kerning = 0.0f);

    /** The Contenu mark in a square box: a ring open to the right, with a dot in the middle. */
    void drawMark (juce::Graphics&, juce::Rectangle<float> box, juce::Colour ring, juce::Colour dot);

    /** Third-party font licences, for the licences window. */
    juce::String fontLicences();

    /** What a Contenu product shows of itself: name (drawn in spaced caps), its dot colour (tokens: dots),
        one line on what it does, and the version text. */
    struct Product
    {
        juce::String name, tagline, version;
        juce::Colour dot;
    };

    /** The product badge: the dot, then the name in letter-spaced caps, left-aligned in the area. */
    void drawBadge (juce::Graphics&, juce::Rectangle<int> area, const Product&, juce::Colour textColour, float height = 12.5f);

    /** The maker line at the foot of the control column: the ring and "contenu", quiet. */
    void drawMaker (juce::Graphics&, juce::Rectangle<int> area, juce::Colour colour);

    /** The About box (on ink): the ring with the product's dot, name, "by contenu", tagline, version,
        copyright and a button for the licences; with `showStory`, a "How this was made" button above it. Opens asynchronously, centred on the parent. */
    void showAbout (const Product&, juce::Component* parent, std::function<void()> showLicences, std::function<void()> showStory = {});
    std::unique_ptr<juce::Component> createAboutPanel (const Product&, std::function<void()> showLicences, std::function<void()> showStory = {});

    /** Gives every default font the brand typefaces, and menus, dialogs and plain buttons the kit's look
        (token colours, key faces, LEDs for ticks). Install with the editor (SharedResourcePointer);
        call refreshColours() after colours::applyTheme(). */
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        ~LookAndFeel() override;
        juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

        void refreshColours();

        // Menus
        juce::Font getPopupMenuFont() override;
        void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
        void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& name) override;
        void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                        int& idealWidth, int& idealHeight) override;
        int getPopupMenuBorderSize() override { return 4; }

        // Plain buttons (dialogs) as small keys
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& background, bool highlighted, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

        // Alert windows (Insert bars, Replace lyrics)
        void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
        juce::Font getAlertWindowTitleFont() override;
        juce::Font getAlertWindowMessageFont() override;
        juce::Font getAlertWindowFont() override;
        int getAlertWindowButtonHeight() override { return 30; }

        void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
        void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;

    private:
        struct Holder;
        std::unique_ptr<Holder> typefaces; // keeps the loaded typefaces alive while an editor is open
    };
}
