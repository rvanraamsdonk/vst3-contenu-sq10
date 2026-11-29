#include "Brand.h"
#include "Theme.h"
#include "Deck.h"
#include "FontData.h"

namespace contenu::brand
{
namespace
{
    juce::Typeface::Ptr load (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }

    /** Loaded once and shared; lives while an editor holds the look-and-feel (no statics past shutdown). */
    struct Typefaces
    {
        juce::Typeface::Ptr sans     = load (FontData::InterRegular_ttf, FontData::InterRegular_ttfSize);
        juce::Typeface::Ptr sansBold = load (FontData::InterSemiBold_ttf, FontData::InterSemiBold_ttfSize);
        juce::Typeface::Ptr display  = load (FontData::InterDisplaySemiBold_ttf, FontData::InterDisplaySemiBold_ttfSize);
        juce::Typeface::Ptr mono     = load (FontData::JetBrainsMonoMedium_ttf, FontData::JetBrainsMonoMedium_ttfSize);
    };
}

juce::Typeface::Ptr sans()     { return juce::SharedResourcePointer<Typefaces>()->sans; }
juce::Typeface::Ptr sansBold() { return juce::SharedResourcePointer<Typefaces>()->sansBold; }
juce::Typeface::Ptr display()  { return juce::SharedResourcePointer<Typefaces>()->display; }
juce::Typeface::Ptr mono()     { return juce::SharedResourcePointer<Typefaces>()->mono; }

juce::Font displayFont (float height, float kerning)
{
    return juce::Font (juce::FontOptions (display()).withHeight (height).withKerningFactor (kerning));
}

void drawMark (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour ring, juce::Colour dot)
{
    const auto size = juce::jmin (box.getWidth(), box.getHeight());
    const auto c = box.getCentre();
    const auto radius = size * 0.34f, stroke = size * 0.13f;
    constexpr auto gap = juce::MathConstants<float>::pi * 40.0f / 180.0f; // the opening, each side of 3 o'clock

    // JUCE arcs: 0 = 12 o'clock, clockwise. 3 o'clock is pi/2; go the long way round through 9 o'clock.
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, radius, radius, 0.0f,
                       juce::MathConstants<float>::halfPi + gap,
                       juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi - gap, true);
    g.setColour (ring);
    g.strokePath (arc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (dot);
    g.fillEllipse (juce::Rectangle<float> (size * 0.26f, size * 0.26f).withCentre (c));
}

juce::String fontLicences()
{
    return "Inter (SIL Open Font License 1.1)\n\n"
         + juce::String::createStringFromData (FontData::InterOFL_txt, FontData::InterOFL_txtSize).trim()
         + "\n\n------------------------------------------------------------\n"
           "JetBrains Mono (SIL Open Font License 1.1)\n\n"
         + juce::String::createStringFromData (FontData::JetBrainsMonoOFL_txt, FontData::JetBrainsMonoOFL_txtSize).trim();
}

void drawBadge (juce::Graphics& g, juce::Rectangle<int> area, const Product& product, juce::Colour textColour, float height)
{
    const auto dotSize = height * 0.64f;
    g.setColour (product.dot);
    g.fillEllipse (juce::Rectangle<float> (dotSize, dotSize).withCentre ({ (float) area.getX() + dotSize / 2.0f, (float) area.getCentreY() }));
    g.setColour (textColour);
    g.setFont (displayFont (height, 0.32f));
    g.drawText (product.name.toUpperCase(), area.withTrimmedLeft (juce::roundToInt (dotSize + height * 0.8f)), juce::Justification::centredLeft);
}

void drawMaker (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour colour)
{
    const auto mark = area.toFloat().removeFromLeft ((float) area.getHeight());
    drawMark (g, mark, colour, colour);
    g.setColour (colour);
    g.setFont (displayFont (12.5f, 0.02f));
    g.drawText ("contenu", area.withTrimmedLeft (area.getHeight() + 5), juce::Justification::centredLeft);
}

namespace
{
    class AboutPanel final : public juce::Component
    {
    public:
        AboutPanel (Product p, std::function<void()> showLicences, std::function<void()> showStory) : product (std::move (p))
        {
            licences.onClick = std::move (showLicences);
            for (auto* b : { &licences, &story })
            {
                b->setColour (juce::TextButton::buttonColourId, colours::ink.brighter (0.25f));
                b->setColour (juce::TextButton::textColourOffId, b == &story ? colours::paper : colours::inkMuted);
                b->setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
            }
            addAndMakeVisible (licences);
            if (showStory)
            {
                story.onClick = std::move (showStory);
                addAndMakeVisible (story);
            }
            setSize (380, story.isVisible() ? 354 : 320);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (colours::ink);
            auto area = getLocalBounds().reduced (28, 26);

            drawMark (g, area.removeFromTop (76).toFloat(), colours::paper, product.dot);
            area.removeFromTop (14);
            g.setColour (colours::paper);
            g.setFont (displayFont (17.0f, 0.3f));
            g.drawText (product.name.toUpperCase(), area.removeFromTop (24), juce::Justification::centred);
            area.removeFromTop (4);
            g.setColour (colours::inkMuted);
            g.setFont (displayFont (13.0f, 0.02f));
            g.drawText ("by contenu", area.removeFromTop (18), juce::Justification::centred);
            area.removeFromTop (14);
            g.setFont (juce::FontOptions (sans()).withHeight (12.5f)); // explicit, so it does not depend on the default look-and-feel
            g.drawText (product.tagline, area.removeFromTop (18), juce::Justification::centred);
            g.drawText (product.version, area.removeFromTop (18), juce::Justification::centred);
            g.drawText (juce::String::fromUTF8 ("\xc2\xa9 ") + juce::String (juce::Time::getCurrentTime().getYear()) + " Contenu",
                        area.removeFromTop (18), juce::Justification::centred);
        }

        void resized() override
        {
            licences.setBounds (getWidth() / 2 - 90, getHeight() - 46, 180, 26);
            story.setBounds (getWidth() / 2 - 90, getHeight() - 80, 180, 26);
        }

    private:
        Product product;
        juce::TextButton licences { "Third-party licences..." }, story { "How this was made..." };
    };
}

std::unique_ptr<juce::Component> createAboutPanel (const Product& product, std::function<void()> showLicences, std::function<void()> showStory)
{
    return std::make_unique<AboutPanel> (product, std::move (showLicences), std::move (showStory));
}

void showAbout (const Product& product, juce::Component* parent, std::function<void()> showLicences, std::function<void()> showStory)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (createAboutPanel (product, std::move (showLicences), std::move (showStory)).release());
    options.dialogTitle = "About " + product.name;
    options.dialogBackgroundColour = colours::ink;
    options.componentToCentreAround = parent;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

struct LookAndFeel::Holder
{
    juce::SharedResourcePointer<Typefaces> typefaces;
};

LookAndFeel::LookAndFeel() : typefaces (std::make_unique<Holder>()) { refreshColours(); }
LookAndFeel::~LookAndFeel() = default;

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& font)
{
    const auto name = font.getTypefaceName();

    if (name == juce::Font::getDefaultMonospacedFontName())
        return mono();

    if (name == juce::Font::getDefaultSansSerifFontName() || name == juce::Font::getDefaultSerifFontName())
        return font.isBold() ? sansBold() : sans();

    return juce::LookAndFeel_V4::getTypefaceForFont (font);
}

//==============================================================================
// Kit look for the parts JUCE draws itself: menus, alert windows, plain buttons, text fields, scroll bars.
void LookAndFeel::refreshColours()
{
    using namespace colours;
    setColourScheme ({ background, panel, editorBg, rule, text, keyBottom, text, highlight, text });

    const std::pair<int, juce::Colour> ids[] = {
        { juce::PopupMenu::backgroundColourId, panel },
        { juce::PopupMenu::textColourId, text },
        { juce::PopupMenu::headerTextColourId, muted },
        { juce::PopupMenu::highlightedBackgroundColourId, highlight },
        { juce::PopupMenu::highlightedTextColourId, text },
        { juce::AlertWindow::backgroundColourId, panel },
        { juce::AlertWindow::textColourId, text },
        { juce::AlertWindow::outlineColourId, keyBorder },
        { juce::TextButton::buttonColourId, keyBottom },
        { juce::TextButton::buttonOnColourId, keyBottom },
        { juce::TextButton::textColourOffId, keyText },
        { juce::TextButton::textColourOnId, text },
        { juce::TextEditor::backgroundColourId, editorBg },
        { juce::TextEditor::textColourId, text },
        { juce::TextEditor::highlightColourId, selection },
        { juce::TextEditor::highlightedTextColourId, text },
        { juce::TextEditor::outlineColourId, rule },
        { juce::TextEditor::focusedOutlineColourId, accent },
        { juce::CaretComponent::caretColourId, accent },
        { juce::ScrollBar::thumbColourId, faint },
        { juce::ScrollBar::trackColourId, juce::Colours::transparentBlack },
        { juce::Label::textColourId, text },
        { juce::TooltipWindow::backgroundColourId, panel },
        { juce::TooltipWindow::textColourId, text },
        { juce::TooltipWindow::outlineColourId, rule },
        { juce::ResizableWindow::backgroundColourId, background },
        { juce::DocumentWindow::textColourId, text },
    };

    for (const auto& [id, colour] : ids)
        setColour (id, colour);
}

juce::Font LookAndFeel::getPopupMenuFont() { return juce::FontOptions (13.5f); }

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (colours::panel);
    g.setColour (colours::keyBorder);
    g.drawRect (0, 0, width, height, 1);
}

void LookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardHeight, int& idealWidth, int& idealHeight)
{
    juce::LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, standardHeight, idealWidth, idealHeight);

    if (! isSeparator)
        idealHeight = juce::jmax (idealHeight, 28);
}

void LookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                     bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                     const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (colours::rule);
        g.fillRect (area.reduced (10, 0).withSizeKeepingCentre (area.getWidth() - 20, 1));
        return;
    }

    auto r = area.reduced (4, 1);

    if (isHighlighted && isActive)
    {
        g.setColour (colours::highlight);
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }

    const auto colour = (textColour != nullptr ? *textColour : colours::text).withMultipliedAlpha (isActive ? 1.0f : 0.4f);

    // Left: an LED for ticked (on/off) items, as on the keys. Unticked items keep the room so labels line up.
    auto lead = r.removeFromLeft (24).toFloat();

    if (icon != nullptr)
        icon->drawWithin (g, lead.reduced (5.0f), juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, 1.0f);
    else if (isTicked)
        deck::drawLed (g, lead.getCentre(), 6.0f, true);

    if (hasSubMenu)
    {
        const auto arrow = r.removeFromRight (18).toFloat().withSizeKeepingCentre (5.0f, 9.0f);
        juce::Path p;
        p.startNewSubPath (arrow.getTopLeft());
        p.lineTo (arrow.getRight(), arrow.getCentreY());
        p.lineTo (arrow.getBottomLeft());
        g.setColour (colours::muted);
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    r.removeFromRight (8);
    g.setColour (colour);
    g.setFont (getPopupMenuFont());
    g.drawFittedText (text, r, juce::Justification::centredLeft, 1);

    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour (colours::muted.withMultipliedAlpha (isActive ? 1.0f : 0.4f));
        g.setFont (deck::mono (12.0f));
        g.drawText (shortcutKeyText, r, juce::Justification::centredRight, true);
    }
}

void LookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    // A group label, as in the control column: bold caps, letter-spaced, with a hairline.
    auto r = area.reduced (12, 0);
    const auto font = juce::Font (juce::FontOptions (10.0f, juce::Font::bold).withKerningFactor (0.18f));
    const auto label = name.toUpperCase();
    g.setColour (colours::muted);
    g.setFont (font);
    g.drawText (label, r, juce::Justification::centredLeft, false);

    const auto rule = r.withTrimmedLeft (juce::GlyphArrangement::getStringWidthInt (font, label) + 8);
    g.setColour (colours::rule);
    g.fillRect (rule.withHeight (1).withY (rule.getCentreY()));
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& background, bool highlighted, bool down)
{
    if (button.isColourSpecified (juce::TextButton::buttonColourId)) // a button styled by hand (About on ink)
    {
        juce::LookAndFeel_V4::drawButtonBackground (g, button, background, highlighted, down);
        return;
    }

    deck::drawKeyFace (g, button.getLocalBounds().toFloat().withTrimmedBottom (2.0f).reduced (0.5f), false,
                       down || button.getToggleState(), highlighted, button.isEnabled() ? 1.0f : 0.4f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton& button, int buttonHeight)
{
    if (button.isColourSpecified (juce::TextButton::buttonColourId)) // plain dialog button: Inter, named explicitly
        return juce::FontOptions (sans()).withHeight (juce::jmin (16.0f, (float) buttonHeight * 0.6f));

    return juce::FontOptions (10.5f, juce::Font::bold).withKerningFactor (0.08f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool highlighted, bool down)
{
    if (button.isColourSpecified (juce::TextButton::buttonColourId))
    {
        juce::LookAndFeel_V4::drawButtonText (g, button, highlighted, down);
        return;
    }

    const auto pressed = down || button.getToggleState();
    auto face = button.getLocalBounds().withTrimmedBottom (2).reduced (6, 2);

    if (pressed)
        face.translate (0, 2);

    g.setColour ((pressed ? colours::text : colours::keyText).withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.drawFittedText (button.getButtonText().toUpperCase(), face, juce::Justification::centred, 1, 0.8f);
}

void LookAndFeel::drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& layout)
{
    const auto bounds = alert.getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (colours::keyBorder);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    // The alert leaves 80 px on the left for an icon (JUCE's layout): a quiet ring with ! or ?, like the help key.
    auto textLeft = bounds.getX() + 1.0f;

    if (alert.getAlertType() != juce::MessageBoxIconType::NoIcon)
    {
        const auto warning = alert.getAlertType() == juce::MessageBoxIconType::WarningIcon;
        const auto ring = juce::Rectangle<float> (34.0f, 34.0f).withCentre ({ 44.0f, 50.0f });
        g.setColour (warning ? colours::warning : colours::muted);
        g.drawEllipse (ring.reduced (1.0f), 2.0f);
        g.setFont (displayFont (19.0f));
        g.drawText (warning ? "!" : alert.getAlertType() == juce::MessageBoxIconType::InfoIcon ? "i" : "?", ring, juce::Justification::centred);
        textLeft += 80.0f;
    }

    juce::ignoreUnused (textArea);
    layout.draw (g, juce::Rectangle<float> (textLeft, 30.0f, bounds.getWidth(),
                                            bounds.getHeight() - (float) getAlertWindowButtonHeight() - 20.0f));
}

juce::Font LookAndFeel::getAlertWindowTitleFont()   { return displayFont (17.0f, 0.01f); }
juce::Font LookAndFeel::getAlertWindowMessageFont() { return juce::FontOptions (13.5f); }
juce::Font LookAndFeel::getAlertWindowFont()        { return juce::FontOptions (12.5f); }

void LookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (dynamic_cast<juce::AlertWindow*> (editor.getParentComponent()) == nullptr)
    {
        juce::LookAndFeel_V4::fillTextEditorBackground (g, width, height, editor);
        return;
    }

    g.setColour (colours::editorBg);
    g.fillRoundedRectangle (juce::Rectangle<int> (width, height).toFloat(), 5.0f);
}

void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (dynamic_cast<juce::AlertWindow*> (editor.getParentComponent()) == nullptr)
    {
        juce::LookAndFeel_V4::drawTextEditorOutline (g, width, height, editor);
        return;
    }

    if (! editor.isEnabled())
        return;

    g.setColour (editor.hasKeyboardFocus (true) ? colours::accent : colours::rule);
    g.drawRoundedRectangle (juce::Rectangle<int> (width, height).toFloat().reduced (0.5f), 5.0f, editor.hasKeyboardFocus (true) ? 1.5f : 1.0f);
}
}
