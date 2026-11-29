#include "PluginEditor.h"
#include "contenu/ui/Theme.h"
#include "FontData.h"
#include "ManualData.h"

namespace
{
constexpr float kPi = juce::MathConstants<float>::pi;

// Panel colours, sampled from the front photo of a unit (a third-party picture, not in the repository).
const juce::Colour panelFace (0xff47454f), lowerFace (0xff35353f), legend (0xfff1f2f6);
const juce::Colour keyTop (0xfffdeeb0), keySide (0xffe6aa4c), lampRed (0xffff3b2f);
const juce::Colour cableColours[5] = { juce::Colour (0xffd43a2f), juce::Colour (0xffe8b820), juce::Colour (0xff1f9a6a),
                                       juce::Colour (0xffe8742a), juce::Colour (0xff3a3b3e) };

namespace cn   // Contenu tokens, dark theme: the bar, the keys, the LCD
{
const juce::Colour background (0xff232427), panel (0xff2d2f33), text (0xffecedee), muted (0xff9da0a4);
const juce::Colour rule (0xff3a3c40), accent (0xfff2913a);
const juce::Colour keyTop (0xff3b3e42), keyBottom (0xff2d2f33), keyBorder (0xff111214), keyShadow (0xff0c0d0e);
const juce::Colour keyText (0xffd5d7da), ledOff (0xff4a4c50);
const juce::Colour lcdBg (0xff222325), lcdText (0xfff59a45), lcdBright (0xffffb466), lcdDim (0xffa88f74);
}

constexpr int topBar = layout::kBarHeight;
constexpr int faceBottom = layout::kBarHeight + layout::kFaceHeight;
constexpr int lowerBottom = faceBottom + layout::kLowerHeight;
constexpr int interfaceBottom = lowerBottom + layout::kInterfaceHeight;
constexpr int kShift = layout::kTopBar - layout::kBarHeight;   // the panel's units below the bar start this far down
constexpr int panelHeight = interfaceBottom + kShift;
constexpr float uiScale = layout::kUi;
const juce::Rectangle<int> lcdArea (226, 6, 454, 28);          // the bar is laid out in editor units
constexpr int presetBoxWidth = 236, firstUserPresetId = 1000;

enum class Face { sans, bold, display, mono };

juce::Font uiFont (float size, Face face = Face::bold, float kerning = 0.0f)
{
    using namespace contenu::brand;
    const auto tf = face == Face::sans ? sans() : face == Face::display ? display() : face == Face::mono ? mono() : sansBold();
    return juce::Font (juce::FontOptions (tf).withHeight (size)).withExtraKerningFactor (kerning);
}

// The type number on the panel: Passion One, a heavy block letter (SIL Open Font License).
struct ModelTypeface { juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (FontData::PassionOneBold_ttf, (size_t) FontData::PassionOneBold_ttfSize); };
juce::Font modelFont (float size, float kerning = 0.0f)
{
    return juce::Font (juce::FontOptions (juce::SharedResourcePointer<ModelTypeface>()->face).withHeight (size)).withExtraKerningFactor (kerning);
}

// The panel's lettering: a medium-weight grotesque, a little narrow.
// Printed legends keep the size they had before the panel went to the MS-50's scale: the type stays large.
juce::Font legendFont (float size) { return uiFont (size * layout::kUi, Face::bold, 0.02f).withHorizontalScale (0.86f); }

void softShadow (juce::Graphics& g, juce::Rectangle<float> area, float alpha)
{
    juce::ColourGradient grad (juce::Colours::black.withAlpha (alpha), area.getCentreX(), area.getCentreY(),
                               juce::Colours::transparentBlack, area.getRight(), area.getCentreY(), true);
    grad.addColour (0.55, juce::Colours::black.withAlpha (alpha * 0.7f));
    g.setGradientFill (grad);
    g.fillEllipse (area);
}

juce::Rectangle<float> circle (juce::Point<float> c, float r) { return juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c); }
juce::Point<float> pt (layout::Point p) { return { p.x, p.y }; }

// 0 is at seven o'clock, 10 at five o'clock.
float knobAngle (float value01) { return (-150.0f + 300.0f * value01) * kPi / 180.0f; }

// ---- Textures. Software images on purpose: a static image of the native (Direct2D) type keeps the graphics
// devices alive until the DLL unloads, and Cubase then hangs on Quit.
juce::Image speckle (int w, int h, int seed, float lightAlpha, float darkAlpha, float density)
{
    juce::Image img (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    juce::Image::BitmapData data (img, juce::Image::BitmapData::writeOnly);
    juce::Random rng (seed);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            if (rng.nextFloat() > density) continue;
            const float v = rng.nextFloat() + rng.nextFloat() - 1.0f;
            data.setPixelColour (x, y, v > 0.0f ? juce::Colours::white.withAlpha (v * v * lightAlpha) : juce::Colours::black.withAlpha (v * v * darkAlpha));
        }
    return img;
}
const juce::Image& fineGrain()   { static const juce::Image i = speckle (256, 256, 50, 0.16f, 0.55f, 1.0f); return i; }
const juce::Image& knobStipple() { static const juce::Image i = speckle (128, 128, 7, 0.13f, 0.45f, 0.85f); return i; }
const juce::Image& metalPitting(){ static const juce::Image i = speckle (96, 96, 19, 0.5f, 0.6f, 0.35f); return i; }

// Cloudy unevenness of old paint: coarse noise, drawn much enlarged so it blurs into soft blotches.
void mottle (juce::Graphics& g, juce::Rectangle<float> area, int seed, float alpha, float cell)
{
    const int w = juce::jmax (2, juce::roundToInt (area.getWidth() / cell)), h = juce::jmax (2, juce::roundToInt (area.getHeight() / cell));
    const auto img = speckle (w, h, seed, 1.0f, 1.0f, 1.0f);
    g.saveState();
    g.reduceClipRegion (area.toNearestInt());
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (alpha);
    g.drawImage (img, area.expanded (cell), juce::RectanglePlacement::stretchToFit);
    g.restoreState();
}

// A matte black knob from straight ahead: flared skirt, ribbed barrel, a slightly domed top with the
// moulding's stipple, and the white line that runs over the top, down the barrel and onto the skirt.
void drawKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    // cast shadow: the light comes from above and a little left
    softShadow (g, circle (c, r * 1.55f).translated (r * 0.15f, r * 0.45f), 0.40f);
    softShadow (g, circle (c, r * 1.22f).translated (r * 0.06f, r * 0.20f), 0.85f);

    // skirt: smooth, semi-gloss, darker towards the bottom right
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3d40), c.x - r * 0.55f, c.y - r * 0.95f, juce::Colour (0xff050506), c.x + r * 0.45f, c.y + r * 0.95f, false));
    g.fillEllipse (circle (c, r));
    {
        juce::Path arc;   // the shoulder catches the light
        arc.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0.0f, -2.05f, -0.15f, true);
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.strokePath (arc, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path low;
        low.addCentredArc (c.x, c.y, r * 0.95f, r * 0.95f, 0.0f, 1.6f, 2.7f, true);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.strokePath (low, juce::PathStrokeType (r * 0.05f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (juce::Colours::black.withAlpha (0.9f));
    g.drawEllipse (circle (c, r), 0.8f);

    // barrel: its ribs show as a ring of fine notches around the top
    const auto top = juce::Point<float> (c.x, c.y - r * 0.05f);
    const float rb = r * 0.76f, rt = r * 0.63f;
    softShadow (g, circle (top, rb * 1.22f).translated (rb * 0.08f, rb * 0.24f), 0.8f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2f31), top.x - rb * 0.6f, top.y - rb, juce::Colour (0xff060607), top.x + rb * 0.5f, top.y + rb, false));
    g.fillEllipse (circle (top, rb));
    const int ribs = r > 24.0f ? 44 : 34;
    for (int i = 0; i < ribs; ++i)
    {
        const float a = angle + (float) i * juce::MathConstants<float>::twoPi / (float) ribs;
        const juce::Point<float> d (std::sin (a), -std::cos (a));
        const float lit = juce::jmax (0.0f, -d.x * 0.6f - d.y * 0.8f);          // facing the light
        g.setColour (juce::Colours::white.withAlpha (0.05f + 0.22f * lit));
        g.drawLine ({ top + d * (rt * 1.01f), top + d * (rb * 0.985f) }, r * 0.035f);
        const float a2 = a + juce::MathConstants<float>::pi / (float) ribs;
        const juce::Point<float> d2 (std::sin (a2), -std::cos (a2));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine ({ top + d2 * (rt * 1.01f), top + d2 * (rb * 0.985f) }, r * 0.04f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (circle (top, rb), 0.7f);

    // top: a shallow dome, matte, stippled
    {
        juce::ColourGradient dome (juce::Colour (0xff5a5b5e), top.x - rt * 0.35f, top.y - rt * 0.45f, juce::Colour (0xff1b1b1d), top.x + rt * 0.9f, top.y + rt * 0.95f, true);
        dome.addColour (0.45, juce::Colour (0xff3a3b3d));
        g.setGradientFill (dome);
        g.fillEllipse (circle (top, rt));
        juce::Path clip; clip.addEllipse (circle (top, rt));
        g.saveState();
        g.reduceClipRegion (clip);
        g.addTransform (juce::AffineTransform::scale (0.5f));
        g.setTiledImageFill (knobStipple(), juce::roundToInt (c.x * 2.0f), juce::roundToInt (c.y * 2.0f), 1.0f);
        g.fillEllipse (circle (top * 2.0f, rt * 2.0f));
        g.restoreState();
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.drawEllipse (circle (top, rt), 0.9f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        juce::Path rim; rim.addCentredArc (top.x, top.y, rt - 1.0f, rt - 1.0f, 0.0f, -2.2f, 0.2f, true);
        g.strokePath (rim, juce::PathStrokeType (0.8f));
    }

    // the pointer line: paint, a little worn at its ends
    const juce::Point<float> dir (std::sin (angle), -std::cos (angle));
    const float w = juce::jmax (1.5f, r * 0.115f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine ({ top + dir * (rt * 0.10f) + juce::Point<float> (0.5f, 0.8f), top + dir * (rt * 0.98f) + juce::Point<float> (0.5f, 0.8f) }, w);
    g.setColour (juce::Colour (0xffeeede6));
    g.drawLine ({ top + dir * (rt * 0.10f), top + dir * (rt * 0.98f) }, w);
    g.setColour (juce::Colour (0xffbdbcb6));
    g.drawLine ({ top + dir * (rt * 1.02f), top + dir * (rb * 0.99f) }, w * 0.9f);
    g.setColour (juce::Colour (0xffd3d2cc));
    g.drawLine ({ c + dir * (r * 0.80f), c + dir * (r * 0.985f) }, w * 0.9f);
}

// A quarter-inch socket: a polished nickel nut, the threaded bush and the hole. Nickel plate mirrors the
// room: the flats towards the light are near white, the others show the dark side, with a hard line between.
// Each one has aged a little differently.
void drawJack (juce::Graphics& g, juce::Point<float> c, int seed)
{
    const float r = layout::kJackRadius;
    juce::Random rng (seed * 7919 + 13);
    const float age = rng.nextFloat();                         // 0 bright, 1 tarnished
    const juce::Colour tint = juce::Colour (0xffc98a62).withAlpha (0.26f + 0.14f * age);   // these nuts have gone a warm tan

    // the nut sits on the paint: a tight dark ring, and a soft shadow below
    softShadow (g, circle (c, r * 1.75f).translated (1.5f, 4.5f), 0.55f);
    softShadow (g, circle (c, r * 1.32f).translated (0.3f, 1.2f), 0.9f);

    juce::Path nut;
    const float turn = (float) ((seed * 37) % 60) * kPi / 180.0f, rc = r / 0.866f;
    for (int i = 0; i < 6; ++i)
    {
        const float a = turn + (float) i * kPi / 3.0f;
        const juce::Point<float> p (c.x + rc * std::cos (a), c.y + rc * std::sin (a));
        if (i == 0) nut.startNewSubPath (p); else nut.lineTo (p);
    }
    nut.closeSubPath();
    const auto hex = nut.createPathWithRoundedCorners (2.0f);
    // the top face: sky above, a dark horizon, the bench below
    juce::ColourGradient metal (juce::Colour (0xfffbfbf9), c.x - r * 0.75f, c.y - r * 1.05f, juce::Colour (0xff4a4b4f), c.x + r * 0.75f, c.y + r * 1.05f, false);
    metal.addColour (0.34, juce::Colour (0xffd9dadb));
    metal.addColour (0.47, juce::Colour (0xff9fa0a3));
    metal.addColour (0.53, juce::Colour (0xff56575b));
    metal.addColour (0.68, juce::Colour (0xffa9aaac));
    metal.addColour (0.86, juce::Colour (0xff77787b));
    g.setGradientFill (metal);
    g.fillPath (hex);
    // the chamfered corners: each one faces the light differently, and mirrors it hard
    for (int i = 0; i < 6; ++i)
    {
        const float a0 = turn + (float) i * kPi / 3.0f, a1 = a0 + kPi / 3.0f, am = (a0 + a1) * 0.5f;
        juce::Path flat;
        flat.startNewSubPath (c.x + rc * std::cos (a0), c.y + rc * std::sin (a0));
        flat.lineTo (c.x + rc * std::cos (a1), c.y + rc * std::sin (a1));
        flat.lineTo (c.x + r * 0.84f * std::cos (a1), c.y + r * 0.84f * std::sin (a1));
        flat.lineTo (c.x + r * 0.84f * std::cos (a0), c.y + r * 0.84f * std::sin (a0));
        flat.closeSubPath();
        const float lit = -std::cos (am) * 0.45f - std::sin (am) * 0.75f;      // -1 away from the light, +1 towards it
        g.setColour (lit > 0.0f ? juce::Colours::white.withAlpha (juce::jmin (0.85f, 0.75f * lit)) : juce::Colours::black.withAlpha (juce::jmin (0.6f, -0.62f * lit)));
        g.fillPath (flat);
    }
    g.saveState();
    g.reduceClipRegion (hex);
    {
        // the circular chamfer of the nut's face: a bright line towards the light, a dark one away from it
        juce::Path hi, lo;
        hi.addCentredArc (c.x, c.y, r * 0.955f, r * 0.955f, 0.0f, -2.25f, 0.15f, true);
        lo.addCentredArc (c.x, c.y, r * 0.955f, r * 0.955f, 0.0f, 0.9f, 3.3f, true);
        g.setColour (juce::Colours::white.withAlpha (0.80f - 0.25f * age));
        g.strokePath (hi, juce::PathStrokeType (r * 0.075f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.strokePath (lo, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // a window's reflection across the face
        juce::Path streak;
        streak.addCentredArc (c.x - r * 0.10f, c.y - r * 0.12f, r * 0.84f, r * 0.84f, 0.0f, -1.45f, -0.55f, true);
        g.setColour (juce::Colours::white.withAlpha (0.55f - 0.25f * age));
        g.strokePath (streak, juce::PathStrokeType (r * 0.10f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (tint);
    g.fillPath (hex);
    g.addTransform (juce::AffineTransform::scale (0.5f));
    g.setTiledImageFill (metalPitting(), seed * 13, seed * 29, 0.06f + 0.30f * age);
    g.fillRect (circle (c * 2.0f, rc * 2.0f));
    g.restoreState();
    g.setColour (juce::Colours::black.withAlpha (0.75f));
    g.strokePath (hex, juce::PathStrokeType (0.8f));

    // the bush's collar, turned: the tool marks throw the light back in two opposite fans
    {
        const float rr = r * 0.78f;
        g.setColour (juce::Colour (0xff8d8e91));
        g.fillEllipse (circle (c, rr));
        constexpr int slices = 40;
        for (int i = 0; i < slices; ++i)
        {
            const float a0 = (float) i * 2.0f * kPi / slices, a1 = a0 + 2.0f * kPi / slices + 0.02f, am = (a0 + a1) * 0.5f;
            const float fan = std::pow (std::abs (std::cos (am + 0.95f)), 5.0f);      // bright along the light's axis
            const float side = 0.5f - 0.5f * std::sin (am + 0.6f);                      // the lit side a little stronger
            const float v = 0.34f + 0.66f * fan * (0.72f + 0.28f * side);
            juce::Path pie;
            pie.startNewSubPath (c);
            pie.lineTo (c.x + rr * std::cos (a0), c.y + rr * std::sin (a0));
            pie.lineTo (c.x + rr * std::cos (a1), c.y + rr * std::sin (a1));
            pie.closeSubPath();
            g.setColour (juce::Colour::fromFloatRGBA (v, v, v * 1.01f, 1.0f));
            g.fillPath (pie);
        }
        g.setColour (tint);
        g.fillEllipse (circle (c, rr));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (circle (c, rr), 0.8f);
        g.setColour (juce::Colours::black.withAlpha (0.14f));
        g.drawEllipse (circle (c, r * 0.70f), 0.5f);
    }
    // the pale inner sleeve
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2efe4), c.x - r * 0.35f, c.y - r * 0.5f, juce::Colour (0xff85837b), c.x + r * 0.45f, c.y + r * 0.6f, false));
    g.fillEllipse (circle (c, r * 0.61f));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (circle (c, r * 0.61f), 0.6f);
    // the hole: black, with the far wall of the sleeve catching a little light at the bottom
    g.setColour (juce::Colour (0xff050505));
    g.fillEllipse (circle (c, r * 0.45f));
    {
        juce::Path glint;
        glint.addCentredArc (c.x, c.y, r * 0.38f, r * 0.38f, 0.0f, 2.2f, 4.0f, true);
        g.setColour (juce::Colour (0xffb9b4a2).withAlpha (0.28f));
        g.strokePath (glint, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    {
        juce::Path inner;   // shadow of the rim falling into the hole
        inner.addCentredArc (c.x, c.y, r * 0.43f, r * 0.43f, 0.0f, -1.5f, 1.2f, true);
        g.strokePath (inner, juce::PathStrokeType (r * 0.06f));
    }
}

// A black cross-head screw, countersunk in a cup.
void drawScrew (juce::Graphics& g, juce::Point<float> c, int seed)
{
    softShadow (g, circle (c, 8.5f).translated (0.5f, 1.4f), 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4b4e), c.x - 3.0f, c.y - 4.0f, juce::Colour (0xff0c0c0d), c.x + 4.0f, c.y + 5.0f, false));
    g.fillEllipse (circle (c, 5.6f));
    g.setColour (juce::Colours::black);
    g.drawEllipse (circle (c, 5.6f), 0.7f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a1a1b), c.x, c.y - 4.0f, juce::Colour (0xff3a3b3d), c.x, c.y + 4.0f, false));
    g.fillEllipse (circle (c, 3.9f));
    const float a = (float) ((seed * 53) % 90) * kPi / 180.0f;
    for (int i = 0; i < 2; ++i)
    {
        const float b = a + (float) i * kPi * 0.5f;
        const juce::Point<float> d (std::cos (b) * 3.0f, std::sin (b) * 3.0f);
        g.setColour (juce::Colours::black);
        g.drawLine ({ c - d, c + d }, 1.3f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine ({ c - d + juce::Point<float> (0.4f, 0.6f), c + d + juce::Point<float> (0.4f, 0.6f) }, 0.5f);
    }
}

void drawLamp (juce::Graphics& g, juce::Point<float> c, bool on)
{
    // a small red LED standing in its hole
    if (on)
    {
        juce::ColourGradient halo (lampRed.withAlpha (0.6f), c.x, c.y, lampRed.withAlpha (0.0f), c.x + 14.0f, c.y, true);
        halo.addColour (0.35, lampRed.withAlpha (0.22f));
        g.setGradientFill (halo);
        g.fillEllipse (circle (c, 14.0f));
    }
    g.setColour (juce::Colour (0xff050505));
    g.fillEllipse (circle (c, 4.0f));
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (circle (c.translated (0.0f, 0.5f), 4.0f), 0.6f);
    juce::ColourGradient dome (on ? juce::Colour (0xffffd0c0) : juce::Colour (0xff7a2a24), c.x - 0.9f, c.y - 1.1f,
                               on ? juce::Colour (0xffd81f14) : juce::Colour (0xff2a0c0a), c.x + 2.8f, c.y + 2.8f, true);
    if (on) dome.addColour (0.4, lampRed);
    g.setGradientFill (dome);
    g.fillEllipse (circle (c, 3.0f));
    g.setColour (juce::Colours::white.withAlpha (on ? 0.7f : 0.3f));
    g.fillEllipse (c.x - 1.6f, c.y - 1.9f, 1.5f, 1.1f);
}

void legendText (juce::Graphics& g, const juce::String& text, float cx, float cy, float size = 8.2f,
                 juce::Justification just = juce::Justification::centred)
{
    g.setColour (legend);
    g.setFont (legendFont (size));
    const juce::Rectangle<float> area (just == juce::Justification::centred ? cx - 90.0f : cx, cy - 10.0f, 180.0f, 20.0f);
    g.drawText (text, area, just == juce::Justification::centred ? juce::Justification::centred : juce::Justification::centredLeft, false);
}

// A printed arrow from a to b; dashed for the stepped modes.
void arrow (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, bool dashed, float weight = 1.2f, float head = 3.2f)
{
    const auto d = (b - a) / juce::jmax (0.001f, a.getDistanceFrom (b));
    const juce::Point<float> n (-d.y, d.x);
    const auto neck = b - d * head;
    if (dashed)
    {
        const float len = a.getDistanceFrom (neck), dash = len / 5.0f;
        for (int i = 0; i < 3; ++i) g.drawLine ({ a + d * (dash * 2.0f * (float) i), a + d * (dash * (2.0f * (float) i + 1.0f)) }, weight);
    }
    else g.drawLine ({ a, neck }, weight);
    juce::Path p;
    p.addTriangle (b, neck + n * (head * 0.55f), neck - n * (head * 0.55f));
    g.fillPath (p);
}

// The six drawings around the SEQUENCE MODE switch.
void drawModeGlyph (juce::Graphics& g, int mode, juce::Point<float> c)
{
    g.setColour (legend);
    const juce::PathStrokeType stroke (1.15f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    if (mode == sq10::mStep12 || mode == sq10::mCont12)
    {
        // a closed loop, the arrow running along its top
        const float w = 11.5f, h = 4.4f;
        juce::Path p;
        p.startNewSubPath (c.x + 4.0f, c.y - h);
        p.lineTo (c.x + w - h, c.y - h);
        p.addCentredArc (c.x + w - h, c.y, h, h, 0.0f, 0.0f, kPi);
        p.lineTo (c.x - w + h, c.y + h);
        p.addCentredArc (c.x - w + h, c.y, h, h, 0.0f, kPi, 2.0f * kPi);
        g.strokePath (p, stroke);
        arrow (g, { c.x - w + h, c.y - h }, { c.x + 4.5f, c.y - h }, mode == sq10::mStep12);
    }
    else if (mode == sq10::mOnce12)
        arrow (g, { c.x - 9.0f, c.y }, { c.x + 9.0f, c.y }, false);
    else
    {
        // two rows, crossing from the end of one to the start of the other
        const float w = 7.5f, h = 4.6f;
        juce::Path p;
        p.startNewSubPath (c.x + w - 2.5f, c.y - h); p.lineTo (c.x - w, c.y + h);
        if (mode != sq10::mOnce24) { p.startNewSubPath (c.x + w - 2.5f, c.y + h); p.lineTo (c.x - w, c.y - h); }
        g.strokePath (p, stroke);
        arrow (g, { c.x - w, c.y - h }, { c.x + w, c.y - h }, mode == sq10::mStep24);
        arrow (g, { c.x - w, c.y + h }, { c.x + w, c.y + h }, false);
    }
}

enum class Mark { none, lowPulse, risingEdge, fallingToGround, shortPulse, longPulse };

// The small drawings under the jacks and beside the DUTY control.
void drawMark (juce::Graphics& g, Mark mark, float cx, float cy)
{
    g.setColour (legend);
    juce::Path p;
    const float h = 3.0f;
    auto levels = [&g] (float x, float y)
    {
        g.setFont (legendFont (7.2f));
        g.drawText ("+5V", juce::Rectangle<float> (x, y - 8.6f, 22.0f, 8.4f), juce::Justification::centredLeft, false);
        g.drawText ("GND", juce::Rectangle<float> (x, y + 0.4f, 22.0f, 8.4f), juce::Justification::centredLeft, false);
    };
    switch (mark)
    {
        case Mark::lowPulse:
            p.startNewSubPath (cx - 12, cy - h); p.lineTo (cx - 8, cy - h); p.lineTo (cx - 8, cy + h); p.lineTo (cx - 3, cy + h); p.lineTo (cx - 3, cy - h); p.lineTo (cx + 1, cy - h);
            levels (cx + 2.5f, cy);
            break;
        case Mark::risingEdge:
            p.startNewSubPath (cx - 12, cy + h); p.lineTo (cx - 5, cy + h); p.lineTo (cx - 5, cy - h); p.lineTo (cx + 1, cy - h);
            { juce::Path head; head.addTriangle (cx - 7.2f, cy + 0.6f, cx - 2.8f, cy + 0.6f, cx - 5.0f, cy - 2.6f); g.fillPath (head); }
            levels (cx + 2.5f, cy);
            break;
        case Mark::fallingToGround:
            p.startNewSubPath (cx - 13, cy - h); p.lineTo (cx - 6, cy - h); p.lineTo (cx - 6, cy + h); p.lineTo (cx - 1, cy + h);
            { juce::Path head; head.addTriangle (cx - 8.2f, cy - 0.5f, cx - 3.8f, cy - 0.5f, cx - 6.0f, cy + 2.6f); g.fillPath (head); }
            g.setFont (legendFont (7.4f));
            g.drawText ("GND", juce::Rectangle<float> (cx + 0.5f, cy - 1.0f, 24.0f, 9.0f), juce::Justification::centredLeft, false);
            break;
        case Mark::shortPulse:
            p.startNewSubPath (cx - 6, cy + h); p.lineTo (cx - 6, cy - h); p.lineTo (cx - 3, cy - h); p.lineTo (cx - 3, cy + h); p.lineTo (cx + 6, cy + h);
            break;
        case Mark::longPulse:
            p.startNewSubPath (cx - 6, cy + h); p.lineTo (cx - 6, cy - h); p.lineTo (cx + 3, cy - h); p.lineTo (cx + 3, cy + h); p.lineTo (cx + 6, cy + h); p.lineTo (cx + 6, cy - h);
            break;
        case Mark::none: return;
    }
    g.strokePath (p, juce::PathStrokeType (1.1f, juce::PathStrokeType::mitered));
}

// A bright pan-head screw, as under the range switches.
void drawBrightScrew (juce::Graphics& g, juce::Point<float> c, int seed)
{
    softShadow (g, circle (c, 8.0f).translated (0.5f, 1.6f), 0.6f);
    juce::ColourGradient head (juce::Colour (0xfff4f1ea), c.x - 2.0f, c.y - 3.0f, juce::Colour (0xff5d5a54), c.x + 4.0f, c.y + 5.0f, true);
    head.addColour (0.5, juce::Colour (0xffb9b4a8));
    g.setGradientFill (head);
    g.fillEllipse (circle (c, 4.6f));
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawEllipse (circle (c, 4.6f), 0.6f);
    const float a = (float) ((seed * 41) % 90) * kPi / 180.0f;
    for (int i = 0; i < 2; ++i)
    {
        const float b = a + (float) i * kPi * 0.5f;
        const juce::Point<float> d (std::cos (b) * 2.6f, std::sin (b) * 2.6f);
        g.setColour (juce::Colour (0xff24221f));
        g.drawLine ({ c - d, c + d }, 1.1f);
    }
}

juce::String jackName (int jack)
{
    using namespace sq10;
    if (jack >= jTrig1 && jack <= jTrigLast) return "TRIG OUT " + juce::String (jack - jTrig1 + 1);
    switch (jack)
    {
        case jAOut: return "CHANNEL A VOLTAGE OUT";   case jBOut: return "CHANNEL B VOLTAGE OUT";   case jCOut: return "CHANNEL C VOLTAGE OUT";
        case jMultiTrig: return "MULTIPLE TRIG OUT";  case jMixOut: return "ANALOG MIXER OUT";
        case jHost1: return "SIDE-CHAIN L (from the host)";   case jHost2: return "SIDE-CHAIN R (from the host)";
        case jReset: return "RESET TRIG IN";          case jStep: return "STEP";                   case jStartStop: return "START/STOP";
        case jLinear: return "CLOCK SPEED LINEAR IN"; case jX2: return "CLOCK SPEED x2/VOLT";       case jDiv2: return "CLOCK SPEED /2/VOLT";
        case jMixIn1: return "ANALOG MIXER IN 1";     case jMixIn2: return "ANALOG MIXER IN 2";
        default: return {};
    }
}

//==============================================================================
// A Contenu deck key: small hardware key, optional LED.
class DeckKey : public juce::Component
{
public:
    enum Kind { caption, plain, previous, next, menu, gear };
    DeckKey (Kind k, juce::String t = {}) : kind (k), label (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void setLit (bool on) { if (lit != on) { lit = on; repaint(); } }
    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        if (kind == menu)
        {
            g.setColour (cn::text.withAlpha (down ? 0.9f : 0.6f));
            for (int i = 0; i < 3; ++i)
                g.fillRoundedRectangle (5.0f, 5.0f + (float) i * 5.5f, (float) getWidth() - 10.0f, 2.2f, 1.0f);
            return;
        }
        auto face = getLocalBounds().toFloat().reduced (1.0f).withTrimmedBottom (2.0f);
        g.setColour (cn::keyShadow);
        g.fillRoundedRectangle (face.translated (0.0f, 2.0f), 5.0f);
        if (down) face = face.translated (0.0f, 1.0f);
        g.setGradientFill (juce::ColourGradient (cn::keyTop, 0.0f, face.getY(), cn::keyBottom, 0.0f, face.getBottom(), false));
        g.fillRoundedRectangle (face, 5.0f);
        g.setColour (cn::keyBorder);
        g.drawRoundedRectangle (face, 5.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawLine (face.getX() + 5.0f, face.getY() + 1.2f, face.getRight() - 5.0f, face.getY() + 1.2f, 1.0f);

        if (kind == plain)
        {
            g.setColour (cn::keyText);
            g.setFont (uiFont (10.5f, Face::bold, 0.08f));
            g.drawText (label, face, juce::Justification::centred);
        }
        else if (kind == caption)
        {
            const auto led = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ face.getX() + 11.0f, face.getCentreY() });
            if (lit) { g.setColour (cn::accent.withAlpha (0.3f)); g.fillEllipse (led.expanded (3.0f)); }
            g.setColour (lit ? cn::accent : cn::ledOff);
            g.fillEllipse (led);
            g.setColour (cn::keyText);
            g.setFont (uiFont (10.5f, Face::bold, 0.08f));
            g.drawText (label, face.withTrimmedLeft (18.0f), juce::Justification::centred);
        }
        else if (kind == gear)
        {
            const auto c = face.getCentre();
            juce::Path cog;
            const int teeth = 8;
            for (int i = 0; i < teeth * 4; ++i)
            {
                const float a = (float) i / (float) (teeth * 4) * juce::MathConstants<float>::twoPi - 0.2f;
                const float radius = (i % 4) < 2 ? 7.2f : 5.2f;
                const juce::Point<float> p (c.x + radius * std::sin (a), c.y - radius * std::cos (a));
                if (i == 0) cog.startNewSubPath (p); else cog.lineTo (p);
            }
            cog.closeSubPath();
            cog.addEllipse (c.x - 2.4f, c.y - 2.4f, 4.8f, 4.8f);
            cog.setUsingNonZeroWinding (false);
            g.setColour (lit ? cn::accent : cn::keyText);
            g.fillPath (cog);
        }
        else
        {
            const auto c = face.getCentre();
            const float d = kind == previous ? -1.0f : 1.0f;
            juce::Path p;
            p.addTriangle (c.x + d * 4.0f, c.y, c.x - d * 3.0f, c.y - 4.5f, c.x - d * 3.0f, c.y + 4.5f);
            g.setColour (cn::keyText);
            g.fillPath (p);
        }
    }

    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false; repaint();
        if (contains (e.getPosition()) && onClick) onClick();
    }

private:
    Kind kind;
    juce::String label;
    bool lit = false, down = false;
};

// The preset box in the LCD: amber text, a small arrow, the kit's menu.
class LcdLook : public juce::LookAndFeel_V4
{
public:
    LcdLook() { setColour (juce::ComboBox::textColourId, cn::lcdBright); }
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox&) override
    {
        juce::Path arrow;
        const float cx = (float) width - 9.0f, cy = (float) height * 0.5f;
        arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (cn::lcdDim);
        g.fillPath (arrow);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (13.5f, Face::mono); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (0, 0, box.getWidth() - 18, box.getHeight());
        label.setFont (getComboBoxFont (box));
    }
};

//==============================================================================
// Settings that are not on the instrument's panel: one row per parameter (Contenu settings standard).
class SettingRow : public juce::Component
{
public:
    SettingRow (juce::RangedAudioParameter& p, juce::String n, juce::LookAndFeel& menus)
        : param (p), name (std::move (n)), menuLook (menus),
          isChoice (dynamic_cast<juce::AudioParameterChoice*> (&p) != nullptr), isSwitch (dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr),
          bipolar (p.getNormalisableRange().start < 0.0f && ! isChoice && ! isSwitch),
          attachment (p, [this] (float v) { value = v; repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor (isChoice || isSwitch ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (14.0f, 0.0f);
        const float norm = param.convertTo0to1 (value);
        g.setColour (cn::text);
        g.setFont (uiFont (9.5f, Face::bold, 0.1f));
        g.drawText (name, r.withTrimmedBottom (5.0f), juce::Justification::centredLeft);
        g.setColour (isSwitch && norm < 0.5f ? cn::muted : cn::lcdBright);
        g.setFont (uiFont (11.5f, Face::mono));
        g.drawText (param.getText (norm, 24).toUpperCase(), r.withTrimmedBottom (5.0f), juce::Justification::centredRight);
        const auto track = juce::Rectangle<float> (r.getX(), r.getBottom() - 6.0f, r.getWidth(), 2.0f);
        g.setColour (cn::rule);
        g.fillRoundedRectangle (track, 1.0f);
        if (isChoice || isSwitch) return;
        g.setColour (cn::accent);
        if (bipolar)
        {
            // from the centre mark outwards
            const float zero = param.convertTo0to1 (0.0f), x0 = track.getX() + track.getWidth() * juce::jmin (zero, norm);
            g.fillRoundedRectangle (x0, track.getY(), track.getWidth() * std::abs (norm - zero), 2.0f, 1.0f);
            g.setColour (cn::muted);
            g.fillRect (track.getX() + track.getWidth() * zero - 0.5f, track.getY() - 2.0f, 1.0f, 6.0f);
        }
        else g.fillRoundedRectangle (track.withWidth (track.getWidth() * norm), 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isSwitch) attachment.setValueAsCompleteGesture (value > 0.5f ? 0.0f : 1.0f);
        else if (isChoice)
        {
            juce::PopupMenu menu;
            menu.setLookAndFeel (&menuLook);
            const auto& choices = static_cast<juce::AudioParameterChoice&> (param).choices;
            for (int i = 0; i < choices.size(); ++i)
                menu.addItem (i + 1, choices[i], true, i == juce::roundToInt (value));
            juce::Component::SafePointer<SettingRow> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (140),
                                [safe] (int result) { if (result > 0 && safe != nullptr) safe->attachment.setValueAsCompleteGesture ((float) (result - 1)); });
        }
        else
        {
            startNorm = param.convertTo0to1 (value);
            lastX = e.position.x;
            attachment.beginGesture();
            dragging = true;
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        startNorm = juce::jlimit (0.0f, 1.0f, startNorm + (e.position.x - lastX) / juce::jmax (1.0f, (float) getWidth() - 28.0f) * (e.mods.isShiftDown() ? 0.125f : 1.0f));
        lastX = e.position.x;
        attachment.setValueAsPartOfGesture (param.convertFrom0to1 (startNorm));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging) attachment.endGesture();
        dragging = false;
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! isChoice && ! isSwitch)
            attachment.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue()));
    }

private:
    juce::RangedAudioParameter& param;
    juce::String name;
    juce::LookAndFeel& menuLook;
    bool isChoice, isSwitch, bipolar, dragging = false;
    float value = 0.0f, startNorm = 0.0f, lastX = 0.0f;
    juce::ParameterAttachment attachment;
};

class SettingsSheet : public juce::Component
{
public:
    SettingsSheet (Sq10Processor& p, juce::LookAndFeel& menus)
    {
        setComponentID ("settings");
        int y = 34;
        const auto heading = [this, &y] (const char* text) { y += headings.isEmpty() ? 0 : 8; headings.add ({ text, y }); y += 26; };
        const auto row = [this, &p, &menus, &y] (const char* id, const char* name)
        {
            auto* r = rows.add (new SettingRow (*p.apvts.getParameter (id), name, menus));
            r->setBounds (0, y, width, 26);
            addAndMakeVisible (r);
            y += 26;
        };
        heading ("THIS PROGRAM");
        row (ids::seriesSplit, "24 STEPS: ROW A ON A, ROW B ON B");
        heading ("INSTRUMENT");
        row (ids::transport, "START AND STOP WITH THE HOST");
        row (ids::tempoLock, "CLOCK FROM HOST TEMPO");
        row (ids::midiKeys, "MIDI KEYS");
        row (ids::keyRestart, "TRANSPOSE: FIRST KEY RESTARTS");
        row (ids::transposeB, "TRANSPOSE B TOO");
        row (ids::patternKeys, "C1 TO D#2 PICK THE PATTERN");
        row (ids::midiOut, "MIDI NOTES OUT");
        row (ids::ccB, "CHANNEL B AS MIDI CC");
        row (ids::ccC, "CHANNEL C AS MIDI CC");
        row (ids::pitchLaw, "A AND B PITCH LAW");
        row (ids::fullScale, "VOLTAGE AT FULL SCALE");
        row (ids::drift, "DRIFT");
        setSize (width, y + 8);
    }

    std::function<void()> onClose;
    static constexpr int width = 380;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (cn::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (cn::keyBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (cn::text);
        g.setFont (uiFont (12.0f, Face::display, 0.24f));
        g.drawText ("SETTINGS", juce::Rectangle<float> (14.0f, 0.0f, 200.0f, 32.0f), juce::Justification::centredLeft);
        g.setColour (cn::muted);
        g.drawLine (r.getRight() - 22.0f, 12.0f, r.getRight() - 14.0f, 20.0f, 1.4f);
        g.drawLine (r.getRight() - 22.0f, 20.0f, r.getRight() - 14.0f, 12.0f, 1.4f);
        for (const auto& h : headings)
        {
            g.setColour (cn::accent);
            g.setFont (uiFont (10.5f, Face::bold, 0.16f));
            g.drawText (h.text, juce::Rectangle<float> (14.0f, (float) h.y, 200.0f, 20.0f), juce::Justification::centredLeft);
            g.setColour (cn::accent.withAlpha (0.35f));
            g.fillRect (14.0f, (float) h.y + 21.0f, r.getWidth() - 28.0f, 1.0f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.position.x > (float) getWidth() - 32.0f && e.position.y < 32.0f && onClose) onClose();
    }

private:
    struct Heading { const char* text; int y; };
    juce::Array<Heading> headings;
    juce::OwnedArray<SettingRow> rows;
};
//==============================================================================
// The rear panel: what the SQ-10 never had. A Contenu editor page (amber on dark), with the step columns
// lined up under the front panel's. Every cell: drag up or down, the wheel, double-click for the default.
class RearPanel : public juce::Component, private juce::Timer
{
public:
    RearPanel (Sq10Processor& p, juce::LookAndFeel& menus) : proc (p), menuLook (menus)
    {
        setComponentID ("rear");
        setOpaque (true);
        using namespace layout;
        const float top = 0.0f;   // the rear panel sits under the bar
        auto paramCell = [this] (juce::Rectangle<float> r, const juce::String& id, float stepSize, juce::String tip, juce::String prefix = {})
        {
            Cell c; c.r = r; c.tip = std::move (tip);
            c.text = [this, id, prefix] { auto* q = proc.apvts.getParameter (id); return prefix + q->getCurrentValueAsText().toUpperCase(); };
            c.nudge = [this, id, stepSize] (int d) { nudgeParam (id, d, stepSize); };
            c.reset = [this, id] { auto* q = proc.apvts.getParameter (id); setNorm (*q, q->getDefaultValue()); };
            if (stepSize == 0.0f) c.menu = id;   // a choice: a click opens its list
            cells.push_back (c);
        };

        // ---- STEP EDIT: the twelve columns of the front panel
        rowY[0] = top + 72.0f; rowY[1] = top + 114.0f; rowY[2] = top + 156.0f; rowY[3] = top + 198.0f;
        for (int i = 0; i < sq10::kSteps; ++i)
            for (int f = 0; f < 4; ++f)
            {
                Cell c; c.r = juce::Rectangle<float> (58.0f, 34.0f).withCentre ({ stepX (i), rowY[f] });
                static const char* const tips[4] = { "RATCHET: TRIGGERS IN THE STEP", "CHANCE THAT THE STEP SOUNDS", "GATE: THE STEP'S OWN LENGTH (DUTY: THE KNOB)", "SLIDE INTO THE STEP" };
                c.tip = "STEP " + juce::String (i + 1) + "  " + tips[f];
                c.text = [this, i, f]
                {
                    const auto s = proc.getStep (i);
                    return f == 0 ? "x" + juce::String (s.ratchet)
                         : f == 1 ? juce::String (s.chance) + "%"
                         : f == 2 ? (s.gate == 0 ? juce::String ("DUTY") : juce::String (s.gate) + "%")
                                  : juce::String (s.slide ? "SLIDE" : "-");
                };
                c.lit = [this, i, f] { const auto s = proc.getStep (i); return f == 0 ? s.ratchet > 1 : f == 1 ? s.chance < 100 : f == 2 ? s.gate > 0 : s.slide; };
                c.nudge = [this, i, f] (int d)
                {
                    auto s = proc.getStep (i);
                    if (f == 0) s.ratchet = (std::uint8_t) juce::jlimit (1, 4, s.ratchet + d);
                    else if (f == 1) s.chance = (std::uint8_t) juce::jlimit (0, 100, s.chance + 5 * d);
                    else if (f == 2) s.gate = (std::uint8_t) juce::jlimit (0, 100, s.gate == 0 && d > 0 ? 5 * d : s.gate + 5 * d);
                    else s.slide = d > 0;
                    proc.setStep (i, s, undoNext);
                };
                c.reset = [this, i, f]
                {
                    auto s = proc.getStep (i); const sq10::Params::Step d;
                    if (f == 0) s.ratchet = d.ratchet; else if (f == 1) s.chance = d.chance; else if (f == 2) s.gate = d.gate; else s.slide = d.slide;
                    proc.setStep (i, s);
                };
                if (f == 3) c.click = [this, i] { auto s = proc.getStep (i); s.slide = ! s.slide; proc.setStep (i, s); };
                else if (f == 0) c.click = [this, i] { auto s = proc.getStep (i); s.ratchet = (std::uint8_t) (s.ratchet % 4 + 1); proc.setStep (i, s); };
                cells.push_back (c);
            }

        // ---- ROWS: each row's own length and clock divider (12-step modes), swing, mutation
        const float lx = 132.0f, dx = 226.0f;
        for (int r = 0; r < 3; ++r)
        {
            paramCell (juce::Rectangle<float> (70.0f, 34.0f).withCentre ({ lx, rowY[r] }), ids::length (r), 1.0f, juce::String ("ROW ") + "ABC"[r] + " PLAYS THIS MANY STEPS");
            paramCell (juce::Rectangle<float> (70.0f, 34.0f).withCentre ({ dx, rowY[r] }), ids::divide (r), 1.0f, juce::String ("ROW ") + "ABC"[r] + " MOVES EVERY N CLOCKS");
        }
        paramCell (juce::Rectangle<float> (70.0f, 34.0f).withCentre ({ lx, rowY[3] }), ids::swing, 0.01f, "SWING: THE FIRST STEP OF EACH PAIR LONGER");
        paramCell (juce::Rectangle<float> (70.0f, 34.0f).withCentre ({ dx, rowY[3] }), ids::mutate, 0.01f, "MUTATE: ROW A MOVES IN THE SCALE EACH PASS");

        // ---- SCALE
        const float sy = top + 282.0f;
        scaleY = sy;
        paramCell (juce::Rectangle<float> (196.0f, 34.0f).withCentre ({ 210.0f, sy }), ids::scale, 0.0f, "A AND B SNAP TO THE SCALE");
        paramCell (juce::Rectangle<float> (70.0f, 34.0f).withCentre ({ 147.0f, sy + 42.0f }), ids::key, 0.0f, "THE SCALE'S KEY");
        paramCell (juce::Rectangle<float> (110.0f, 34.0f).withCentre ({ 255.0f, sy + 42.0f }), ids::scaleRows, 0.0f, "WHICH ROWS THE SCALE ACTS ON", "ON ");

        // ---- PATTERNS: sixteen pads, the chain, the clip
        padY = sy;
        for (int i = 0; i < Sq10Processor::kPatterns; ++i)
        {
            Cell c; c.r = juce::Rectangle<float> (44.0f, 34.0f).withCentre ({ 434.0f + 50.0f * (float) i, sy });
            c.tip = "PATTERN " + juce::String (i + 1) + "  (SHIFT-CLICK: COPY THIS PATTERN INTO IT)";
            c.text = [i] { return juce::String (i + 1); };
            c.lit = [this, i] { return proc.currentPattern() == i; };
            c.pending = [this, i] { return juce::roundToInt (proc.apvts.getRawParameterValue (ids::pattern)->load()) - 1 == i && proc.currentPattern() != i; };
            c.clickMods = [this, i] (const juce::ModifierKeys& m)
            {
                if (m.isShiftDown()) { proc.copyPatternTo (i); say ("PATTERN " + juce::String (proc.currentPattern() + 1) + " COPIED TO " + juce::String (i + 1)); }
                else setNorm (*proc.apvts.getParameter (ids::pattern), proc.apvts.getParameter (ids::pattern)->convertTo0to1 ((float) (i + 1)));
            };
            cells.push_back (c);
        }
        paramCell (juce::Rectangle<float> (90.0f, 34.0f).withCentre ({ 489.0f, sy + 42.0f }), ids::chain, 0.0f, "CHAIN: PLAY PATTERNS 1 TO N IN TURN");
        {
            Cell c; c.r = juce::Rectangle<float> (150.0f, 34.0f).withCentre ({ 734.0f, sy + 42.0f });
            c.tip = "DRAG THIS PATTERN TO THE HOST AS A MIDI CLIP";
            c.text = [] { return juce::String ("DRAG MIDI CLIP"); };
            c.dragOut = true;
            cells.push_back (c);
            Cell d; d.r = juce::Rectangle<float> (120.0f, 34.0f).withCentre ({ 884.0f, sy + 42.0f });
            d.tip = "A MIDI CLIP IN: ITS NOTES TO A, VELOCITY TO C (OR DROP A .MID FILE ON THE PLUGIN)";
            d.text = [] { return juce::String ("IMPORT CLIP"); };
            d.click = [this] { importClip(); };
            cells.push_back (d);
        }

        // ---- ROW TOOLS
        toolY = top + 418.0f;
        static const char* const toolText[sq10::kNumRowTools] = { "<", ">", "REVERSE", "INVERT", "DICE", "CLEAR" };
        for (int r = 0; r < 3; ++r)
        {
            const float y = toolY + 42.0f * (float) r;
            for (int t = 0; t < sq10::kNumRowTools; ++t)
            {
                Cell c; c.r = juce::Rectangle<float> (t < 2 ? 44.0f : 84.0f, 34.0f).withCentre ({ t == 0 ? 434.0f : t == 1 ? 484.0f : 572.0f + 92.0f * (float) (t - 2), y });
                c.tip = juce::String ("ROW ") + "ABC"[r] + ": " + juce::String (sq10::rowToolName (t)).toUpperCase() + (t == sq10::randomise ? " (IN THE SCALE)" : "");
                c.text = [t] { return juce::String (toolText[t]); };
                c.click = [this, t, r] { proc.applyRowTool (t, r); };
                cells.push_back (c);
            }
            for (int to = 0, n = 0; to < 3; ++to)
            {
                if (to == r) continue;
                Cell c; c.r = juce::Rectangle<float> (84.0f, 34.0f).withCentre ({ 960.0f + 92.0f * (float) n++, y });
                c.tip = juce::String ("COPY ROW ") + "ABC"[r] + " ONTO ROW " + "ABC"[to] + " (SHIFT: A FIFTH UP)";
                c.text = [to] { return juce::String ("TO ") + "ABC"[to]; };
                c.clickMods = [this, r, to] (const juce::ModifierKeys& m) { proc.copyRow (r, to, m.isShiftDown() ? 7 : 0); };
                cells.push_back (c);
            }
        }

        // ---- SNAPSHOTS and MORPH
        for (int w = 0; w < 2; ++w)
        {
            Cell c; c.r = juce::Rectangle<float> (96.0f, 34.0f).withCentre ({ 88.0f + 106.0f * (float) w, toolY });
            c.tip = juce::String ("KEEP THE 36 VOLTAGE CONTROLS AS SNAPSHOT ") + "AB"[w];
            c.text = [w] { return juce::String ("STORE ") + "AB"[w]; };
            c.lit = [this, w] { return proc.hasSnapshot (w); };
            c.click = [this, w] { proc.storeSnapshot (w); say (juce::String ("SNAPSHOT ") + "AB"[w] + " STORED"); };
            cells.push_back (c);
        }
        paramCell (juce::Rectangle<float> (202.0f, 34.0f).withCentre ({ 141.0f, toolY + 42.0f }), ids::morph, 0.01f, "MORPH: FROM SNAPSHOT A TO B");
        {
            Cell c; c.r = juce::Rectangle<float> (202.0f, 34.0f).withCentre ({ 141.0f, toolY + 84.0f });
            c.tip = "MORPH ON: THE KNOBS FOLLOW A TO B";
            c.text = [this] { return juce::String (on (ids::morphOn) ? "MORPH ON" : "MORPH OFF"); };
            c.lit = [this] { return on (ids::morphOn); };
            c.click = [this]
            {
                if (! proc.hasSnapshot (0) || ! proc.hasSnapshot (1)) { say ("STORE A AND B FIRST"); return; }
                auto* q = proc.apvts.getParameter (ids::morphOn); setNorm (*q, on (ids::morphOn) ? 0.0f : 1.0f);
            };
            cells.push_back (c);
        }
    }

    std::function<void (const juce::String&)> onReadout;

    void visibilityChanged() override { if (isVisible()) startTimerHz (15); else stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        using namespace layout;
        const auto area = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1e21), 0.0f, area.getY(), juce::Colour (0xff17181a), 0.0f, area.getBottom(), false));
        g.fillAll();
        g.setTiledImageFill (fineGrain(), 0, 0, 0.18f);
        g.fillRect (area);

        auto heading = [&g] (const char* t, float x, float y)
        {
            g.setColour (cn::accent);
            g.setFont (uiFont (11.5f * uiScale, Face::bold, 0.16f));
            g.drawText (t, juce::Rectangle<float> (x, y - 8.0f, 300.0f, 16.0f), juce::Justification::centredLeft, false);
        };
        auto label = [&g] (const juce::String& t, float x, float y, juce::Justification j = juce::Justification::centredLeft, float w = 80.0f)
        {
            g.setColour (cn::text.withAlpha (0.8f));
            g.setFont (uiFont (10.5f * uiScale, Face::bold, 0.1f));
            g.drawText (t, juce::Rectangle<float> (j == juce::Justification::centredRight ? x - w : x, y - 8.0f, w, 16.0f), j, false);
        };
        const float top = 0.0f;
        g.setColour (cn::rule);
        g.fillRect (16.0f, scaleY - 44.0f, area.getWidth() - 32.0f, 1.0f);
        g.fillRect (16.0f, toolY - 44.0f, area.getWidth() - 32.0f, 1.0f);
        g.fillRect (316.0f, top + 16.0f, 1.0f, toolY + 110.0f - top);

        heading ("ROWS", 24.0f, top + 28.0f);
        label ("LENGTH", lx() - 40.0f, top + 42.0f, juce::Justification::centred); label ("DIVIDE", dx() - 40.0f, top + 42.0f, juce::Justification::centred);
        for (int r = 0; r < 3; ++r) label (juce::String::charToString ((juce::juce_wchar) ('A' + r)), 34.0f, rowY[r]);
        label ("SWING", lx() - 40.0f, rowY[3] + 28.0f, juce::Justification::centred);
        label ("MUTATE", dx() - 40.0f, rowY[3] + 28.0f, juce::Justification::centred);

        heading ("STEP EDIT", 340.0f, top + 28.0f);
        const int now = proc.lamps.load (std::memory_order_relaxed) & 0xfff;
        for (int i = 0; i < sq10::kSteps; ++i)
        {
            const bool lit = (now & (1 << i)) != 0;
            g.setColour (lit ? cn::accent : cn::text.withAlpha (0.8f));
            g.setFont (uiFont (11.0f * uiScale, Face::bold));
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (40.0f, 16.0f).withCentre ({ stepX (i), top + 40.0f }), juce::Justification::centred, false);
        }
        static const char* const fields[4] = { "RATCHET", "CHANCE", "GATE", "SLIDE" };
        for (int f = 0; f < 4; ++f) label (fields[f], 398.0f, rowY[f], juce::Justification::centredRight, 80.0f);

        heading ("SCALE", 24.0f, scaleY - 26.0f);
        label ("KEY", 34.0f, scaleY + 42.0f);
        heading ("PATTERNS", 410.0f, scaleY - 26.0f);
        label ("CHAIN", 398.0f, scaleY + 42.0f, juce::Justification::centredRight, 60.0f);
        heading ("SNAPSHOTS", 24.0f, toolY - 26.0f);
        heading ("ROW TOOLS", 410.0f, toolY - 26.0f);
        for (int r = 0; r < 3; ++r) label (juce::String::charToString ((juce::juce_wchar) ('A' + r)), 398.0f, toolY + 42.0f * (float) r, juce::Justification::centredRight, 30.0f);

        for (const auto& c : cells) drawCell (g, c);

        g.setColour (cn::text.withAlpha (0.55f));
        g.setFont (uiFont (10.5f * uiScale, Face::sans));
        g.drawText ("Not on the SQ-10: everything here is off or neutral until set.  Drag a value up or down, double-click for its default.  REAR again shows the front.",
                    juce::Rectangle<float> (24.0f, area.getBottom() - 30.0f, area.getWidth() - 48.0f, 18.0f), juce::Justification::centredLeft, false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        active = cellAt (e.position);
        dragged = 0.0f; dragging = false; startY = e.position.y;
        if (active >= 0) tell (active);
        if (active >= 0 && cells[(size_t) active].dragOut) startClipDrag();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (active < 0 || ! cells[(size_t) active].nudge) return;
        const float d = startY - e.position.y - dragged;
        const int steps = (int) (d / 7.0f);
        if (steps != 0)
        {
            undoNext = ! dragging;   // one undo step for the whole drag
            dragging = true;
            dragged += (float) steps * 7.0f;
            cells[(size_t) active].nudge (steps);
            undoNext = true;
            tell (active); repaint();
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (active < 0) return;
        auto& c = cells[(size_t) active];
        if (! dragging && c.r.contains (e.position))
        {
            if (c.clickMods) c.clickMods (e.mods);
            else if (c.click) c.click();
            else if (c.menu.isNotEmpty()) choiceMenu (c);
            tell (active);
        }
        dragging = false; active = -1;
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = cellAt (e.position);
        if (i >= 0 && cells[(size_t) i].reset && cells[(size_t) i].menu.isEmpty()) { cells[(size_t) i].reset(); tell (i); repaint(); }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int i = cellAt (e.position);
        if (i < 0 || ! cells[(size_t) i].nudge || w.deltaY == 0.0f) return;
        cells[(size_t) i].nudge (w.deltaY > 0 ? 1 : -1);
        tell (i); repaint();
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = cellAt (e.position);
        if (i != hover) { hover = i; if (i >= 0) tell (i); repaint(); }
        setMouseCursor (i < 0 ? juce::MouseCursor::NormalCursor : cells[(size_t) i].nudge ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { if (hover >= 0) { hover = -1; repaint(); } }

private:
    struct Cell
    {
        juce::Rectangle<float> r;
        juce::String tip, menu;                                 // menu: a choice parameter's id
        std::function<juce::String()> text;
        std::function<bool()> lit, pending;
        std::function<void (int)> nudge;
        std::function<void()> reset, click;
        std::function<void (const juce::ModifierKeys&)> clickMods;
        bool dragOut = false;
    };

    static float lx() { return 132.0f; }
    static float dx() { return 226.0f; }
    bool on (const char* id) const { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; }

    void timerCallback() override { repaint(); }

    int cellAt (juce::Point<float> p) const
    {
        for (size_t i = 0; i < cells.size(); ++i) if (cells[i].r.contains (p)) return (int) i;
        return -1;
    }
    void say (const juce::String& s) { if (onReadout) onReadout (s); }
    void tell (int i) { const auto& c = cells[(size_t) i]; say (c.tip + (c.text && ! c.click && ! c.clickMods && ! c.dragOut ? ":  " + c.text() : juce::String())); }

    void nudgeParam (const juce::String& id, int d, float stepSize)
    {
        auto* q = proc.apvts.getParameter (id);
        const auto range = q->getNormalisableRange();
        const float v = juce::jlimit (range.start, range.end, q->convertFrom0to1 (q->getValue()) + stepSize * (float) d);
        setNorm (*q, q->convertTo0to1 (v));
    }
    static void setNorm (juce::RangedAudioParameter& q, float norm)
    {
        q.beginChangeGesture();
        q.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
        q.endChangeGesture();
    }

    void choiceMenu (const Cell& c)
    {
        auto* q = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (c.menu));
        if (q == nullptr) return;
        juce::PopupMenu menu;
        menu.setLookAndFeel (&menuLook);
        for (int i = 0; i < q->choices.size(); ++i) menu.addItem (i + 1, q->choices[i], true, i == q->getIndex());
        juce::Component::SafePointer<RearPanel> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition().withMinimumWidth (140), [safe, q] (int r)
        {
            if (r > 0 && safe != nullptr) { setNorm (*q, q->convertTo0to1 ((float) (r - 1))); safe->repaint(); }
        });
    }

    void startClipDrag()
    {
        const auto file = proc.writeMidiClip();
        if (! file.existsAsFile()) { say ("THE CLIP COULD NOT BE WRITTEN"); return; }
        say ("DRAG TO A TRACK: " + file.getFileName().toUpperCase());
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }

    void importClip()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import a MIDI clip", juce::File(), "*.mid;*.midi");
        juce::Component::SafePointer<RearPanel> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || ! fc.getResult().existsAsFile()) return;
            safe->say (safe->proc.readMidiClip (fc.getResult()) ? "CLIP IMPORTED: " + fc.getResult().getFileName().toUpperCase() : juce::String ("NO NOTES IN THAT FILE"));
        });
    }

    void drawCell (juce::Graphics& g, const Cell& c) const
    {
        const bool lit = c.lit && c.lit(), pend = c.pending && c.pending();
        const bool isHover = &c == (hover >= 0 ? &cells[(size_t) hover] : nullptr);
        const auto r = c.r.reduced (2.0f);
        g.setColour (lit ? cn::accent.withAlpha (0.18f) : juce::Colour (0xff26282b));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (pend ? cn::accent : lit ? cn::accent.withAlpha (0.7f) : isHover ? cn::muted : cn::rule.brighter (0.15f));
        g.drawRoundedRectangle (r, 4.0f, pend ? 1.6f : 1.0f);
        const bool value = c.nudge != nullptr || c.menu.isNotEmpty();
        g.setColour (lit ? cn::lcdBright : value ? cn::lcdText : cn::text.withAlpha (0.88f));
        g.setFont (value ? uiFont (12.0f * uiScale, Face::mono) : uiFont (10.5f * uiScale, Face::bold, 0.08f));
        g.drawFittedText (c.text ? c.text() : juce::String(), r.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }

    Sq10Processor& proc;
    juce::LookAndFeel& menuLook;
    std::vector<Cell> cells;
    std::unique_ptr<juce::FileChooser> chooser;
    float rowY[4] = {}, scaleY = 0.0f, padY = 0.0f, toolY = 0.0f;
    int active = -1, hover = -1;
    float dragged = 0.0f, startY = 0.0f;
    bool dragging = false, undoNext = true;
};
} // namespace

//==============================================================================
class Sq10Editor::Panel : public juce::Component
{
public:
    // Knobs 0..35 are the voltage controls (row * 12 + step), then these; the mode switch comes last.
    enum { knobClock = 36, knobPortA, knobPortB, knobDuty, kNumKnobs, kModeSwitch = kNumKnobs };

    Panel (Sq10Processor& p, juce::LookAndFeel& menus)
        : proc (p), menuLook (menus), sheet (p, menus), rear (p, menus),
          modeAttachment (*p.apvts.getParameter (ids::mode), [this] (float v) { modePos = juce::roundToInt (v); if (ready) { showValue (kModeSwitch); repaint(); } }),
          rangeAAttachment (*p.apvts.getParameter (ids::rangeA), [this] (float v) { range5[0] = v > 0.5f; if (ready) { readout = "CHANNEL A RANGE: " + juce::String (range5[0] ? "+/-5 V" : "+/-1 V"); repaint(); } }),
          rangeBAttachment (*p.apvts.getParameter (ids::rangeB), [this] (float v) { range5[1] = v > 0.5f; if (ready) { readout = "CHANNEL B RANGE: " + juce::String (range5[1] ? "+/-5 V" : "+/-1 V"); repaint(); } }),
          startStopAttachment (*p.apvts.getParameter (ids::startStop), [this] (float v) { keyDown[0] = v > 0.5f; if (ready) repaint(); }),
          stepAttachment (*p.apvts.getParameter (ids::step), [this] (float v) { keyDown[1] = v > 0.5f; if (ready) repaint(); })
    {
        setOpaque (true);
        // The bar counts in editor units: the same keys, LCD and type as the MS-50's
        bar.setInterceptsMouseClicks (false, true);
        bar.setBounds (0, 0, layout::kEditorWidth, 40);
        bar.setTransform (juce::AffineTransform::scale (uiScale));
        addAndMakeVisible (bar);
        for (int k = 0; k < kNumKnobs; ++k)
        {
            knobAttachments.add (new juce::ParameterAttachment (*p.apvts.getParameter (knobId (k)), [this, k] (float v)
            {
                if (! (k < 36 && ready && morphActive())) knobValue[k] = v;
                if (ready) { showValue (k); repaintHw (circle (knobCentre (k), knobRadius (k) * 1.9f).toNearestInt()); repaintBar (lcdArea); }
            }));
            knobAttachments.getLast()->sendInitialUpdate();
        }
        modeAttachment.sendInitialUpdate();
        rangeAAttachment.sendInitialUpdate();
        rangeBAttachment.sendInitialUpdate();
        startStopAttachment.sendInitialUpdate();
        stepAttachment.sendInitialUpdate();
        patch = proc.getPatch();
        patchSeen = proc.patchSerial.load();

        presets.setLookAndFeel (&lcdLook);
        refreshPresets();
        presets.onChange = [this]
        {
            const int id = presets.getSelectedId();
            if (id >= firstUserPresetId) proc.loadUserPreset (presets.getText());
            else if (id > 0) proc.setCurrentProgram (id - 1);
            readout = {}; repaint();
        };
        presets.setBounds (lcdArea.getX() + 10, lcdArea.getY() + 1, presetBoxWidth, lcdArea.getHeight() - 2);
        bar.addAndMakeVisible (presets);

        previousKey.setBounds (156, 6, 30, 28);
        nextKey.setBounds (188, 6, 30, 28);
        previousKey.onClick = [this] { stepPreset (-1); };
        nextKey.onClick = [this] { stepPreset (1); };
        bar.addAndMakeVisible (previousKey);
        bar.addAndMakeVisible (nextKey);

        saveKey.setBounds (688, 6, 58, 28);
        saveKey.onClick = [this] { if (onSave) onSave(); };
        bar.addAndMakeVisible (saveKey);
        rearKey.setBounds (752, 6, 62, 28);
        rearKey.onClick = [this] { showRear (! rear.isVisible()); };
        bar.addAndMakeVisible (rearKey);
        rear.setBounds (0, layout::kTopBar, layout::kBaseWidth, lowerBottom - topBar);
        rear.onReadout = [this] (const juce::String& s) { readout = s; repaintBar (lcdArea); };
        addChildComponent (rear);
        showRear (proc.showRear.load());
        settingsKey.setBounds (818, 6, 32, 28);
        settingsKey.onClick = [this] { showSettings (! sheet.isVisible()); };
        bar.addAndMakeVisible (settingsKey);
        menuKey.setBounds (layout::kEditorWidth - 40, 9, 28, 22);
        menuKey.onClick = [this] { if (onMenu) onMenu (menuKey); };
        bar.addAndMakeVisible (menuKey);

        sheet.setTopLeftPosition (layout::kEditorWidth - 12 - SettingsSheet::width, 46);
        sheet.setTransform (juce::AffineTransform::scale (uiScale));   // the sheet counts in editor units, as on the MS-50
        sheet.onClose = [this] { showSettings (false); };
        addChildComponent (sheet);
        addMouseListener (this, true);   // a click on the panel closes the sheet
        ready = true;
    }

    ~Panel() override { presets.setLookAndFeel (nullptr); }

    std::function<void()> onSave;
    std::function<void (juce::Component&)> onMenu;

    bool morphActive() const
    {
        return proc.apvts.getRawParameterValue (ids::morphOn)->load() > 0.5f && proc.hasSnapshot (0) && proc.hasSnapshot (1);
    }

    void showRear (bool on)
    {
        rear.setVisible (on);
        rearKey.setLit (on);
        proc.showRear.store (on);
        if (on) { rear.toFront (false); if (sheet.isVisible()) sheet.toFront (false); }
        readout = on ? "REAR PANEL: NOT ON THE SQ-10" : juce::String();
        repaint();
    }

    void showSettings (bool on)
    {
        sheet.setVisible (on);
        settingsKey.setLit (on);
        if (on) sheet.toFront (false);
    }

    void refreshPresets()
    {
        presets.clear (juce::dontSendNotification);
        const auto& factory = sq10::factoryPresets();
        const char* group = "";
        for (int i = 0; i < (int) factory.size(); ++i)
        {
            if (juce::String (factory[(size_t) i].group) != group) { group = factory[(size_t) i].group; presets.addSectionHeading (group); }
            presets.addItem (factory[(size_t) i].name, i + 1);
        }
        const auto mine = Sq10Processor::userPresetNames();
        if (! mine.isEmpty()) presets.addSectionHeading ("Your programs");
        for (int i = 0; i < mine.size(); ++i) presets.addItem (mine[i], firstUserPresetId + i);
        const int user = mine.indexOf (proc.currentUserPreset);
        presets.setSelectedId (user >= 0 ? firstUserPresetId + user : proc.getCurrentProgram() + 1, juce::dontSendNotification);
    }

    void tick()
    {
        if (const int serial = proc.patchSerial.load(); serial != patchSeen && dragJack < 0)
        {
            patchSeen = serial;
            patch = proc.getPatch();
            repaint();
        }
        const int l = proc.lamps.load (std::memory_order_relaxed);
        if (l != lamps)
        {
            const int changed = l ^ lamps;
            lamps = l;
            for (int i = 0; i < 15; ++i)
                if ((changed & (1 << i)) != 0) repaintHw (circle (lampCentre (i), 15.0f).toNearestInt());
        }
        if (++voltTick >= 3)   // the readings in the host strip, ten times a second
        {
            voltTick = 0;
            const float v[3] = { proc.voltsA.load (std::memory_order_relaxed), proc.voltsB.load (std::memory_order_relaxed), proc.voltsC.load (std::memory_order_relaxed) };
            if (std::abs (v[0] - volts[0]) > 0.004f || std::abs (v[1] - volts[1]) > 0.004f || std::abs (v[2] - volts[2]) > 0.004f)
            {
                for (int i = 0; i < 3; ++i) volts[i] = v[i];
                repaintHw (juce::Rectangle<int> (936, lowerBottom + 1, layout::kBaseWidth - 936, layout::kInterfaceHeight - 1));
            }
        }
        // MORPH on: the 36 knobs show what they give
        const bool morph = morphActive();
        if (morph || morphShown)
        {
            for (int k = 0; k < 36; ++k)
            {
                const float v = morph ? proc.morphedKnob (k) : proc.apvts.getRawParameterValue (knobId (k))->load();
                if (std::abs (v - knobValue[k]) > 1e-4f) { knobValue[k] = v; repaintHw (circle (knobCentre (k), knobRadius (k) * 1.9f).toNearestInt()); }
            }
            morphShown = morph;
        }
        if (const int rec = proc.recordStep.load (std::memory_order_relaxed); rec != recordSeen)
        {
            recordSeen = rec;
            if (rec >= 0) { readout = "STEP RECORD: NEXT " + juce::String::charToString ((juce::juce_wchar) ('A' + rec / 12)) + juce::String (rec % 12 + 1); repaintBar (lcdArea); }
        }
        if (const int count = proc.midiActivity.load (std::memory_order_relaxed); count != midiSeen) { midiSeen = count; midiGlow = 5; }
        else if (midiGlow > 0) --midiGlow;
        if ((midiGlow > 0) != midiLit) { midiLit = midiGlow > 0; repaintBar ({ 852, 0, 60, 40 }); }
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        const float wanted = std::ceil (juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor()) * 4.0f) / 4.0f;
        if (background.isNull() || std::abs (wanted - backgroundScale) > 0.01f)
            renderBackground (wanted);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (background, juce::Rectangle<float> (0.0f, 0.0f, (float) layout::kBaseWidth, (float) panelHeight));

        g.saveState();
        g.addTransform (juce::AffineTransform::scale (uiScale));   // the bar, in editor units
        // LCD: the last control touched, right of the program name
        const auto text = lcdArea.withTrimmedLeft (presetBoxWidth + 20).withTrimmedRight (12);
        if (readout.isEmpty())
        {
            g.setColour (cn::lcdDim.withAlpha (0.7f));
            g.setFont (uiFont (9.5f, Face::mono, 0.12f));
            g.drawText ("ANALOG SEQUENCER", text, juce::Justification::centredRight);
        }
        else
        {
            g.setColour (cn::lcdText);
            g.setFont (uiFont (12.0f, Face::mono));
            g.drawText (readout, text, juce::Justification::centredRight);
        }
        // MIDI in
        {
            const juce::Point<float> c (868.0f, 20.0f);
            if (midiLit) { g.setColour (cn::accent.withAlpha (0.3f)); g.fillEllipse (circle (c, 6.0f)); }
            g.setColour (midiLit ? cn::accent : cn::ledOff);
            g.fillEllipse (circle (c, 3.0f));
            g.setColour (cn::muted);
            g.setFont (uiFont (8.5f, Face::bold, 0.12f));
            g.drawText ("MIDI", 876, 0, 30, 40, juce::Justification::centredLeft);
        }
        g.restoreState();
        g.addTransform (juce::AffineTransform::translation (0.0f, (float) kShift));   // the panel, in its own units

        const auto clip = g.getClipBounds().toFloat();
        for (int k = 0; k < kNumKnobs; ++k)
            if (circle (knobCentre (k), knobRadius (k) * 2.0f).intersects (clip))
                drawKnob (g, knobCentre (k), knobRadius (k), knobAngle (knobValue[k]));
        drawKnob (g, pt (layout::kMode), layout::kModeKnobRadius, layout::kModeAngle[juce::jlimit (0, 5, modePos)] * kPi / 180.0f);

        for (int i = 0; i < 15; ++i) drawLamp (g, lampCentre (i), (lamps & (1 << i)) != 0);
        drawRangeSwitch (g, pt (layout::kRangeA), range5[0]);
        drawRangeSwitch (g, pt (layout::kRangeB), range5[1]);
        drawKey (g, pt (layout::kStartStopKey), keyDown[0]);
        drawKey (g, pt (layout::kStepKey), keyDown[1]);
        drawHostReadings (g);
        drawCables (g);
    }

    //==========================================================================
    // The panel's units start under the bar; the bar counts in editor units.
    static juce::Point<float> hw (const juce::MouseEvent& e) { return e.position.translated (0.0f, -(float) kShift); }
    void repaintHw (juce::Rectangle<int> r) { repaint (r.translated (0, kShift)); }
    void repaintBar (juce::Rectangle<int> r) { repaint (r.toFloat().transformedBy (juce::AffineTransform::scale (uiScale)).getSmallestIntegerContainer()); }

    static juce::String knobId (int k)
    {
        if (k < 36) return ids::stepKnob (k / 12, k % 12);
        return k == knobClock ? ids::clock : k == knobPortA ? ids::portA : k == knobPortB ? ids::portB : ids::duty;
    }
    static juce::Point<float> knobCentre (int k)
    {
        if (k < 36) return { layout::stepX (k % 12), layout::kRowY[k / 12] };
        return pt (k == knobClock ? layout::kClock : k == knobPortA ? layout::kPortA : k == knobPortB ? layout::kPortB : layout::kDuty);
    }
    static float knobRadius (int k) { return k == knobClock ? layout::kClockKnobRadius : layout::kSmallKnobRadius; }
    static juce::Point<float> lampCentre (int i)
    {
        if (i < 12) return { layout::stepX (i) + 1.5f, layout::kStepLedY };
        return pt (i == 12 ? layout::kLedA : i == 13 ? layout::kLedB : layout::kClockLed);
    }
    static juce::Rectangle<float> keyArea (layout::Point c)
    {
        return juce::Rectangle<float> (layout::kKeyHalfW * 2.0f, layout::kKeyHalfH * 2.0f).withCentre (pt (c));
    }
    static juce::Rectangle<float> switchArea (layout::Point c)
    {
        return juce::Rectangle<float> (layout::kSwitchHalfW * 2.0f, layout::kSwitchHalfH * 2.0f).withCentre (pt (c));
    }

    // Mouse: plugs and jacks first, then the knobs, the keys and the switches.
    int jackAt (juce::Point<float> p) const
    {
        int best = -1; float bestD = 20.0f;
        for (int j = 0; j < sq10::kNumJacks; ++j)
        {
            const float d = pt (layout::jackCentre (j)).getDistanceFrom (p);
            if (d < bestD) { bestD = d; best = j; }
        }
        return best;
    }
    int knobAt (juce::Point<float> p) const
    {
        for (int k = 0; k < kNumKnobs; ++k)
            if (knobCentre (k).getDistanceFrom (p) <= knobRadius (k) + 3.0f) return k;
        if (pt (layout::kMode).getDistanceFrom (p) <= layout::kModeKnobRadius + 3.0f) return kModeSwitch;
        return -1;
    }
    int keyAt (juce::Point<float> p) const
    {
        return keyArea (layout::kStartStopKey).contains (p) ? 0 : keyArea (layout::kStepKey).contains (p) ? 1 : -1;
    }
    int switchAt (juce::Point<float> p) const
    {
        return switchArea (layout::kRangeA).expanded (3.0f).contains (p) ? 0 : switchArea (layout::kRangeB).expanded (3.0f).contains (p) ? 1 : -1;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* c = e.eventComponent;
        if (sheet.isVisible() && c != &sheet && ! sheet.isParentOf (c) && c != &settingsKey)
            showSettings (false);
        if (c != this) return;
        const auto p = hw (e);

        if (const int jack = jackAt (p); jack >= 0)
        {
            const int cable = patch.cableAt (jack);
            if (e.mods.isPopupMenu())
            {
                if (cable >= 0) { patch.remove (cable); commitPatch(); }
                return;
            }
            if (cable >= 0)
            {
                // pick the plug up: the other end stays where it is
                dragJack = patch.cables[cable].a == jack ? patch.cables[cable].b : patch.cables[cable].a;
                dragColour = patch.cables[cable].colour;
                dragFrom = jack;
                patch.remove (cable);
                proc.setPatch (patch, true);
                patchSeen = proc.patchSerial.load();
            }
            else
            {
                dragJack = jack; dragFrom = -1;
                dragColour = nextColour();
            }
            dragPos = p;
            repaint();
            return;
        }
        if (const int knob = knobAt (p); knob >= 0)
        {
            if (knob < 36 && morphActive()) { readout = "MORPH IS ON: THE KNOBS FOLLOW A TO B (REAR PANEL)"; repaintBar (lcdArea); return; }
            if (e.mods.isPopupMenu()) { knobMenu (knob); return; }
            dragKnob = knob;
            dragStart = knob == kModeSwitch ? (float) modePos : knobValue[knob];
            lastY = p.y; lastX = p.x;
            if (knob == kModeSwitch) modeAttachment.beginGesture(); else knobAttachments[knob]->beginGesture();
            showValue (knob);
            repaintBar (lcdArea);
            return;
        }
        if (const int key = keyAt (p); key >= 0)
        {
            heldKey = key;
            (key == 0 ? startStopAttachment : stepAttachment).setValueAsCompleteGesture (1.0f);
            return;
        }
        if (const int sw = switchAt (p); sw >= 0)
            (sw == 0 ? rangeAAttachment : rangeBAttachment).setValueAsCompleteGesture (range5[sw] ? 0.0f : 1.0f);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        if (dragJack >= 0) { dragPos = hw (e); hoverJack = jackAt (hw (e)); repaint(); return; }
        if (dragKnob < 0) return;
        const float delta = (lastY - hw (e).y) + (hw (e).x - lastX);
        lastY = hw (e).y; lastX = hw (e).x;
        if (dragKnob == kModeSwitch)
        {
            dragStart = juce::jlimit (0.0f, 5.0f, dragStart + delta / 22.0f);
            modeAttachment.setValueAsPartOfGesture ((float) juce::roundToInt (dragStart));
        }
        else
        {
            dragStart = juce::jlimit (0.0f, 1.0f, dragStart + delta / (e.mods.isShiftDown() ? 1600.0f : 200.0f));
            knobAttachments[dragKnob]->setValueAsPartOfGesture (dragStart);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        if (dragJack >= 0)
        {
            const int target = jackAt (hw (e));
            // a plug dropped on a free jack of the other kind makes the cable; dropped anywhere else it is taken away
            if (target >= 0 && target != dragJack && ! patch.plugged (target) && sq10::isOutput (target) != sq10::isOutput (dragJack))
            {
                const int from = sq10::isOutput (dragJack) ? dragJack : target, to = sq10::isOutput (dragJack) ? target : dragJack;
                patch.add (from, to, dragColour);
                readout = jackName (from) + "  >  " + jackName (to);
            }
            else if (target >= 0 && target != dragJack && ! patch.plugged (target))
                readout = sq10::isOutput (target) ? "TWO OUTPUTS: NO CABLE" : "TWO INPUTS: NO CABLE";
            dragJack = -1; hoverJack = -1;
            commitPatch (dragFrom < 0);
            dragFrom = -1;
            return;
        }
        if (dragKnob >= 0)
        {
            if (dragKnob == kModeSwitch) modeAttachment.endGesture(); else knobAttachments[dragKnob]->endGesture();
            dragKnob = -1;
        }
        if (heldKey >= 0)
        {
            (heldKey == 0 ? startStopAttachment : stepAttachment).setValueAsCompleteGesture (0.0f);
            heldKey = -1;
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        if (jackAt (hw (e)) >= 0) return;
        const int knob = knobAt (hw (e));
        if (knob >= 0 && knob < kNumKnobs)
            if (auto* param = proc.apvts.getParameter (knobId (knob)))
                knobAttachments[knob]->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (e.eventComponent != this) return;
        const int knob = knobAt (hw (e));
        if (knob >= 0 && knob < kNumKnobs)
            knobAttachments[knob]->setValueAsCompleteGesture (juce::jlimit (0.0f, 1.0f, knobValue[knob] + wheel.deltaY * (e.mods.isShiftDown() ? 0.02f : 0.12f)));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        const int jack = jackAt (hw (e));
        if (jack != hoverJack)
        {
            hoverJack = jack;
            if (jack >= 0) { readout = jackName (jack); repaintBar (lcdArea); }
        }
        if (const int knob = jack < 0 ? knobAt (hw (e)) : -1; knob != hoverKnob)
        {
            hoverKnob = knob;
            if (knob >= 0 && dragKnob < 0) { showValue (knob); repaintBar (lcdArea); }
        }
        setMouseCursor (jack >= 0 || keyAt (hw (e)) >= 0 || switchAt (hw (e)) >= 0 ? juce::MouseCursor::PointingHandCursor
                        : knobAt (hw (e)) >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    }

private:
    void commitPatch (bool undoable = true)
    {
        proc.setPatch (patch, undoable);
        patchSeen = proc.patchSerial.load();
        repaint();
    }

    int nextColour() const
    {
        int used[5] = { 0, 0, 0, 0, 0 };
        for (int i = 0; i < patch.count; ++i) ++used[patch.cables[i].colour % 5];
        int best = 0;
        for (int i = 1; i < 5; ++i) if (used[i] < used[best]) best = i;
        return best;
    }

    // What a voltage control gives at its jack: volts, and for A and B the interval at 1 V per octave.
    double stepVolts (int knob, float value) const
    {
        const int row = knob / 12;
        if (row == 2) return 5.0 * value;
        return (2.0 * value - 1.0) * sq10::Engine::kStepVolts * (range5[row] ? 1.0 : sq10::Engine::kRange1Gain);
    }

    void knobMenu (int knob)
    {
        if (knob >= kNumKnobs) return;
        juce::PopupMenu menu;
        menu.setLookAndFeel (&menuLook);
        juce::Component::SafePointer<Panel> safe (this);
        menu.addItem ("Type a value...", [safe, knob]
        {
            if (safe == nullptr) return;
            auto* param = safe->proc.apvts.getParameter (knobId (knob));
            const bool isStep = knob < 36;
            auto* box = new juce::AlertWindow (param->getName (64), isStep ? "Volts at the jack:" : "The position, 0 to 10:", juce::MessageBoxIconType::NoIcon, safe.getComponent());
            box->setLookAndFeel (&safe->menuLook);
            box->addTextEditor ("value", isStep ? juce::String (safe->stepVolts (knob, safe->knobValue[knob]), 3) : juce::String (safe->knobValue[knob] * 10.0f, 2));
            box->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            box->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            box->enterModalState (true, juce::ModalCallbackFunction::create ([safe, box, knob, isStep] (int result)
            {
                if (result != 1 || safe == nullptr) return;
                const double typed = box->getTextEditorContents ("value").replaceCharacter (',', '.').getDoubleValue();
                double value = typed / 10.0;
                if (isStep)
                {
                    const double span = safe->stepVolts (knob, 1.0f) - safe->stepVolts (knob, 0.0f);
                    value = (typed - safe->stepVolts (knob, 0.0f)) / span;
                }
                safe->knobAttachments[knob]->setValueAsCompleteGesture ((float) juce::jlimit (0.0, 1.0, value));
            }), true);
        });
        menu.addItem ("Reset", [safe, knob]
        {
            if (safe == nullptr) return;
            auto* param = safe->proc.apvts.getParameter (knobId (knob));
            safe->knobAttachments[knob]->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }

    void stepPreset (int delta)
    {
        const int n = presets.getNumItems();
        if (n > 0) presets.setSelectedItemIndex ((presets.getSelectedItemIndex() + delta + n) % n);
    }

    void showValue (int knob)
    {
        if (knob < 36)
        {
            const double v = stepVolts (knob, knobValue[knob]);
            readout = juce::String ("CHANNEL ") + "ABC"[knob / 12] + " STEP " + juce::String (knob % 12 + 1) + ": " + (v > 0.0005 ? "+" : "") + juce::String (v, 2) + " V";
            if (knob < 24)
            {
                // the note at 1 V per octave, 0 V = C3; with a scale on, the note it snaps to
                const int scaleIndex = juce::roundToInt (proc.apvts.getRawParameterValue (ids::scale)->load());
                const int rows = juce::roundToInt (proc.apvts.getRawParameterValue (ids::scaleRows)->load());
                const bool snaps = scaleIndex > 0 && (rows == 0 || rows == knob / 12 + 1);
                const double semis = v * 12.0;
                const int n = snaps ? sq10::nearestInScale (sq10::scaleMask (scaleIndex, juce::roundToInt (proc.apvts.getRawParameterValue (ids::key)->load())), semis) : juce::roundToInt (semis);
                const int cents = juce::roundToInt ((semis - n) * 100.0);
                readout << "  " << sq10::noteName (n) << juce::String (3 + (int) std::floor (n / 12.0));
                if (snaps) readout << " (SCALE)";
                else if (cents != 0) readout << " " << (cents > 0 ? "+" : "") << juce::String (cents) << " CT";
            }
            return;
        }
        if (auto* param = proc.apvts.getParameter (knob == kModeSwitch ? juce::String (ids::mode) : knobId (knob)))
            readout = param->getName (64).toUpperCase() + ": " + param->getCurrentValueAsText().toUpperCase();
    }

    //==========================================================================
    // A square yellow key cap in a black well; the plastic has darkened towards its edges.
    static void drawKey (juce::Graphics& g, juce::Point<float> c, bool down)
    {
        auto r = juce::Rectangle<float> (layout::kKeyHalfW * 2.0f, layout::kKeyHalfH * 2.0f).withCentre (c);
        g.setColour (juce::Colour (0xff040404));
        g.fillRoundedRectangle (r.expanded (2.6f), 2.5f);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawRoundedRectangle (r.expanded (2.6f).translated (0.0f, 0.7f), 2.5f, 0.7f);
        if (! down) softShadow (g, r.expanded (6.0f).translated (2.5f, 7.0f), 0.65f);
        if (down) r = r.reduced (1.5f).translated (0.0f, 1.3f);
        // the cap's sloping sides, then its flat top
        g.setGradientFill (juce::ColourGradient (keySide.brighter (0.15f), r.getX(), r.getY(), keySide.darker (0.45f), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 2.6f);
        const auto topFace = r.reduced (5.2f).translated (-1.0f, -1.6f);
        g.setGradientFill (juce::ColourGradient (keyTop.brighter (down ? 0.0f : 0.25f), topFace.getX(), topFace.getY(), keyTop.darker (down ? 0.20f : 0.07f), topFace.getRight(), topFace.getBottom(), false));
        g.fillRoundedRectangle (topFace, 1.8f);
        {
            juce::ColourGradient aged (juce::Colours::transparentBlack, topFace.getCentreX(), topFace.getCentreY(), juce::Colour (0xffb9791c).withAlpha (0.20f), topFace.getRight() + 8.0f, topFace.getCentreY(), true);
            g.setGradientFill (aged);
            g.fillRoundedRectangle (topFace, 1.8f);
        }
        g.setColour (juce::Colours::white.withAlpha (down ? 0.15f : 0.6f));
        g.drawLine (topFace.getX() + 1.5f, topFace.getY() + 0.8f, topFace.getRight() - 1.5f, topFace.getY() + 0.8f, 0.9f);
        g.drawLine (topFace.getX() + 0.8f, topFace.getY() + 1.5f, topFace.getX() + 0.8f, topFace.getBottom() - 1.5f, 0.7f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawRoundedRectangle (r, 2.6f, 0.8f);
    }

    // A slide switch behind its slot: the black slider with a pale line, left for +/-1 V, right for +/-5 V.
    static void drawRangeSwitch (juce::Graphics& g, juce::Point<float> c, bool right)
    {
        const auto slot = juce::Rectangle<float> (layout::kSwitchHalfW * 2.0f, layout::kSwitchHalfH * 2.0f).withCentre (c);
        g.setColour (juce::Colour (0xff060607));
        g.fillRoundedRectangle (slot, 1.4f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (slot.translated (0.0f, 0.6f), 1.4f, 0.6f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.7f), 0.0f, slot.getY(), juce::Colour (0xff1c1c1f), 0.0f, slot.getBottom(), false));
        g.fillRect (slot.reduced (1.2f));
        const float w = 12.5f;
        const auto slider = juce::Rectangle<float> (right ? slot.getRight() - w - 4.0f : slot.getX() + 4.0f, slot.getY() - 3.2f, w, slot.getHeight() + 6.4f);
        softShadow (g, slider.expanded (5.0f).translated (1.5f, 4.0f), 0.6f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3d), slider.getX(), slider.getY(), juce::Colour (0xff0b0b0c), slider.getRight(), slider.getBottom(), false));
        g.fillRoundedRectangle (slider, 1.6f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (slider, 1.6f, 0.7f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0eee6), 0.0f, slider.getY(), juce::Colour (0xff9d9a91), 0.0f, slider.getBottom(), false));
        g.fillRoundedRectangle (slider.getCentreX() - 1.5f, slider.getY() + 2.2f, 3.0f, slider.getHeight() - 4.4f, 1.0f);
    }

    void drawHostReadings (juce::Graphics& g) const
    {
        static const char* const names[3] = { "A", "B", "C" };
        for (int i = 0; i < 3; ++i)
        {
            const float x = 948.0f + (float) i * 96.0f, y = (float) lowerBottom + 9.0f;
            g.setColour (cn::text);
            g.setFont (uiFont (12.5f * uiScale, Face::bold, 0.08f));
            g.drawText (names[i], juce::Rectangle<float> (x, y, 16.0f, 18.0f), juce::Justification::centredLeft, false);
            g.setColour (cn::lcdBright);
            g.setFont (uiFont (13.0f * uiScale, Face::mono));
            g.drawText ((volts[i] > 0.0005f ? "+" : "") + juce::String (volts[i], 2) + " V", juce::Rectangle<float> (x + 17.0f, y, 80.0f, 18.0f), juce::Justification::centredLeft, false);
        }
    }

    static void drawPlug (juce::Graphics& g, juce::Point<float> c, juce::Colour colour)
    {
        // a moulded plug seen end on: the ribbed grip as rings, the strain relief in the middle
        softShadow (g, circle (c, 19.0f).translated (3.0f, 7.0f), 0.5f);
        softShadow (g, circle (c, 14.0f).translated (0.5f, 1.5f), 0.8f);
        juce::ColourGradient body (colour.brighter (0.45f), c.x - 5.0f, c.y - 7.0f, colour.darker (0.65f), c.x + 9.0f, c.y + 11.0f, true);
        body.addColour (0.5, colour);
        g.setGradientFill (body);
        g.fillEllipse (circle (c, 11.5f));
        for (float rr : { 10.0f, 8.4f, 6.8f })
        {
            g.setColour (juce::Colours::black.withAlpha (0.22f));
            g.drawEllipse (circle (c, rr), 0.9f);
            juce::Path lit; lit.addCentredArc (c.x, c.y, rr - 0.8f, rr - 0.8f, 0.0f, -2.2f, -0.3f, true);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.strokePath (lit, juce::PathStrokeType (0.7f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (circle (c, 11.5f), 0.8f);
        g.setGradientFill (juce::ColourGradient (colour.darker (0.15f), c.x - 2.0f, c.y - 3.0f, colour.darker (0.6f), c.x + 4.0f, c.y + 5.0f, true));
        g.fillEllipse (circle (c, 5.2f));
        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.fillEllipse (c.x - 6.5f, c.y - 8.0f, 4.5f, 2.6f);
    }

    static void drawCable (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, juce::Colour colour, bool endPlug)
    {
        const float dist = a.getDistanceFrom (b);
        const float sag = 26.0f + dist * 0.22f, floor = (float) interfaceBottom - 6.0f;   // a cable does not hang out of the window
        juce::Path path;
        path.startNewSubPath (a);
        path.cubicTo (a.x + (b.x - a.x) * 0.2f, juce::jmin (floor + 14.0f, a.y + sag), a.x + (b.x - a.x) * 0.8f, juce::jmin (floor + 14.0f, b.y + sag), b.x, b.y);
        // the cable hangs in front of the panel: a wide soft shadow well below it, a tighter one near
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.strokePath (path, juce::PathStrokeType (13.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (5.0f, 11.0f));
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.strokePath (path, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (4.0f, 8.5f));
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (3.0f, 6.0f));
        g.setColour (colour.darker (0.45f));
        g.strokePath (path, juce::PathStrokeType (5.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (3.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour.brighter (0.7f).withAlpha (0.6f));
        g.strokePath (path, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (-0.7f, -1.0f));
        drawPlug (g, a, colour);
        if (endPlug) drawPlug (g, b, colour);
    }

    void drawCables (juce::Graphics& g) const
    {
        for (int i = 0; i < patch.count; ++i)
            drawCable (g, pt (layout::jackCentre (patch.cables[i].a)), pt (layout::jackCentre (patch.cables[i].b)), cableColours[patch.cables[i].colour % 5], true);
        if (dragJack >= 0)
        {
            const bool lands = hoverJack >= 0 && hoverJack != dragJack && ! patch.plugged (hoverJack) && sq10::isOutput (hoverJack) != sq10::isOutput (dragJack);
            drawCable (g, pt (layout::jackCentre (dragJack)), lands ? pt (layout::jackCentre (hoverJack)) : dragPos, cableColours[dragColour % 5], true);
        }
    }

    //==========================================================================
    void renderBackground (float scale)
    {
        backgroundScale = scale;
        const int w = layout::kBaseWidth, h = interfaceBottom;
        background = juce::Image (juce::Image::RGB, juce::roundToInt ((float) w * scale), juce::roundToInt ((float) panelHeight * scale), false);
        juce::Graphics g (background);
        g.addTransform (juce::AffineTransform::scale (scale));
        g.fillAll (panelFace);
        g.saveState();
        g.addTransform (juce::AffineTransform::translation (0.0f, (float) kShift));   // the panel, under the bar

        // ---- the sloping face: blue-grey paint on steel, lit from above
        const juce::Rectangle<float> faceArea (0.0f, (float) topBar, (float) w, (float) layout::kFaceHeight);
        const juce::Rectangle<float> lowerArea (0.0f, (float) faceBottom, (float) w, (float) layout::kLowerHeight);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), 0.0f, (float) topBar, juce::Colours::black.withAlpha (0.14f), 0.0f, (float) faceBottom, false));
        g.fillRect (faceArea);
        {
            // a broad, soft reflection of the room: brighter towards the upper left, as in the photo
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.07f), (float) w * 0.25f, (float) topBar + 80.0f, juce::Colours::transparentWhite, (float) w * 0.25f + 640.0f, (float) topBar + 80.0f, true);
            g.setGradientFill (sheen);
            g.fillRect (faceArea);
        }
        // ---- the vertical face under the fold stands in its own shadow
        g.setGradientFill (juce::ColourGradient (lowerFace, 0.0f, (float) faceBottom, lowerFace.darker (0.18f), 0.0f, (float) lowerBottom, false));
        g.fillRect (lowerArea);

        // ---- the paint itself: cloudy, slightly uneven, with a fine grain
        const juce::Rectangle<float> metal (0.0f, (float) topBar, (float) w, (float) (lowerBottom - topBar));
        mottle (g, metal, 101, 0.07f, 46.0f);
        mottle (g, metal, 202, 0.05f, 15.0f);
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (0.5f));
        g.setTiledImageFill (fineGrain(), 0, 0, 1.0f);
        g.fillRect (0, topBar * 2, w * 2, (lowerBottom - topBar) * 2);
        g.restoreState();

        // ---- forty years of use
        {
            juce::Random rng (1978);
            // where fingers have polished the paint around the controls
            for (int k = 0; k <= kNumKnobs; ++k)
            {
                const auto c = k == kNumKnobs ? pt (layout::kMode) : knobCentre (k);
                const float r = knobRadius (k < kNumKnobs ? k : (int) knobClock) * (2.0f + rng.nextFloat() * 0.5f);
                juce::ColourGradient worn (juce::Colours::white.withAlpha (0.022f + 0.018f * rng.nextFloat()), c.x, c.y, juce::Colours::transparentWhite, c.x + r, c.y, true);
                g.setGradientFill (worn);
                g.fillEllipse (circle (c, r));
            }
            // dull smudges
            for (int i = 0; i < 30; ++i)
            {
                const juce::Point<float> c (rng.nextFloat() * (float) w, (float) topBar + rng.nextFloat() * (float) (lowerBottom - topBar));
                const float rx = 18.0f + rng.nextFloat() * 60.0f, ry = 8.0f + rng.nextFloat() * 22.0f;
                const bool dark = rng.nextFloat() < 0.4f;
                juce::ColourGradient smudge ((dark ? juce::Colours::black : juce::Colours::white).withAlpha (0.02f + 0.028f * rng.nextFloat()), c.x, c.y,
                                             juce::Colours::transparentBlack.withAlpha (0.0f), c.x + rx, c.y, true);
                g.saveState();
                g.addTransform (juce::AffineTransform::rotation (rng.nextFloat() * 3.0f, c.x, c.y).scaled (1.0f, ry / rx, c.x, c.y));
                g.setGradientFill (smudge);
                g.fillEllipse (circle (c, rx));
                g.restoreState();
            }
            // hairline scratches, mostly along the way a sleeve or a cable drags
            for (int i = 0; i < 80; ++i)
            {
                const juce::Point<float> a (rng.nextFloat() * (float) w, (float) topBar + rng.nextFloat() * (float) (lowerBottom - topBar));
                const float len = 6.0f + rng.nextFloat() * rng.nextFloat() * 70.0f, ang = (rng.nextFloat() - 0.5f) * (rng.nextFloat() < 0.75f ? 0.7f : 3.0f);
                juce::Path scratch;
                scratch.startNewSubPath (a);
                scratch.quadraticTo (a.x + len * 0.5f * std::cos (ang) + (rng.nextFloat() - 0.5f) * 3.0f, a.y + len * 0.5f * std::sin (ang) + (rng.nextFloat() - 0.5f) * 3.0f,
                                     a.x + len * std::cos (ang), a.y + len * std::sin (ang));
                g.setColour (juce::Colours::white.withAlpha (0.03f + 0.06f * rng.nextFloat()));
                g.strokePath (scratch, juce::PathStrokeType (0.35f + 0.4f * rng.nextFloat()));
            }
            // specks of dust and the pale flecks the photo shows, more of them on the lower face
            for (int i = 0; i < 520; ++i)
            {
                const float y = (float) topBar + (float) (lowerBottom - topBar) * std::pow (rng.nextFloat(), 0.6f);
                g.setColour (juce::Colour (0xffe2e0ea).withAlpha (0.05f + 0.20f * rng.nextFloat() * rng.nextFloat()));
                const float s = 0.4f + rng.nextFloat() * 0.9f;
                g.fillEllipse (rng.nextFloat() * (float) w, y, s, s);
            }
        }

        // ---- the fold between the two faces, the top lip, the edges under the side cheeks
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), 0.0f, (float) faceBottom - 1.0f, juce::Colours::transparentWhite, 0.0f, (float) faceBottom - 5.0f, false));
        g.fillRect (0.0f, (float) faceBottom - 5.0f, (float) w, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.fillRect (0.0f, (float) faceBottom - 0.5f, (float) w, 1.2f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.40f), 0.0f, (float) faceBottom + 0.6f, juce::Colours::transparentBlack, 0.0f, (float) faceBottom + 12.0f, false));
        g.fillRect (0.0f, (float) faceBottom + 0.6f, (float) w, 12.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), 0.0f, (float) lowerBottom, juce::Colours::transparentBlack, 0.0f, (float) lowerBottom - 12.0f, false));
        g.fillRect (0.0f, (float) lowerBottom - 12.0f, (float) w, 12.0f);
        for (int side = 0; side < 2; ++side)
        {
            const float x0 = side == 0 ? 0.0f : (float) w, x1 = side == 0 ? 16.0f : (float) w - 16.0f;
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.62f), x0, 0.0f, juce::Colours::transparentBlack, x1, 0.0f, false));
            g.fillRect (side == 0 ? 0 : w - 16, topBar, 16, lowerBottom - topBar);
        }
        // ---- host interface: Contenu's own strip, not part of the unit
        g.setGradientFill (juce::ColourGradient (cn::background, 0.0f, (float) lowerBottom, juce::Colour (0xff1b1c1e), 0.0f, (float) h, false));
        g.fillRect (0, lowerBottom, w, layout::kInterfaceHeight);
        g.setColour (cn::keyBorder);
        g.fillRect (0, lowerBottom, w, 1);

        drawFaceLegends (g);
        drawLowerFace (g);
        drawInterfaceStrip (g);
        g.restoreState();

        // ---- top bar (Contenu), in editor units: 40 high and 1085 across, as the MS-50's
        g.addTransform (juce::AffineTransform::scale (uiScale));
        {
        const int barW = layout::kEditorWidth, barH = 40;
        const float barBottom = (float) layout::kTopBar / uiScale;
        g.setGradientFill (juce::ColourGradient (cn::panel, 0.0f, 0.0f, cn::background, 0.0f, barBottom, false));
        g.fillRect (0.0f, 0.0f, (float) barW, barBottom);
        g.setColour (cn::keyBorder);
        g.fillRect (0.0f, barBottom - 1.0f, (float) barW, 1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, barBottom, juce::Colours::transparentBlack, 0.0f, barBottom + 7.0f, false));
        g.fillRect (0.0f, barBottom, (float) barW, 7.0f);
        contenu::brand::drawBadge (g, { 14, 0, 136, barH }, sq10Product(), cn::text, 13.5f);
        {
            const auto lcd = lcdArea.toFloat();
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (lcd.translated (0.0f, 1.0f), 7.0f);
            g.setColour (cn::lcdBg);
            g.fillRoundedRectangle (lcd, 7.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), 0.0f, lcd.getY(), juce::Colours::transparentBlack, 0.0f, lcd.getY() + 6.0f, false));
            g.fillRoundedRectangle (lcd, 7.0f);
            g.setColour (cn::keyBorder);
            g.drawRoundedRectangle (lcd, 7.0f, 1.0f);
        }
        {
            // the maker, quiet, next to the menu
            const auto quiet = cn::text.withAlpha (0.38f);
            const float right = (float) (barW - 12 - 28 - 10);
            contenu::brand::drawMark (g, { right - 76.0f, 11.0f, 18.0f, 18.0f }, quiet, quiet);
            g.setColour (quiet);
            g.setFont (uiFont (13.0f, Face::display, 0.02f));
            g.drawText ("contenu", juce::Rectangle<float> (right - 55.0f, 0.0f, 58.0f, (float) barH - 1.0f), juce::Justification::centredLeft);
        }

        }
    }

    static void ticks (juce::Graphics& g, juce::Point<float> c, float outer, float length)
    {
        g.setColour (legend);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = knobAngle ((float) i / 10.0f);
            const juce::Point<float> d (std::sin (a), -std::cos (a));
            g.drawLine ({ c + d * (outer - length), c + d * outer }, 1.25f);
        }
    }

    void drawFaceLegends (juce::Graphics& g) const
    {
        using namespace layout;
        g.setColour (legend);
        // ---- printed lines
        g.fillRect (kDividerX - 1.1f, kDividerTop, 2.2f, kDividerBottom - kDividerTop);
        g.fillRect (kRuleLeft, kRuleY - 1.1f, kRuleRight - kRuleLeft, 2.2f);
        g.fillRect (4.0f, kFoldLineY - 1.3f, (float) kBaseWidth - 8.0f, 2.6f);

        // ---- the keys
        legendText (g, "START/STOP", 90.6f, 76.1f, 9.4f);
        g.setColour (legend); arrow (g, { 82.0f, 85.4f }, { 100.0f, 85.4f }, false, 1.5f, 4.2f);
        legendText (g, "STEP", 92.4f, 192.6f, 9.4f);
        g.setColour (legend); arrow (g, { 84.0f, 202.8f }, { 102.0f, 202.8f }, true, 1.5f, 4.2f);

        // ---- clock generator and sequence mode
        legendText (g, "VOLTAGE CONTROLLED", 229.0f, 63.4f, 8.6f);
        legendText (g, "CLOCK GENERATOR", 229.4f, 71.6f, 8.6f);
        ticks (g, pt (kClock), kClockTickRadius, 4.6f);
        legendText (g, "SLOW", 199.8f, 159.5f, 8.8f);
        legendText (g, "FAST", 257.6f, 160.3f, 8.8f);
        legendText (g, "SEQUENCE MODE", 227.9f, 171.1f, 8.8f);
        for (int m = 0; m < 6; ++m) drawModeGlyph (g, m, pt (kModeGlyph[m]));

        // ---- portamento and duty
        legendText (g, "PORTAMENTO A", 58.1f, 288.8f, 9.0f);
        legendText (g, "PORTAMENTO B", 160.9f, 289.2f, 9.0f);
        legendText (g, "DUTY", 263.4f, 289.8f, 9.0f);
        for (const auto c : { kPortA, kPortB, kDuty }) ticks (g, pt (c), kPortTickRadius, 4.4f);
        legendText (g, "0", 40.0f, 360.1f, 9.4f);   legendText (g, "10", 74.7f, 360.7f, 9.4f);
        legendText (g, "0", 143.3f, 361.0f, 9.4f);  legendText (g, "10", 177.7f, 361.3f, 9.4f);
        drawMark (g, Mark::shortPulse, 243.8f, 361.9f);
        drawMark (g, Mark::longPulse, 283.5f, 361.9f);

        // ---- the channels
        static const char* const channel[3] = { "A", "B", "C" };
        const float channelY[3] = { 113.8f, 217.1f, 346.5f };
        for (int row = 0; row < 3; ++row)
        {
            legendText (g, "CHANNEL", 362.2f, channelY[row], 10.4f);
            legendText (g, channel[row], 362.2f, channelY[row] + 10.8f, 10.4f);
            for (int i = 0; i < sq10::kSteps; ++i)
            {
                const juce::Point<float> c (stepX (i), kRowY[row]);
                ticks (g, c, kSmallTickRadius, 4.1f);
                legendText (g, row == 2 ? juce::String ("0") : juce::String::fromUTF8 ("\xe2\x88\x92" "5"), c.x - 16.5f, c.y + 28.4f, 8.6f);
                legendText (g, "+5", c.x + 18.6f, c.y + 28.4f, 8.6f);
            }
        }
        const float switchY[2] = { 184.4f, 287.4f };
        for (int i = 0; i < 2; ++i)
        {
            legendText (g, juce::String::fromUTF8 ("\xc2\xb1" "1V"), 344.6f, switchY[i], 8.4f);
            legendText (g, juce::String::fromUTF8 ("\xc2\xb1" "5V"), 378.0f, switchY[i], 8.4f);
            drawBrightScrew (g, pt (kSwitchScrews[i]), 3 + i);
        }
        for (int i = 0; i < sq10::kSteps; ++i) legendText (g, juce::String (i + 1), stepX (i) + 0.5f, kNumberY, 10.4f);

        // ---- the jack row
        static const char* const line1[5] = { "CHANNEL A", "CHANNEL B", "CHANNEL C", "MULTIPLE", "RESET" };
        static const char* const line2[5] = { "VOLTAGE OUT", "VOLTAGE OUT", "VOLTAGE OUT", "TRIG OUT", "TRIG IN" };
        const int left[5] = { sq10::jAOut, sq10::jBOut, sq10::jCOut, sq10::jMultiTrig, sq10::jReset };
        for (int i = 0; i < 5; ++i)
        {
            const float x = jackCentre (left[i]).x;
            legendText (g, line1[i], x - 2.0f, 419.6f, 9.4f);
            legendText (g, line2[i], x - 2.0f, 429.0f, 9.4f);
        }
        legendText (g, juce::String::fromUTF8 ("0V\xe2\x88\xbc+5V"), jackCentre (sq10::jCOut).x + 2.0f, 487.0f, 9.0f);
        drawMark (g, Mark::lowPulse, jackCentre (sq10::jMultiTrig).x + 2.0f, 486.6f);
        drawMark (g, Mark::risingEdge, jackCentre (sq10::jReset).x + 2.0f, 486.6f);
        legendText (g, "TRIG OUT", 392.0f, 429.0f, 9.4f);
        drawMark (g, Mark::lowPulse, 397.8f, 486.5f);
        for (int i = 0; i < sq10::kSteps; ++i) legendText (g, juce::String (i + 1), kTrigX0 + kTrigPitch * (float) i, 429.0f, 9.8f);

        int seed = 0;
        for (int j = 0; j < sq10::kNumJacks; ++j)
            if (jackCentre (j).y < kFold) drawJack (g, pt (jackCentre (j)), ++seed);
        for (int i = 0; i < 6; ++i) drawScrew (g, pt (kScrews[i]), 11 + i);
    }

    void drawLowerFace (juce::Graphics& g) const
    {
        using namespace layout;
        g.setColour (legend);
        g.fillRect (kLowerLine1 - 1.1f, kLowerLineTop, 2.2f, kLowerLineBottom - kLowerLineTop);
        g.fillRect (kLowerLine2 - 1.1f, kLowerLineTop, 2.2f, kLowerLineBottom - kLowerLineTop);
        // The vertical face, closed up from 184 to 140 units: the same parts in the same order, the gaps shorter.
        const float f = kFold, labelY = f + 33.0f, underY = f + 89.0f;
        legendText (g, "EXTERNAL CONTROL", 42.0f, f + 18.0f, 11.0f, juce::Justification::left);
        legendText (g, "ANALOG MIXER", 413.0f, f + 18.0f, 11.0f, juce::Justification::left);

        legendText (g, "STEP", 55.1f, labelY, 9.6f);
        legendText (g, "START/STOP", 123.8f, labelY, 9.6f);
        legendText (g, "CLOCK SPEED", 260.8f, labelY, 9.6f);
        g.setColour (legend);
        for (const auto& seg : { juce::Line<float> (192.0f, labelY - 1.4f, 192.0f, labelY + 4.8f), juce::Line<float> (192.0f, labelY - 1.4f, 228.0f, labelY - 1.4f),
                                 juce::Line<float> (293.5f, labelY - 1.4f, 329.5f, labelY - 1.4f), juce::Line<float> (329.5f, labelY - 1.4f, 329.5f, labelY + 4.8f) })
            g.drawLine (seg, 1.1f);
        legendText (g, "IN 1", 434.5f, labelY, 9.6f);
        legendText (g, "IN 2", 501.1f, labelY, 9.6f);
        legendText (g, "OUT", 570.8f, labelY, 9.6f);
        legendText (g, "+", 467.8f, kLowerJackY, 17.0f);
        legendText (g, "=", 535.5f, kLowerJackY, 17.0f);

        drawMark (g, Mark::fallingToGround, 61.0f, underY + 1.0f);
        drawMark (g, Mark::fallingToGround, 129.8f, underY + 1.0f);
        const auto range = juce::String::fromUTF8 ("0V\xe2\x88\xbc+5V");
        legendText (g, "LINEAR IN", 191.9f, underY, 9.2f);                                   legendText (g, range, 191.9f, underY + 10.0f, 9.2f);
        legendText (g, juce::String::fromUTF8 ("\xc3\x97" "2/VOLT"), 260.0f, underY, 9.2f);  legendText (g, range, 260.0f, underY + 10.0f, 9.2f);
        legendText (g, juce::String::fromUTF8 ("\xc3\xb7" "2/VOLT"), 330.8f, underY, 9.2f);  legendText (g, range, 330.8f, underY + 10.0f, 9.2f);

        // where the unit carries its maker's logo: the model, and what it is
        g.setColour (legend.withMultipliedBrightness (0.9f));
        // 56 and 23 editor units, the same on the MS-50
        g.setFont (modelFont (56.0f * uiScale, 0.02f));
        g.drawText ("SQ-10", juce::Rectangle<float> (648.0f, f + 12.0f, 300.0f, 62.0f), juce::Justification::centredLeft, false);
        g.setFont (legendFont (23.0f).withExtraKerningFactor (0.05f));
        g.drawText ("ANALOG SEQUENCER", juce::Rectangle<float> (650.0f, f + 72.0f, 420.0f, 30.0f), juce::Justification::centredLeft, false);

        int seed = 30;
        for (int j = 0; j < sq10::kNumJacks; ++j)
            if (jackCentre (j).y > kFold && jackCentre (j).y < kLowerBottom) drawJack (g, pt (jackCentre (j)), ++seed);
        for (int i = 6; i < 10; ++i) drawScrew (g, pt (kScrews[i]), 11 + i);
    }

    // Host interface: one line of names over one line of what they carry, in type large enough to read at 85%.
    void drawInterfaceStrip (juce::Graphics& g) const
    {
        using namespace layout;
        // in panel units: the type is the MS-50's in editor units
        const float top = (float) lowerBottom, nameY = top + 9.0f, noteY = top + 30.0f;
        const auto name = [&g] (const juce::String& t, float x, float y, float w, juce::Colour c = cn::text)
        {
            g.setColour (c);
            g.setFont (uiFont (12.5f * uiScale, Face::bold, 0.08f));
            g.drawText (t, juce::Rectangle<float> (x, y, w, 18.0f), juce::Justification::centredLeft, false);
        };
        const auto note = [&g] (const juce::String& t, float x, float y, float w)
        {
            g.setColour (cn::text.withAlpha (0.92f));
            g.setFont (uiFont (12.0f * uiScale, Face::sans));
            g.drawText (t, juce::Rectangle<float> (x, y, w, 18.0f), juce::Justification::centredLeft, false);
        };
        name ("HOST INTERFACE", 16.0f, nameY, 150.0f, cn::accent);
        note ("not on the SQ-10", 16.0f, noteY, 150.0f);

        int seed = 70;
        const char* const jackName[2] = { "SIDE-CHAIN L", "SIDE-CHAIN R" };
        const int jack[2] = { sq10::jHost1, sq10::jHost2 };
        for (int i = 0; i < 2; ++i)
        {
            const float x = jackCentre (jack[i]).x;
            drawJack (g, { x, kHostJackY }, ++seed);
            name (jackName[i], x + 27.0f, nameY, 140.0f);
            note ("patch: a voltage in", x + 27.0f, noteY, 140.0f);
        }
        g.setColour (cn::rule);
        g.fillRect (528.0f, top + 11.0f, 1.2f, (float) kInterfaceHeight - 22.0f);

        // what each of the plugin's outputs carries, left and right
        static const char* const bus[3] = { "OUT 1", "OUT 2", "OUT 3" };
        static const char* const carries[3] = { "A  |  MULTI TRIG", "B  |  C", "MIXER  |  GATE" };
        for (int i = 0; i < 3; ++i)
        {
            const float x = 544.0f + (float) i * 128.0f;
            name (bus[i], x, nameY, 124.0f);
            note (carries[i], x, noteY, 124.0f);
        }
        g.setColour (cn::rule);
        g.fillRect (934.0f, top + 11.0f, 1.2f, (float) kInterfaceHeight - 22.0f);
        note ("at the outputs now", 948.0f, noteY, 290.0f);
    }

    Sq10Processor& proc;
    juce::LookAndFeel& menuLook;
    LcdLook lcdLook;
    juce::OwnedArray<juce::ParameterAttachment> knobAttachments;
    float knobValue[kNumKnobs] = {};
    int modePos = 1;
    bool range5[2] = { true, true }, keyDown[2] = { false, false };
    int heldKey = -1;
    juce::Component bar;
    juce::ComboBox presets;
    DeckKey previousKey { DeckKey::previous }, nextKey { DeckKey::next },
            saveKey { DeckKey::plain, "SAVE" }, settingsKey { DeckKey::gear }, menuKey { DeckKey::menu };
    SettingsSheet sheet;
    RearPanel rear;
    DeckKey rearKey { DeckKey::caption, "REAR" };
    int recordSeen = -1;
    bool morphShown = false;
    juce::ParameterAttachment modeAttachment, rangeAAttachment, rangeBAttachment, startStopAttachment, stepAttachment;

    sq10::Patch patch;
    int patchSeen = 0;
    int dragJack = -1, dragFrom = -1, dragColour = 0, hoverJack = -1;
    juce::Point<float> dragPos;
    int dragKnob = -1, hoverKnob = -1;
    float dragStart = 0.0f, lastY = 0.0f, lastX = 0.0f;

    juce::Image background;
    float backgroundScale = 0.0f;
    juce::String readout;
    int lamps = 0, midiSeen = 0, midiGlow = 0, voltTick = 0;
    bool midiLit = false;
    float volts[3] = { 0.0f, 0.0f, 0.0f };
    bool ready = false;
};

//==============================================================================
contenu::brand::Product sq10Product()
{
    return { "SQ-10", "An analog sequencer after a 1978 original, with its voltages as audio",
             juce::String ("Version ") + JucePlugin_VersionString + "  (" + SQ10_COMMIT + ")", contenu::colours::dots::sq10 };
}

Sq10Editor::Sq10Editor (Sq10Processor& p)
    : AudioProcessorEditor (p), processor (p), appWindow (*this, sq10Product())
{
    setLookAndFeel (&brandLook);
    panel = std::make_unique<Panel> (p, brandLook);
    panel->onSave = [this] { promptSavePreset(); };
    panel->onMenu = [this] (juce::Component& target) { showMenu (target); };
    addAndMakeVisible (*panel);

    // Size comes in fixed steps from the menu: host and plugin can disagree on a dragged size, which cuts the picture off.
    setResizable (false, false);
    applyLayout();
    startTimerHz (30);
}

Sq10Editor::~Sq10Editor()
{
    stopTimer();
    panel.reset();
    setLookAndFeel (nullptr);
}

void Sq10Editor::showSettings (bool on) { panel->showSettings (on); }
void Sq10Editor::showRear (bool on) { panel->showRear (on); }

int Sq10Editor::baseHeight() const
{
    return juce::roundToInt ((double) panelHeight * baseWidth / layout::kBaseWidth);
}

void Sq10Editor::applyLayout()
{
    const int w = processor.editorWidth.load();
    setSize (w, juce::roundToInt ((double) w * panelHeight / layout::kBaseWidth));
    resized();
}

void Sq10Editor::promptSavePreset()
{
    auto* box = new juce::AlertWindow ("Save program", "Name for this sequence:", juce::MessageBoxIconType::NoIcon, this);
    box->setLookAndFeel (&brandLook);
    box->addTextEditor ("name", processor.currentUserPreset.isNotEmpty() ? processor.currentUserPreset : juce::String ("My sequence"));
    box->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Sq10Editor> safe (this);
    box->enterModalState (true, juce::ModalCallbackFunction::create ([safe, box] (int result)
    {
        if (result == 1 && safe != nullptr && safe->processor.saveUserPreset (box->getTextEditorContents ("name")))
            safe->panel->refreshPresets();
    }), true);
}

namespace
{
void showLicences (juce::Component* centreAround)
{
    const auto text = juce::String ("SQ-10 uses the following third-party components.\n\n"
                                    "JUCE (audio plugin framework)\n"
                                    "VST is a registered trademark of Steinberg Media Technologies GmbH.\n\n"
                                    "Contenu SQ-10 is an independent instrument, licensed under the GNU Affero General Public License v3.\n"
                                    "Korg and SQ-10 are trademarks of their owner. This plugin is not affiliated with or endorsed by Korg.\n\n"
                                    "------------------------------------------------------------\n")
                      + contenu::brand::fontLicences()
                      + "\n\n------------------------------------------------------------\n"
                        "Passion One (SIL Open Font License 1.1)\n\n"
                      + juce::String::createStringFromData (FontData::PassionOneOFL_txt, FontData::PassionOneOFL_txtSize).trim();
    auto* view = new juce::TextEditor();
    view->setMultiLine (true);
    view->setReadOnly (true);
    view->setScrollbarsShown (true);
    view->setFont (juce::FontOptions (contenu::brand::sans()).withHeight (13.0f));
    view->setColour (juce::TextEditor::backgroundColourId, contenu::colours::editorBg);
    view->setColour (juce::TextEditor::textColourId, contenu::colours::text);
    view->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    view->setText (text, false);
    view->setSize (640, 520);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (view);
    options.dialogTitle = "Third-party licences";
    options.dialogBackgroundColour = contenu::colours::editorBg;
    options.componentToCentreAround = centreAround;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

// "How this was made": a page of background, opened from the About box.
class StoryPanel : public juce::Component
{
public:
    StoryPanel() { setSize (600, 600); }

    void paint (juce::Graphics& g) override
    {
        using namespace contenu;
        g.fillAll (colours::ink);
        auto area = getLocalBounds().toFloat().reduced (36.0f, 30.0f);
        brand::drawMark (g, area.removeFromTop (34.0f).withWidth (34.0f), colours::paper, colours::dots::sq10);
        area.removeFromTop (14.0f);
        g.setColour (colours::paper);
        g.setFont (uiFont (15.0f, Face::display, 0.24f));
        g.drawText ("HOW SQ-10 WAS MADE", area.removeFromTop (22.0f), juce::Justification::left);
        area.removeFromTop (12.0f);

        struct Part { const char* heading; const char* body; };
        static const Part parts[] = {
            { "", "SQ-10 was not tuned by ear against recordings. It was built from the instrument's own papers: the circuit "
                  "diagram and the function tests of the service manual, and the owner's manual. The unit has no processor, so "
                  "there is no firmware to read: the counter, its gates and the clock are followed part by part." },
            { "THE SEQUENCER", "The four-bit counter, its two decoders, the row flip-flop and the stop logic work as the CMOS chips "
                               "on the board do, so the six modes, the reset input and a trigger output patched to it behave as on "
                               "the unit. The clock is the exponential converter and its timing capacitor, in volts." },
            { "THE VOLTAGES", "Every jack carries volts. Each output of the plugin is a cable with two wires, left and right, 4 V for "
                              "full scale: A + Trig, B + C, Mixer + Gate. Another channel's side-chain input takes them as pitch and "
                              "trigger. Two voltages from the host arrive at the two side-chain jacks under the panel, to be "
                              "patched where the cables go." },
            { "THE ADDITIONS", "What the unit never had sits behind it, on the rear panel and in the settings, and does nothing until "
                               "asked: scales, rows of their own length, swing, ratchets and chance per step, sixteen patterns, "
                               "snapshots to morph between, MIDI keys that transpose, jump or record, MIDI out and MIDI clips." },
            { "THE CHECK", "The service manual's function tests run with every build, with the clock's range, the trigger levels "
                           "and the sequence of every mode, at four sample rates. What the papers leave open is written down as "
                           "an estimate, not hidden." },
        };
        for (const auto& part : parts)
        {
            if (part.heading[0] != 0)
            {
                g.setColour (colours::dots::sq10);
                g.setFont (uiFont (9.5f, Face::bold, 0.18f));
                g.drawText (part.heading, area.removeFromTop (16.0f), juce::Justification::left);
                area.removeFromTop (3.0f);
            }
            juce::AttributedString text;
            text.setLineSpacing (4.5f);
            text.append (part.body, uiFont (13.0f, Face::sans), part.heading[0] != 0 ? colours::inkMuted.brighter (0.25f) : colours::paper);
            juce::TextLayout layout;
            layout.createLayout (text, area.getWidth());
            layout.draw (g, area.withHeight (layout.getHeight()));
            area.removeFromTop (layout.getHeight() + 13.0f);
        }
        g.setColour (colours::inkMuted);
        g.setFont (uiFont (11.0f, Face::sans));
        g.drawText ("Made by Contenu, working with Claude. Not affiliated with or endorsed by Korg.", area.removeFromBottom (16.0f), juce::Justification::left);
    }
};

void showStory (juce::Component* centreAround)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new StoryPanel());
    options.dialogTitle = "How SQ-10 was made";
    options.dialogBackgroundColour = contenu::colours::ink;
    options.componentToCentreAround = centreAround;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

// Help for what the unit never had: the rear panel, MIDI keys and the outputs. Kept short; the README has the same.
void showHelp (juce::Component* centreAround)
{
    static const char* const text =
        "REAR PANEL  (the REAR key in the bar; nothing on it is on the SQ-10, and all of it starts off or neutral)\n"
        "  Drag a value up or down or use the wheel; double-click gives its default. The LCD names what you point at.\n"
        "\n  STEP EDIT, per column:  RATCHET 1-4 triggers in the step (click cycles).  CHANCE that the step's trigger and C sound.\n"
        "     GATE: the step's own length; DUTY follows the knob.  SLIDE: glide into the step (at least 60 ms).\n"
        "  ROWS:  LENGTH and DIVIDE give rows A, B, C their own length and speed in the 12-step modes.  SWING lengthens the\n"
        "     first step of each pair.  MUTATE moves notes of row A by a scale step each time the sequence comes round.\n"
        "  SCALE, KEY, ON:  A and B snap to the scale; pointing at a knob shows its note (0 V = C3).\n"
        "  PATTERNS:  16 sets of knobs and step data. A pad changes pattern at the end of the pass (at once when stopped);\n"
        "     shift-click copies this pattern into a pad.  CHAIN plays 1 to N in turn.  DRAG MIDI CLIP drags the pattern\n"
        "     to a track; IMPORT CLIP (or drop a .mid on the plugin) puts a clip's notes on A and its velocities on C.\n"
        "  ROW TOOLS:  rotate, reverse, invert, dice (in the scale), clear; TO A/B/C copies a row (shift: a fifth up).\n"
        "  SNAPSHOTS:  STORE A and B, then MORPH ON: the 36 knobs follow MORPH from A to B (automatable).\n"
        "\nMIDI KEYS  (settings, cog)\n"
        "  Press STEP: a note is the STEP key.  Transpose: the last key moves A (and B with TRANSPOSE B TOO); C3 is no change.\n"
        "  Transpose, play while held: the first key starts at step 1, letting go stops.  Jump to step: C3-B3 steps 1-12,\n"
        "  C4-B4 row B in the 24-step modes.  Step record: each note fills the next step of A (then B), velocity to C;\n"
        "  the sustain pedal skips a step.  C1-D#2 pick patterns when that setting is on.\n"
        "\nOUT  (settings)\n"
        "  MIDI notes out: a note per trigger; with pitch bend (channel 2, 48 semitones) the glide and fine tuning follow.\n"
        "  B and C as MIDI CC.  Pitch law Hz/V for Hz/V inputs (0 V at 1 V/oct gives 1 V).  10 V full scale for a\n"
        "  DC-coupled interface.  Velocity + Wheel (Out 4, switch it on in the host): both as 0 to +5 V.\n"
        "\nPLAYING A SYNTH  (each output is a two-wire patch cord: one voltage left, one right)\n"
        "  A + Trig (Out 1): row A pitch | trigger, +5 V at rest, ground while the note sounds.  To MS-50 side-chain 1.\n"
        "  B + C (Out 2): row B | row C.  To MS-50 side-chain 2 (EXT B, EXT C).  Tick it in the host's Activate Outputs.\n"
        "  Mixer + Gate (Out 3): the sum of MIX IN 1 and 2 | gate, 0 V at rest, +5 V while the note sounds.  For other synths;\n"
        "     the MS-50 wants the trigger of Out 1.\n"
        "  Velocity + Wheel (Out 4, off): velocity of the last MIDI note in | mod wheel, 0 to +5 V. The sequence doesn't use it.\n"
        "  These are voltages, not sound: route the SQ-10 channels to No Bus, faders at 0 dB. A level change is a pitch change.\n"
        "  On the MS-50: side-chain on, source \"SQ-10 A + Trig\" (and \"SQ-10 B + C\" for side-chain 2), then\n"
        "  \"Patch for SQ-10\" in its menu: pitch, trigger, B to the filter, C to the amplifier.\n"
        "  The jacks SIDE-CHAIN L and R under the panel are inputs: two voltages from another track into the SQ-10.\n"
        "  You don't need them to play a synth.\n"
        "\nThe owner's manual (menu) has all of this with pictures.";
    auto* view = new juce::TextEditor();
    view->setMultiLine (true);
    view->setReadOnly (true);
    view->setScrollbarsShown (true);
    view->setFont (juce::FontOptions (contenu::brand::mono()).withHeight (12.5f));
    view->setColour (juce::TextEditor::backgroundColourId, contenu::colours::editorBg);
    view->setColour (juce::TextEditor::textColourId, contenu::colours::text);
    view->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    view->setText (text, false);
    view->setSize (900, 560);
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (view);
    options.dialogTitle = "SQ-10: rear panel, MIDI and playing a synth";
    options.dialogBackgroundColour = contenu::colours::editorBg;
    options.componentToCentreAround = centreAround;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

// The owner's manual (PDF): a copy next to the plugin or in the repository's docs, else the one built in.
juce::File findManual()
{
    const juce::String name ("SQ-10-Manual.pdf");
    auto folder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    for (int level = 0; level < 6 && folder.isDirectory(); ++level)
    {
        for (const auto& candidate : { folder.getChildFile (name), folder.getChildFile ("docs").getChildFile (name) })
            if (candidate.existsAsFile()) return candidate;
        if (folder.isRoot()) break;
        folder = folder.getParentDirectory();
    }
    // No copy beside the plugin: write out the one that is built in.
    const auto file = Sq10Processor::dataFolder().getChildFile (name);
    if (file.getSize() != (juce::int64) ManualData::SQ10Manual_pdfSize)
    {
        file.getParentDirectory().createDirectory();
        file.replaceWithData (ManualData::SQ10Manual_pdf, (size_t) ManualData::SQ10Manual_pdfSize);
    }
    return file;
}
} // namespace

std::unique_ptr<juce::Component> createSq10StoryPanel() { return std::make_unique<StoryPanel>(); }

Sq10Editor::DarkTheme::DarkTheme() { contenu::colours::applyTheme (true); }

bool Sq10Editor::sizeFits (int percent) const
{
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        return baseWidth * percent / 100 <= display->userArea.getWidth()
            && baseHeight() * percent / 100 <= display->userArea.getHeight();
    return true;
}

// The menu, top right: programs, cables, size, audio settings (app only), manual, About. Nothing that has a key.
void Sq10Editor::showMenu (juce::Component& target)
{
    juce::Component::SafePointer<Sq10Editor> safe (this);
    auto& p = processor;

    juce::PopupMenu size;
    size.setLookAndFeel (&brandLook);
    for (int percent : sizeSteps)
        size.addItem (juce::String (percent) + "%", sizeFits (percent), std::abs (getWidth() - baseWidth * percent / 100) < 4,
                      [safe, percent] { if (safe != nullptr) { safe->processor.editorWidth.store (baseWidth * percent / 100); safe->applyLayout(); } });

    juce::PopupMenu menu;
    menu.setLookAndFeel (&brandLook);
    menu.addItem (p.currentUserPreset.isNotEmpty() ? "Delete program \"" + p.currentUserPreset + "\"..." : juce::String ("Delete program..."),
                  p.currentUserPreset.isNotEmpty(), false, [safe]
    {
        if (safe == nullptr) return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete program",
            "\"" + safe->processor.currentUserPreset + "\" is deleted. This cannot be undone.", "Delete", "Cancel", safe.getComponent(),
            juce::ModalCallbackFunction::create ([safe] (int ok)
            {
                if (ok != 0 && safe != nullptr)
                {
                    safe->processor.deleteUserPreset (safe->processor.currentUserPreset);
                    safe->panel->refreshPresets();
                }
            }));
    });
    menu.addItem ("Open programs folder", [] { Sq10Processor::userPresetFolder().createDirectory(); Sq10Processor::userPresetFolder().revealToUser(); });
    menu.addSeparator();
    menu.addItem (p.undoName().isNotEmpty() ? p.undoName() : juce::String ("Undo"), p.undoName().isNotEmpty(), false, [safe] { if (safe != nullptr) safe->processor.undo(); });
    menu.addItem ("Remove all cables", p.getPatch().count > 0, false, [safe] { if (safe != nullptr) safe->processor.setPatch (sq10::Patch()); });
    menu.addItem ("All voltage controls to zero", [safe] { if (safe != nullptr) safe->zeroSteps(); });
    menu.addSeparator();
    menu.addItem ("Export MIDI clip...", [safe] { if (safe != nullptr) safe->exportClip(); });
    menu.addItem ("Import MIDI clip...", [safe] { if (safe != nullptr) safe->importClip(); });
    menu.addSeparator();
    menu.addSubMenu ("Size", size);
    menu.addSeparator();
    contenu::standalone::addMenuItems (menu, sq10Product(), this);   // the standalone app only
    menu.addSeparator();
    menu.addItem ("Owner's manual", [safe]
    {
        if (const auto manual = findManual(); manual.existsAsFile()) manual.startAsProcess();
        else if (safe != nullptr)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Owner's manual",
                                                    "The owner's manual could not be written to the data folder.", "OK", safe.getComponent());
    });
    menu.addItem ("Help: rear panel, MIDI, playing a synth", [safe] { if (safe != nullptr) showHelp (safe.getComponent()); });
    menu.addItem ("About SQ-10", [safe]
    {
        if (safe == nullptr) return;
        contenu::brand::showAbout (sq10Product(), safe.getComponent(), [safe] { showLicences (safe.getComponent()); }, [safe] { showStory (safe.getComponent()); });
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void Sq10Editor::resized()
{
    if (panel == nullptr) return;
    const float scale = (float) getWidth() / (float) layout::kBaseWidth;   // the panel counts in its own units, 1240 across
    panel->setTransform (juce::AffineTransform::scale (scale));
    panel->setBounds (0, 0, layout::kBaseWidth, panelHeight);
    processor.editorWidth.store (getWidth());
}

void Sq10Editor::timerCallback() { panel->tick(); }

// Every voltage control to 0 V: A and B to the middle, C fully left. One undo step.
void Sq10Editor::zeroSteps()
{
    float k[Sq10Processor::kKnobs];
    for (int i = 0; i < Sq10Processor::kKnobs; ++i) k[i] = i < 24 ? 0.5f : 0.0f;
    processor.setKnobs (k);
}

void Sq10Editor::exportClip()
{
    const auto clip = processor.writeMidiClip();
    if (! clip.existsAsFile()) return;
    chooser = std::make_unique<juce::FileChooser> ("Export the pattern as a MIDI clip", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (clip.getFileName()), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [clip] (const juce::FileChooser& fc)
    {
        if (fc.getResult() != juce::File()) clip.copyFileTo (fc.getResult().withFileExtension ("mid"));
    });
}

void Sq10Editor::importClip()
{
    chooser = std::make_unique<juce::FileChooser> ("Import a MIDI clip", juce::File(), "*.mid;*.midi");
    juce::Component::SafePointer<Sq10Editor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult().existsAsFile()) safe->processor.readMidiClip (fc.getResult());
    });
}

bool Sq10Editor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && (files[0].endsWithIgnoreCase (".mid") || files[0].endsWithIgnoreCase (".midi"));
}

void Sq10Editor::filesDropped (const juce::StringArray& files, int, int)
{
    if (isInterestedInFileDrag (files)) processor.readMidiClip (juce::File (files[0]));
}
