// Factory programs. The SQ-10 has no memory; the owner's manual gives two set-ups (section 6), which
// fix the mode and the cables and leave the notes to the player. The notes here are Contenu's.
#pragma once

#include "Sq10Engine.h"

#include <vector>

namespace sq10
{
struct Preset
{
    const char* name = "";
    const char* group = "";     // heading in the preset list
    const char* source = "";    // manual page, or "Contenu"
    Params params;              // with pattern 1's knobs and step data
    Patch patch;
    std::vector<Params> more;   // patterns 2, 3...: their knobs and step data (the rest copy pattern 1)
    float mutate = 0.0f;        // the rear panel's MUTATE
    int chain = 0;              // CHAIN: 0 off, 1..4 patterns 1-2, 1-4, 1-8, 1-16
};

// Knob position for a voltage on the +/-5 V range, and for a note in semitones at 1 V per octave.
inline float knobForVolts (double v) { return (float) clampd (0.5 + v / 10.0, 0.0, 1.0); }
inline float knobForSemitone (int s) { return knobForVolts (s / 12.0); }

const std::vector<Preset>& factoryPresets();

} // namespace sq10
