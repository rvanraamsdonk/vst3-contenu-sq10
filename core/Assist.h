// What the SQ-10 never had: scales, row tools, mutation. Plain C++, no framework. The engine and the
// plugin share it; everything here works on knob positions (0..1) or on volts at 1 V per octave.
#pragma once

#include <cmath>
#include <cstdint>

namespace sq10
{
constexpr int kNumScales = 13;   // 0: off

struct Scale { const char* name; std::uint16_t mask; };   // bit n: n semitones above the key is in the scale

inline const Scale& scale (int i)
{
    static const Scale scales[kNumScales] = {
        { "Off", 0 },
        { "Chromatic", 0xfff },
        { "Major", 0b101010110101 },
        { "Minor", 0b010110101101 },
        { "Dorian", 0b011010101101 },
        { "Phrygian", 0b010110101011 },
        { "Lydian", 0b101011010101 },
        { "Mixolydian", 0b011010110101 },
        { "Harmonic minor", 0b100110101101 },
        { "Major pentatonic", 0b001010010101 },
        { "Minor pentatonic", 0b010010101001 },
        { "Blues", 0b010011101001 },
        { "Whole tone", 0b010101010101 },
    };
    return scales[i < 0 || i >= kNumScales ? 0 : i];
}

inline const char* noteName (int pitchClass)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((pitchClass % 12) + 12) % 12];
}

// The scale's notes as pitch classes above C.
inline std::uint16_t scaleMask (int scaleIndex, int key)
{
    const unsigned m = scale (scaleIndex).mask, k = (unsigned) (((key % 12) + 12) % 12);
    return (std::uint16_t) (((m << k) | (m >> (12 - k))) & 0xfff);
}

inline bool inScale (std::uint16_t mask, int semitone) { return (mask >> (((semitone % 12) + 12) % 12)) & 1u; }

// The nearest note of the scale, in semitones from 0 V (C); a tie goes down.
inline int nearestInScale (std::uint16_t mask, double semis)
{
    if (mask == 0) return (int) std::lround (semis);
    const int lo = (int) std::floor (semis) - 6;
    int best = lo;
    double bestDistance = 1e9;
    for (int n = lo; n <= lo + 13; ++n)
        if (inScale (mask, n) && std::fabs (semis - n) < bestDistance - 1e-9) { best = n; bestDistance = std::fabs (semis - n); }
    return best;
}

inline double quantiseVolts (double v, std::uint16_t mask) { return mask == 0 ? v : nearestInScale (mask, v * 12.0) / 12.0; }

// Step a note a number of scale degrees up or down.
inline int scaleStep (std::uint16_t mask, int semitone, int degrees)
{
    if (mask == 0) mask = 0xfff;
    const int dir = degrees < 0 ? -1 : 1;
    for (int n = degrees * dir; n > 0; --n)
        do semitone += dir; while (! inScale (mask, semitone));
    return semitone;
}

// ---- Knob positions and volts. A and B: -5..+5 V (or the +/-1 V range); C: 0..+5 V.
constexpr double kRange1 = (301e3 * 75e3 / (301e3 + 75e3)) / 301e3;   // R173 across R165, as in the engine
inline double voltsForKnob (int row, float v, bool range5 = true) { return row == 2 ? 5.0 * v : (2.0 * v - 1.0) * 5.0 * (range5 ? 1.0 : kRange1); }
inline float knobForRowVolts (int row, double volts, bool range5 = true)
{
    const double k = row == 2 ? volts / 5.0 : 0.5 + volts / (10.0 * (range5 ? 1.0 : kRange1));
    return (float) (k < 0.0 ? 0.0 : k > 1.0 ? 1.0 : k);
}

// ---- Row tools: one row of twelve knob positions
enum RowTool { rotateLeft, rotateRight, reverse, invert, randomise, clear, kNumRowTools };
inline const char* rowToolName (int t)
{
    static const char* names[kNumRowTools] = { "Rotate left", "Rotate right", "Reverse", "Invert", "Randomise", "Clear" };
    return names[t];
}

struct Random
{
    std::uint32_t s = 0x9e3779b9u;
    std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uniform() { return (next() >> 8) * (1.0 / 16777216.0); }
    int below (int n) { return (int) (uniform() * n); }
};

// mask: the scale for A and B (0: any voltage). Randomise keeps A and B within an octave either side of 0 V.
inline void applyRowTool (int tool, int row, float* k, int n, std::uint16_t mask, Random& rng)
{
    const float centre = row == 2 ? 0.0f : 0.5f;
    switch (tool)
    {
        case rotateLeft:  { const float f = k[0]; for (int i = 0; i + 1 < n; ++i) k[i] = k[i + 1]; k[n - 1] = f; break; }
        case rotateRight: { const float l = k[n - 1]; for (int i = n - 1; i > 0; --i) k[i] = k[i - 1]; k[0] = l; break; }
        case reverse:     for (int i = 0; i < n / 2; ++i) { const float t = k[i]; k[i] = k[n - 1 - i]; k[n - 1 - i] = t; } break;
        case invert:      for (int i = 0; i < n; ++i) k[i] = 1.0f - k[i]; break;
        case clear:       for (int i = 0; i < n; ++i) k[i] = centre; break;
        case randomise:
            for (int i = 0; i < n; ++i)
            {
                if (row == 2) { k[i] = (float) rng.uniform(); continue; }
                const int note = mask != 0 ? nearestInScale (mask, rng.below (25) - 12) : rng.below (25) - 12;
                k[i] = knobForRowVolts (row, note / 12.0);
            }
            break;
        default: break;
    }
}

// Mutation, once per pass: each step of A moves one note of the scale up or down with the given chance.
// Returns how many steps moved.
inline int mutateRow (float* k, int n, std::uint16_t mask, double chance, Random& rng, bool range5 = true)
{
    int moved = 0;
    for (int i = 0; i < n; ++i)
    {
        if (rng.uniform() >= chance) continue;
        const int note = nearestInScale (mask, voltsForKnob (0, k[i], range5) * 12.0);
        const int next = scaleStep (mask, note, rng.below (2) == 0 ? -1 : 1);
        if (std::abs (next) > 24) continue;   // stay within two octaves of 0 V
        k[i] = knobForRowVolts (0, next / 12.0, range5);
        ++moved;
    }
    return moved;
}
} // namespace sq10
