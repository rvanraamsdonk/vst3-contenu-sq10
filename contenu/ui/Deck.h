#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Contenu hardware-style controls: keys with an LED and a caption, the lamp, the LCD readout and the
    second-screen window. Colours come from Theme.h (light or dark). See contenu/DESIGN.md for when to use which. */
namespace contenu::deck
{
enum class Icon { none, undo, redo, phone, screen, sun, moon, gear, help, pin };

/** A hardware key. Normal keys show an LED and a caption under the key face; the toggle state lights the LED
    and draws the key pressed in. Small keys (header) have no LED or caption. The orange key is the big action. */
class Key final : public juce::Button
{
public:
    enum class Style { normal, small, orange };

    Key (const juce::String& face, const juce::String& caption = {}, Style = Style::normal);

    void setIcon (Icon newIcon) { icon = newIcon; repaint(); }
    void setStyle (Style newStyle) { style = newStyle; repaint(); }
    void setCaption (const juce::String& newCaption) { caption = newCaption; repaint(); }
    void setHasLed (bool shouldHaveLed) { hasLed = shouldHaveLed; repaint(); }

    static constexpr int keyHeight = 40, smallHeight = 30, normalTotalHeight = 72;

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::String caption;
    Style style;
    Icon icon = Icon::none;
    bool hasLed = true;
};

/** A lamp in the big key's place (Listen mode): an LED that breathes while listening, and a word. */
class Lamp final : public juce::Component
{
public:
    void set (const juce::String& newText, bool on);
    void paint (juce::Graphics&) override;

private:
    juce::String text;
    bool lit = false;
};

/** The dark readout: section and position, a status line, beat dots and tempo. */
class Lcd final : public juce::Component
{
public:
    struct State
    {
        juce::String section, position, tempo, status; // status: e.g. STOPPED, under the section
        int beats = 4, beat = -1; // beat: lit dot (0-based), -1 = none
        float pulse = 0.0f;       // 0..1, fades through each beat

        bool operator== (const State&) const = default;
    };

    void setState (const State&);
    void paint (juce::Graphics&) override;

private:
    State state;
    void paintDots (juce::Graphics&, juce::Rectangle<int> bottom); // beat dots and tempo
};

/** A small toggle key with a pin that keeps its window above all other apps (always on top). The window
    adds it as a child and places it; clicking it calls setAlwaysOnTop and reports the new state. */
class PinKey final : public juce::Component
{
public:
    PinKey (juce::TopLevelWindow& window, bool pinned, std::function<void (bool)> onChange);

    static constexpr int size = Key::smallHeight;
    void place (juce::Rectangle<int> windowContent); // top-right corner of the content area
    void resized() override;

private:
    juce::TopLevelWindow& window;
    Key key { {}, {}, Key::Style::small };
};

/** A window for a second monitor or the booth: hosts one view, double-click (wire it to toggleFullScreen)
    or F11 toggles full screen, Esc leaves it. */
class ScreenWindow : public juce::DocumentWindow
{
public:
    ScreenWindow (const juce::String& title, std::function<void()> onClose);
    ~ScreenWindow() override;

    void show (juce::Component& content); // not owned; call once the content exists
    void toggleFullScreen();

    /** Adds the pin key (always on top) in the top-right corner; it hides in full screen. */
    void addPinKey (bool pinned, std::function<void (bool)> onChange);
    void resized() override;

    void closeButtonPressed() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isFullScreenNow() const { return fullScreen; }
    juce::BorderSize<int> getBorderThickness() const override { return fullScreen ? juce::BorderSize<int>() : juce::DocumentWindow::getBorderThickness(); }

private:
    std::function<void()> onCloseCallback;
    std::unique_ptr<PinKey> pinKey;
    // Full screen is a borderless window over one display, not the OS kiosk mode: kiosk mode changes
    // the host application's own presentation (macOS can throw and take the DAW down).
    bool fullScreen = false, wasOnTop = false;
    juce::Rectangle<int> windowedBounds;
};

juce::Path iconPath (Icon, juce::Rectangle<float> area);
juce::Font mono (float height, bool bold = false);
/** A key face (gradient, outline, ledge; pressed sits 2 px lower). Returns the face as drawn, for the text.
    Used by Key and by the look-and-feel for plain buttons in dialogs. */
juce::Rectangle<float> drawKeyFace (juce::Graphics&, juce::Rectangle<float> face, bool orange, bool pressed, bool highlighted, float alpha = 1.0f);
void drawLed (juce::Graphics&, juce::Point<float> centre, float size, bool on, float glow = 1.0f);
float breathe(); // 0..1, a slow pulse for lamps that show something is running
} // namespace contenu::deck
