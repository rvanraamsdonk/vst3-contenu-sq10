#include "Deck.h"
#include "Theme.h"

namespace contenu::deck
{
namespace
{
    const auto& orangeTop = colours::bigKeyTop;
    const auto& orangeBottom = colours::bigKeyBottom;
    const auto& orangeBorder = colours::bigKeyBorder;
    const auto& orangeLedge = colours::bigKeyLedge;
    const auto& orangeDown = colours::bigKeyDown;
}

float breathe() // 0..1, a slow pulse for lamps that show something is running
{
    const auto t = (double) juce::Time::getMillisecondCounter() / 1000.0;
    return 0.5f + 0.5f * (float) std::sin (t * juce::MathConstants<double>::twoPi / 1.2);
}

void drawLed (juce::Graphics& g, juce::Point<float> centre, float size, bool on, float glow)
{
    const auto r = juce::Rectangle<float> (size, size).withCentre (centre);

    if (on)
    {
        g.setColour (colours::accent.withAlpha (0.35f * glow));
        g.fillEllipse (r.expanded (3.0f * glow));
        g.setColour (colours::accent);
    }
    else
    {
        g.setColour (colours::ledOff);
    }

    g.fillEllipse (r);
}

juce::Font mono (float height, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

juce::Path iconPath (Icon icon, juce::Rectangle<float> a)
{
    juce::Path p;
    const auto cx = a.getCentreX(), cy = a.getCentreY();

    switch (icon)
    {
        case Icon::undo:
        case Icon::redo:
        {
            // Arrow back (undo) or forward (redo) over a curved tail, drawn for undo then mirrored.
            const auto s = 1.0f; // a 16 px icon, centred
            p.startNewSubPath (5 * s, 3 * s); p.lineTo (2 * s, 6 * s); p.lineTo (5 * s, 9 * s);
            p.startNewSubPath (2 * s, 6 * s); p.lineTo (9.5f * s, 6 * s);
            p.addCentredArc (9.5f * s, 10 * s, 4 * s, 4 * s, 0.0f, 0.0f, juce::MathConstants<float>::pi, false);
            p.lineTo (7 * s, 14 * s);

            if (icon == Icon::redo)
                p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, 8 * s, 0.0f));

            p.applyTransform (juce::AffineTransform::translation (cx - 8 * s, cy - 8 * s));
            break;
        }
        case Icon::phone:
            p.addRoundedRectangle (cx - 4.5f, cy - 7.0f, 9.0f, 14.0f, 2.0f);
            p.startNewSubPath (cx - 1.2f, cy + 4.5f); p.lineTo (cx + 1.2f, cy + 4.5f);
            break;
        case Icon::screen:
            p.addRoundedRectangle (cx - 8.0f, cy - 6.5f, 16.0f, 10.5f, 1.5f);
            p.startNewSubPath (cx - 3.0f, cy + 7.0f); p.lineTo (cx + 3.0f, cy + 7.0f);
            p.startNewSubPath (cx, cy + 4.0f); p.lineTo (cx, cy + 7.0f);
            break;
        case Icon::sun:
            p.addEllipse (cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);
            for (int i = 0; i < 8; ++i)
            {
                const auto angle = (float) i * juce::MathConstants<float>::pi / 4.0f;
                p.startNewSubPath (cx + 5.0f * std::cos (angle), cy + 5.0f * std::sin (angle));
                p.lineTo (cx + 7.0f * std::cos (angle), cy + 7.0f * std::sin (angle));
            }
            break;
        case Icon::moon: // a crescent, opening to the upper right (filled, see drawIcon)
        {
            // The disc minus a smaller one shifted up-right, traced as one outline:
            // the outer arc the long way round, back along the inner arc.
            const auto R = 6.5f, r = 5.5f;
            const juce::Point<float> o (cx, cy), c (cx + 3.0f, cy - 3.0f);
            const auto d = o.getDistanceFrom (c);
            const auto along = (d * d + R * R - r * r) / (2.0f * d);
            const auto h = std::sqrt (R * R - along * along);
            const auto u = (c - o) / d;
            const juce::Point<float> n (-u.y, u.x);
            const auto p1 = o + u * along + n * h, p2 = o + u * along - n * h;
            const auto angle = [] (juce::Point<float> centre, juce::Point<float> pt)
                { return std::atan2 (pt.x - centre.x, centre.y - pt.y); }; // JUCE: 0 = 12 o'clock, clockwise
            const auto twoPi = juce::MathConstants<float>::twoPi;

            auto a1 = angle (o, p1), a2 = angle (o, p2);
            if (a2 < a1) a2 += twoPi;
            if (a2 - a1 < juce::MathConstants<float>::pi) a1 += twoPi; // take the long way round the outer circle
            p.addCentredArc (cx, cy, R, R, 0.0f, a1, a2, true);

            auto b1 = angle (c, p2), b2 = angle (c, p1);
            if (b2 < b1) b2 += twoPi;
            if (b2 - b1 > juce::MathConstants<float>::pi) b1 += twoPi; // the short way, inside the disc
            p.addCentredArc (c.x, c.y, r, r, 0.0f, b1, b2);
            p.closeSubPath();
            break;
        }
        case Icon::gear: // eight teeth round a hub
        {
            for (int i = 0; i < 16; ++i)
            {
                const auto angle = ((float) i - 0.5f) * juce::MathConstants<float>::pi / 8.0f;
                const auto r = (i % 4 < 2) ? 7.5f : 5.5f;
                const auto pt = juce::Point<float> (cx + r * std::cos (angle), cy + r * std::sin (angle));
                const auto pt2 = juce::Point<float> (cx + r * std::cos (angle + juce::MathConstants<float>::pi / 8.0f),
                                                     cy + r * std::sin (angle + juce::MathConstants<float>::pi / 8.0f));
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
                p.lineTo (pt2);
            }
            p.closeSubPath();
            p.addEllipse (cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);
            break;
        }
        case Icon::help: // a ring; the question mark is drawn as text
            p.addEllipse (cx - 7.5f, cy - 7.5f, 15.0f, 15.0f);
            break;
        case Icon::pin: // a push pin: round head, a collar, the needle
            p.addEllipse (cx - 3.5f, cy - 7.5f, 7.0f, 6.0f);
            p.startNewSubPath (cx - 6.0f, cy + 1.5f); p.lineTo (cx + 6.0f, cy + 1.5f);
            p.startNewSubPath (cx - 2.5f, cy - 1.5f); p.lineTo (cx - 3.5f, cy + 1.5f);
            p.startNewSubPath (cx + 2.5f, cy - 1.5f); p.lineTo (cx + 3.5f, cy + 1.5f);
            p.startNewSubPath (cx, cy + 1.5f); p.lineTo (cx, cy + 7.5f);
            break;
        case Icon::none:
            break;
    }

    return p;
}

juce::Rectangle<float> drawKeyFace (juce::Graphics& g, juce::Rectangle<float> face, bool orange, bool pressed, bool highlighted, float alpha)
{
    const auto radius = orange ? 10.0f : 7.0f;

    if (pressed)
        face = face.translated (0.0f, 2.0f);
    else
    {
        g.setColour ((orange ? orangeLedge : colours::keyShadow).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (face.translated (0.0f, 2.0f), radius);
    }

    if (orange)
    {
        if (pressed)
            g.setColour (orangeDown);
        else
            g.setGradientFill ({ orangeTop.withMultipliedAlpha (alpha), 0.0f, face.getY(), orangeBottom.withMultipliedAlpha (alpha), 0.0f, face.getBottom(), false });

        g.fillRoundedRectangle (face, radius);
        g.setColour (orangeBorder.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (face, radius, 1.0f);
    }
    else
    {
        auto top = pressed ? colours::keyBottom.darker (colours::dark ? 0.25f : 0.05f) : colours::keyTop;
        auto bottom = pressed ? colours::keyBottom : colours::keyBottom;

        if (highlighted && ! pressed)
            top = top.brighter (0.03f);

        g.setGradientFill ({ top.withMultipliedAlpha (alpha), 0.0f, face.getY(), bottom.withMultipliedAlpha (alpha), 0.0f, face.getBottom(), false });
        g.fillRoundedRectangle (face, radius);

        if (pressed) // inner shadow along the top edge
        {
            g.setColour (juce::Colours::black.withAlpha (0.10f));
            g.fillRoundedRectangle (face.withHeight (3.0f).translated (0.0f, 0.5f).reduced (2.0f, 0.0f), 1.5f);
        }

        g.setColour (colours::keyBorder.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (face, radius, 1.0f);
    }

    return face;
}

//==============================================================================
Key::Key (const juce::String& face, const juce::String& captionText, Style s)
    : juce::Button (face), caption (captionText), style (s)
{
    hasLed = s == Style::normal;
    setWantsKeyboardFocus (false); // taps go through the editor's key handling
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Key::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto faceHeight = style == Style::small ? bounds.getHeight() - 2.0f
                          : style == Style::orange ? bounds.getHeight() - 2.0f
                          : (float) keyHeight;
    const auto pressed = down || (getToggleState() && style != Style::orange);
    auto face = bounds.withHeight (faceHeight).reduced (0.5f);
    const auto alpha = isEnabled() ? 1.0f : 0.4f;

    face = drawKeyFace (g, face, style == Style::orange, pressed, highlighted, alpha);

    // Face: icon and/or text.
    const auto textColour = (style == Style::orange ? juce::Colours::white
                             : pressed ? colours::text : colours::keyText).withMultipliedAlpha (alpha);
    auto content = face.reduced (6.0f, 2.0f);

    if (icon != Icon::none)
    {
        const auto hasText = getButtonText().isNotEmpty();
        auto iconArea = hasText ? content.removeFromLeft (18.0f) : content;

        if (hasText && style == Style::small)
            content.removeFromLeft (2.0f);

        g.setColour (textColour);

        if (icon == Icon::moon)
        {
            g.fillPath (iconPath (icon, iconArea));
        }
        else
        {
            g.strokePath (iconPath (icon, iconArea), juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            if (icon == Icon::help)
            {
                g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
                g.drawText ("?", iconArea.withSizeKeepingCentre (16.0f, 16.0f).translated (0.0f, 0.5f), juce::Justification::centred);
            }
        }
    }

    if (getButtonText().isNotEmpty())
    {
        const auto size = style == Style::orange ? 15.0f : style == Style::small ? 10.5f : 11.0f;
        g.setColour (textColour);
        g.setFont (juce::FontOptions (size, juce::Font::bold).withKerningFactor (style == Style::orange ? 0.18f : 0.08f));
        g.drawFittedText (getButtonText(), content.toNearestInt(),
                          icon != Icon::none && style == Style::small ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.8f);
    }

    if (style != Style::normal)
        return;

    auto below = bounds.withTrimmedTop ((float) keyHeight + 4.0f);

    if (hasLed)
        drawLed (g, { below.getCentreX(), below.getY() + 6.0f }, 6.0f, getToggleState());

    if (caption.isNotEmpty())
    {
        g.setColour (colours::muted.withMultipliedAlpha (alpha));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold).withKerningFactor (0.1f));
        g.drawFittedText (caption, below.withTrimmedTop (hasLed ? 14.0f : 4.0f).withHeight (14.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.7f);
    }
}

//==============================================================================
void Lamp::set (const juce::String& newText, bool on)
{
    if (newText != text || on != lit || on)
    {
        text = newText;
        lit = on;
        repaint();
    }
}

void Lamp::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (colours::background.darker (colours::dark ? 0.2f : 0.03f));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (colours::rule);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    drawLed (g, { r.getCentreX(), r.getCentreY() - 9.0f }, 8.0f, lit, lit ? breathe() : 1.0f);
    g.setColour (colours::muted);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold).withKerningFactor (0.14f));
    g.drawFittedText (text, r.withTrimmedTop (r.getHeight() / 2.0f).toNearestInt(), juce::Justification::centredTop, 1, 0.7f);
}

//==============================================================================
void Lcd::setState (const State& newState)
{
    if (newState == state)
        return;

    // The beat pulse changes every frame while playing: repaint only the dots then, so the big
    // stroked position (slow in the software renderer on Windows) isn't redrawn 60 times a second.
    auto onlyBeat = state, next = newState;
    onlyBeat.beat = next.beat = -1;
    onlyBeat.pulse = next.pulse = 0.0f;
    const auto dotsOnly = onlyBeat == next;

    state = newState;

    if (dotsOnly)
        repaint (getLocalBounds().reduced (16, 12).removeFromBottom (18));
    else
        repaint();
}

void Lcd::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::lcdBg);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    auto area = getLocalBounds().reduced (16, 12);
    auto bottom = area.removeFromBottom (18);
    area.removeFromBottom (2);

    // The position, big and bold: the bundled mono has one weight, so the glyph outlines get a stroke.
    const auto posHeight = juce::jmin (58.0f, (float) area.getHeight() + 4.0f);

    // Skipped when only the beat dots are repainted (see setState).
    if (! g.clipRegionIntersects (area.withTrimmedBottom (4)))
        return paintDots (g, bottom);

    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (mono (posHeight), state.position, 0.0f, 0.0f);
    juce::Path digits;
    glyphs.createPath (digits);
    auto posWidth = 0;

    if (! digits.isEmpty())
    {
        const auto b = digits.getBounds();
        const auto scale = juce::jmin (1.0f, (float) area.getWidth() * 0.66f / b.getWidth());
        digits.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getY()).scaled (scale)
                                   .translated ((float) area.getX(), (float) area.getCentreY() - b.getHeight() * scale * 0.5f));
        g.setColour (colours::lcdBright);
        g.fillPath (digits);
        g.strokePath (digits, juce::PathStrokeType (posHeight * 0.05f * scale, juce::PathStrokeType::curved));
        posWidth = (int) std::ceil (b.getWidth() * scale) + 12;
    }

    auto right = area.withTrimmedLeft (posWidth);
    g.setColour (colours::lcdText);
    g.setFont (mono (14.0f, true));
    g.drawFittedText (state.section.toUpperCase(), right.removeFromTop (20), juce::Justification::topRight, 1, 0.8f);
    g.setColour (colours::lcdDim);
    g.drawFittedText (state.status.toUpperCase(), right.removeFromTop (20), juce::Justification::topRight, 1, 0.8f);
    paintDots (g, bottom);
}

void Lcd::paintDots (juce::Graphics& g, juce::Rectangle<int> bottom)
{
    const auto beats = juce::jlimit (1, 12, state.beats);
    for (int i = 0; i < beats; ++i)
    {
        const auto dot = juce::Rectangle<float> ((float) bottom.getX() + (float) i * 17.0f, (float) bottom.getCentreY() - 4.5f, 9.0f, 9.0f);

        if (i == state.beat) // the Contenu mark: an open ring round the lit dot, fading through the beat
        {
            constexpr auto gap = juce::MathConstants<float>::pi * 40.0f / 180.0f;
            const auto c = dot.getCentre();
            juce::Path ring;
            ring.addCentredArc (c.x, c.y, 7.5f, 7.5f, 0.0f, juce::MathConstants<float>::halfPi + gap,
                                juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi - gap, true);
            g.setColour (colours::lcdText.withAlpha (0.3f + 0.7f * state.pulse));
            g.strokePath (ring, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (colours::lcdBright);
        }
        else
        {
            g.setColour (colours::lcdOff);
        }

        g.fillEllipse (dot);
    }

    g.setColour (colours::lcdText);
    g.setFont (mono (15.0f));
    g.drawText (state.tempo, bottom, juce::Justification::centredRight);
}

//==============================================================================
ScreenWindow::ScreenWindow (const juce::String& title, std::function<void()> onClose)
    : juce::DocumentWindow (title, colours::editorBg, juce::DocumentWindow::allButtons),
      onCloseCallback (std::move (onClose))
{
    setUsingNativeTitleBar (true);
    setResizable (true, false);
    setResizeLimits (320, 200, 10000, 10000);
}

ScreenWindow::~ScreenWindow()
{
    clearContentComponent();
}

void ScreenWindow::show (juce::Component& content)
{
    setContentNonOwned (&content, false);
    centreWithSize (1280, 720);
    setVisible (true);
}

void ScreenWindow::toggleFullScreen()
{
    if (! fullScreen)
    {
        const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());

        if (display == nullptr)
            return;

        windowedBounds = getBounds();
        wasOnTop = isAlwaysOnTop();
        fullScreen = true;
        setUsingNativeTitleBar (false);
        setTitleBarHeight (0);
        setResizable (false, false);
        setAlwaysOnTop (true); // above the taskbar / menu bar while it covers the display
        setBounds (display->totalArea);
    }
    else
    {
        fullScreen = false;
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        setAlwaysOnTop (wasOnTop);
        setBounds (windowedBounds);
    }

    toFront (true);
    resized();
}

void ScreenWindow::addPinKey (bool pinned, std::function<void (bool)> onChange)
{
    pinKey = std::make_unique<PinKey> (*this, pinned, std::move (onChange));
    addAndMakeVisible (*pinKey);
    resized();
}

void ScreenWindow::resized()
{
    juce::DocumentWindow::resized();

    if (pinKey != nullptr)
    {
        pinKey->setVisible (! fullScreen);
        pinKey->place (getContentComponentBorder().subtractedFrom (getLocalBounds()));
        pinKey->toFront (false);
    }
}

//==============================================================================
PinKey::PinKey (juce::TopLevelWindow& w, bool pinned, std::function<void (bool)> onChange)
    : window (w)
{
    key.setIcon (Icon::pin);
    key.setClickingTogglesState (true);
    key.setToggleState (pinned, juce::dontSendNotification);
    key.setTooltip ("Always on top");
    key.onClick = [this, onChange = std::move (onChange)]
    {
        const auto on = key.getToggleState();
        window.setAlwaysOnTop (on);
        if (onChange)
            onChange (on);
    };
    addAndMakeVisible (key);
    window.setAlwaysOnTop (pinned);
}

void PinKey::place (juce::Rectangle<int> content)
{
    setBounds (content.getRight() - size - 8, content.getY() + 8, size, size);
}

void PinKey::resized()
{
    key.setBounds (getLocalBounds());
}

void ScreenWindow::closeButtonPressed()
{
    if (onCloseCallback)
        onCloseCallback(); // the owner deletes this window
}

bool ScreenWindow::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::F11Key)
    {
        toggleFullScreen();
        return true;
    }

    if (key == juce::KeyPress::escapeKey && fullScreen)
    {
        toggleFullScreen();
        return true;
    }

    return juce::DocumentWindow::keyPressed (key);
}
} // namespace contenu::deck
