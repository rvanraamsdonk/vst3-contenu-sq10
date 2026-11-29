// Where everything sits on the front panel, in editor units (1240 across the panel).
// The positions were measured in the front photo of a unit (a third-party picture, not in the repository) and
// converted by tools/analysis/panel_measure.py, which takes out the photo's perspective: the sloping
// face is narrower towards the top and foreshortened. The lower face is seen square on.
#pragma once

#include "../core/Sq10Engine.h"

namespace layout
{
inline constexpr int kBaseWidth = 1240;
// The panel is drawn on the MS-50's scale: 1240 units are its 570 mm, so the SQ-10's 499 mm come to 1085.
// The editor counts in those units (the same as the MS-50's); the panel's own 1240 units are 8/7 of one.
inline constexpr int kEditorWidth = 1085;
inline constexpr float kUi = 8.0f / 7.0f;      // panel units per editor unit: the bar, the strip and the type
inline constexpr int kTopBar = 46;              // the Contenu bar, 40 editor units, above the panel
inline constexpr int kBarHeight = 40;           // where the face starts in the panel's units (the bar is above it)
inline constexpr int kFaceHeight = 470;        // the sloping face
inline constexpr int kLowerHeight = 140;       // the vertical face under the fold, closed up (0.3.0: was 184, as measured)
inline constexpr int kInterfaceHeight = 66;    // host interface (not on the SQ-10): 58 editor units, as on the MS-50
inline constexpr float kFold = (float) (kBarHeight + kFaceHeight);
inline constexpr float kLowerBottom = kFold + (float) kLowerHeight;

struct Point { float x, y; };

// ---- The 36 voltage controls: 12 columns, three rows
inline constexpr float kStepX0 = 434.0f, kStepPitch = 67.95f;
inline constexpr float kRowY[3] = { 146.8f, 249.1f, 352.8f };
inline constexpr float kNumberY = 61.0f, kStepLedY = 82.5f;
inline constexpr float stepX (int i) { return kStepX0 + kStepPitch * (float) i; }

inline constexpr float kSmallKnobRadius = 22.3f, kSmallTickRadius = 27.2f, kPortTickRadius = 29.5f;
inline constexpr float kClockKnobRadius = 31.1f, kClockTickRadius = 37.1f, kModeKnobRadius = 33.1f;
inline constexpr float kJackRadius = 18.85f;   // the MS-50's jack (16.5 editor units): the same part

inline constexpr Point kClock { 228.7f, 119.1f }, kMode { 230.4f, 232.2f };
inline constexpr Point kPortA { 58.2f, 330.9f }, kPortB { 160.9f, 331.4f }, kDuty { 263.7f, 332.2f };
inline constexpr Point kClockLed { 295.3f, 119.9f }, kLedA { 363.8f, 139.1f }, kLedB { 363.7f, 241.8f };

// The two keys (cap centre, half size) and the range switches (slot centre, half size)
inline constexpr Point kStartStopKey { 93.7f, 115.6f }, kStepKey { 92.6f, 231.6f };
inline constexpr float kKeyHalfW = 24.5f, kKeyHalfH = 25.7f;
inline constexpr Point kRangeA { 364.0f, 165.6f }, kRangeB { 364.0f, 268.3f };
inline constexpr float kSwitchHalfW = 18.5f, kSwitchHalfH = 9.1f;

// Sequence mode: six positions, 30 degrees apart; where the panel prints each drawing
inline constexpr float kModeAngle[6] = { -75.0f, -45.0f, -15.0f, 15.0f, 45.0f, 75.0f };
inline constexpr Point kModeGlyph[6] = { { 177.1f, 221.3f }, { 184.6f, 203.8f }, { 205.7f, 189.5f }, { 247.3f, 189.9f }, { 270.9f, 204.4f }, { 278.0f, 221.3f } };

// ---- Jacks
inline constexpr float kJackRowY = 459.0f, kLowerJackY = kFold + 62.0f, kHostJackY = kLowerBottom + 33.0f;
inline constexpr float kTrigX0 = 437.7f, kTrigPitch = 68.05f;

inline Point jackCentre (int jack)
{
    using namespace sq10;
    if (jack >= jTrig1 && jack < jTrig1 + kSteps) return { kTrigX0 + kTrigPitch * (float) (jack - jTrig1), kJackRowY };
    switch (jack)
    {
        case jAOut:       return { 55.4f, kJackRowY };
        case jBOut:       return { 124.5f, kJackRowY };
        case jCOut:       return { 193.6f, kJackRowY };
        case jMultiTrig:  return { 262.8f, kJackRowY };
        case jReset:      return { 331.9f, kJackRowY };
        case jStep:       return { 55.1f, kLowerJackY };
        case jStartStop:  return { 123.8f, kLowerJackY };
        case jLinear:     return { 191.9f, kLowerJackY };
        case jX2:         return { 260.0f, kLowerJackY };
        case jDiv2:       return { 330.8f, kLowerJackY };
        case jMixIn1:     return { 434.5f, kLowerJackY };
        case jMixIn2:     return { 501.1f, kLowerJackY };
        case jMixOut:     return { 570.8f, kLowerJackY };
        case jHost1:      return { 196.0f, kHostJackY };
        case jHost2:      return { 372.0f, kHostJackY };
        default:          return { 0.0f, 0.0f };
    }
}

// ---- Screws: black cross-heads in the face, two bright ones under the range switches
inline constexpr Point kScrews[] = { { 13.6f, 89.9f }, { 48.2f, 117.1f }, { 48.3f, 232.4f }, { 1224.5f, 89.9f }, { 12.5f, 455.9f }, { 1227.6f, 456.4f },
                                     { 63.5f, kLowerBottom - 13.0f }, { 434.5f, kLowerBottom - 14.0f }, { 801.4f, kLowerBottom - 14.0f }, { 1173.4f, kLowerBottom - 12.0f } };
inline constexpr Point kSwitchScrews[] = { { 363.0f, 191.7f }, { 362.7f, 294.0f } };

// ---- Printed lines
inline constexpr float kDividerX = 321.0f, kDividerTop = 46.2f, kDividerBottom = 402.1f;
inline constexpr float kRuleY = 278.5f, kRuleLeft = 8.0f, kRuleRight = 316.4f;
inline constexpr float kFoldLineY = 501.6f;
inline constexpr float kLowerLine1 = 376.6f, kLowerLine2 = 615.9f, kLowerLineTop = kFold + 10.0f, kLowerLineBottom = kLowerBottom - 8.0f;
} // namespace layout
