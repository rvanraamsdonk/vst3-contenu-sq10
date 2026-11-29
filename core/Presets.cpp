#include "Presets.h"

#include <cmath>
#include <initializer_list>

namespace sq10
{
static Preset blank()
{
    Preset p;
    p.name = "Blank panel"; p.group = "Contenu"; p.source = "Contenu";
    return p;
}

// Owner's manual p. 3: "For repeated automatic playing of 12 notes (using the MS-10 synthesizer)".
// As printed: continuous mode; A to the VCO, B to the filter, the multiple trigger to the envelope,
// channel C into CLOCK SPEED /2/VOLT for the length of each note. The chart draws no note values.
static Preset twelveNotes()
{
    Preset p;
    p.name = "12 notes"; p.group = "Owner's manual"; p.source = "Owner's manual p. 3 (notes: Contenu)";
    p.params.mode = mCont12;
    const int notes[kSteps] = { 0, 7, 12, 7, 3, 7, 10, 7, 5, 8, 12, 15 };
    const float filter[kSteps] = { .8f, .5f, .6f, .5f, .7f, .5f, .6f, .5f, .75f, .5f, .6f, .9f };
    for (int i = 0; i < kSteps; ++i)
    {
        p.params.a[i] = knobForSemitone (notes[i]);
        p.params.b[i] = filter[i];
        p.params.c[i] = 0.0f;
    }
    p.params.c[3] = 0.2f; p.params.c[7] = 0.2f; p.params.c[11] = 0.4f;   // 1 V and 2 V: these steps last twice and four times as long
    p.params.clock = 0.62f; p.params.duty = 0.45f; p.params.portA = 0.15f;
    p.patch.add (jCOut, jDiv2, 0);
    return p;
}

// Owner's manual p. 4: "For a 24 note sequence in which the tone color changes when a new note is
// played on the keyboard". As printed: stepped 24-step mode, the keyboard's trigger into STEP, A OUT
// to the filter. Here the first side-chain channel stands for the keyboard's trigger.
static Preset twentyFourSteps()
{
    Preset p;
    p.name = "24 steps from the keyboard"; p.group = "Owner's manual"; p.source = "Owner's manual p. 4 (values: Contenu)";
    p.params.mode = mStep24;
    for (int i = 0; i < kSteps; ++i)
    {
        p.params.a[i] = knobForVolts (-2.0 + 4.0 * i / 11.0);
        p.params.b[i] = knobForVolts (2.0 - 4.0 * i / 11.0);
    }
    p.params.portA = 0.2f;
    p.patch.add (jHost1, jStep, 1);
    return p;
}

// Eight steps: the trigger of step 8 into RESET, which acts as that step ends (function test 19).
static Preset eightSteps()
{
    Preset p;
    p.name = "8 steps"; p.group = "Contenu"; p.source = "Contenu";
    p.params.mode = mCont12;
    const int notes[kSteps] = { 0, 0, 12, 0, 3, 0, 10, 12, 0, 0, 0, 0 };
    for (int i = 0; i < kSteps; ++i) { p.params.a[i] = knobForSemitone (notes[i]); p.params.c[i] = i % 4 == 0 ? 1.0f : 0.3f; }
    p.params.clock = 0.67f; p.params.duty = 0.35f;
    p.patch.add (jTrig1 + 7, jReset, 2);
    return p;
}

// ---- Contenu's own sequences. Notes are semitones above 0 V on channel A (and B where it plays);
// "level" rows are knob positions, 0 to 1. Every cable is one the panel offers.
struct Seq
{
    const char* name; const char* group; int mode; float clock, duty, portA, portB;
    int a[kSteps];
    float c[kSteps];
};

static Preset make (const Seq& q)
{
    Preset p;
    p.name = q.name; p.group = q.group; p.source = "Contenu";
    p.params.mode = q.mode; p.params.clock = q.clock; p.params.duty = q.duty; p.params.portA = q.portA; p.params.portB = q.portB;
    p.params.scale = 1;
    for (int i = 0; i < kSteps; ++i) { p.params.a[i] = knobForSemitone (q.a[i]); p.params.c[i] = q.c[i]; }
    return p;
}
static void levelsB (Preset& p, std::initializer_list<float> v) { int i = 0; for (float x : v) if (i < kSteps) p.params.b[i++] = x; }
static void notesB (Preset& p, std::initializer_list<int> v) { int i = 0; for (int x : v) if (i < kSteps) p.params.b[i++] = knobForSemitone (x); }

static void addContenu (std::vector<Preset>& all)
{
    const char* bass = "Bass lines"; const char* melody = "Melodies"; const char* rhythm = "Rhythm and time"; const char* mod = "Modulation";

    // ---- bass lines: A is the pitch, B opens the filter, C is an accent
    {
        auto p = make ({ "Octave bass", bass, mCont12, 0.65f, 0.40f, 0.0f, 0.0f, { -12, -12, 0, -12, -12, 0, -12, -2, 0, 0, 0, 0 }, { 1, 0, .5f, 0, 1, 0, .5f, .8f } });
        levelsB (p, { .75f, .5f, .62f, .5f, .75f, .5f, .62f, .7f });
        p.patch.add (jTrig1 + 7, jReset, 2);
        all.push_back (p);
    }
    {
        auto p = make ({ "Sliding line", bass, mCont12, 0.66f, 0.72f, 0.42f, 0.30f, { -12, 0, -12, -9, -12, 3, -12, -5, -12, 0, -2, -14 }, { .9f, .2f, .5f, .2f, .9f, .6f, .3f, .2f, .9f, .2f, .6f, 1 } });
        levelsB (p, { .55f, .78f, .5f, .6f, .55f, .9f, .5f, .62f, .55f, .8f, .7f, .95f });
        all.push_back (p);
    }
    {
        auto p = make ({ "Six-step riff", bass, mCont12, 0.63f, 0.30f, 0.0f, 0.0f, { -12, -12, -5, -12, -2, 0, 0, 0, 0, 0, 0, 0 }, { 1, .3f, .6f, .3f, .8f, .5f } });
        levelsB (p, { .8f, .5f, .65f, .5f, .7f, .6f });
        p.patch.add (jTrig1 + 5, jReset, 2);
        all.push_back (p);
    }
    {
        auto p = make ({ "Pedal and answer", bass, mCont24, 0.66f, 0.45f, 0.0f, 0.0f, { -12, -12, 0, -12, -12, -2, -12, -12, 3, -12, -2, 0 }, { 1, 0, .6f, 0, 1, .6f, 0, 1, .6f, 0, .6f, .3f } });
        notesB (p, { -12, -12, 0, -12, -12, -2, -12, -12, 5, 3, 0, -2 });
        all.push_back (p);
    }

    // ---- melodies
    {
        auto p = make ({ "Minor arpeggio", melody, mCont12, 0.64f, 0.55f, 0.0f, 0.0f, { 0, 3, 7, 12, 15, 19, 24, 19, 15, 12, 7, 3 }, { .4f, .2f, .2f, .6f, .2f, .2f, 1, .2f, .2f, .6f, .2f, .2f } });
        levelsB (p, { .5f, .54f, .58f, .62f, .66f, .7f, .78f, .7f, .66f, .62f, .58f, .54f });
        all.push_back (p);
    }
    {
        auto p = make ({ "Pentatonic, 24 notes", melody, mCont24, 0.62f, 0.50f, 0.0f, 0.0f, { 0, 2, 4, 7, 9, 12, 9, 7, 4, 7, 9, 12 }, { .5f, .2f, .2f, .5f, .2f, .8f, .2f, .5f, .2f, .5f, .2f, .8f } });
        notesB (p, { 14, 12, 9, 12, 14, 16, 19, 16, 14, 12, 9, 7 });
        all.push_back (p);
    }
    {
        auto p = make ({ "Singing line", melody, mCont12, 0.56f, 0.85f, 0.50f, 0.0f, { 0, 7, 5, 3, 2, 3, 5, -2, 0, 3, 2, -5 }, { .5f, .7f, .6f, .5f, .4f, .5f, .7f, .3f, .5f, .6f, .5f, .2f } });
        levelsB (p, { .6f, .7f, .66f, .62f, .6f, .62f, .68f, .55f, .6f, .64f, .6f, .5f });
        all.push_back (p);
    }
    {
        auto p = make ({ "One run up", melody, mOnce24, 0.72f, 0.50f, 0.0f, 0.0f, { -12, -10, -8, -7, -5, -3, -1, 0, 2, 4, 5, 7 }, { .2f, .2f, .2f, .2f, .2f, .2f, .2f, .5f, .2f, .2f, .2f, .5f } });
        notesB (p, { 9, 11, 12, 14, 16, 17, 19, 21, 23, 24, 24, 24 });
        all.push_back (p);
    }
    {
        auto p = make ({ "Call and answer", melody, mCont24, 0.60f, 0.50f, 0.0f, 0.0f, { 0, 4, 7, 4, 0, 4, 7, 11, 12, 11, 7, 4 }, { .6f, .2f, .4f, .2f, .6f, .2f, .4f, .2f, .9f, .2f, .4f, .2f } });
        notesB (p, { -3, 0, 4, 0, -3, 0, 4, 7, 9, 7, 4, 0 });
        p.params.seriesSplit = true;   // row A on the A jack, then row B on the B jack: two voices in turn
        all.push_back (p);
    }
    {
        // channel C added to the notes in the mixer: MIXER OUT is the line with every fourth note an octave up
        auto p = make ({ "Octave jumps in the mixer", melody, mCont12, 0.63f, 0.78f, 0.0f, 0.0f, { 0, 3, 5, 7, 0, 3, 5, 10, 0, 3, 5, 12 }, { 0, 0, 0, .2f, 0, 0, 0, .2f, 0, 0, 0, .4f } });
        p.patch.add (jAOut, jMixIn1, 1); p.patch.add (jCOut, jMixIn2, 0);
        all.push_back (p);
    }

    // ---- rhythm and time: the sequence works on its own clock
    {
        auto p = make ({ "Swing", rhythm, mCont12, 0.70f, 0.78f, 0.0f, 0.0f, { 0, 0, 7, 7, 3, 3, 10, 10, 5, 5, 12, 12 }, { .2f, 0, .2f, 0, .2f, 0, .2f, 0, .2f, 0, .2f, 0 } });
        p.patch.add (jCOut, jDiv2, 0);
        all.push_back (p);
    }
    {
        auto p = make ({ "Gallop", rhythm, mCont12, 0.74f, 0.78f, 0.0f, 0.0f, { -12, 0, 0, -12, 0, 0, -12, 3, 3, -12, -2, -2 }, { .3f, 0, 0, .3f, 0, 0, .3f, 0, 0, .3f, 0, 0 } });
        levelsB (p, { .8f, .55f, .55f, .8f, .55f, .55f, .8f, .6f, .6f, .8f, .6f, .6f });
        p.patch.add (jCOut, jDiv2, 0);
        all.push_back (p);
    }
    {
        auto p = make ({ "Faster and faster", rhythm, mCont12, 0.50f, 0.78f, 0.0f, 0.0f, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 12 }, { 0, .04f, .08f, .12f, .17f, .22f, .28f, .34f, .41f, .48f, .56f, .64f } });
        p.patch.add (jCOut, jX2, 3);
        all.push_back (p);
    }
    {
        // the note sets its own length: the A voltage speeds the clock up
        auto p = make ({ "Higher is faster", rhythm, mCont12, 0.58f, 0.50f, 0.0f, 0.0f, { 0, 12, 7, 19, 0, 15, 3, 24, 0, 10, 5, 17 }, { .5f, .2f, .3f, .2f, .5f, .2f, .3f, .2f, .5f, .2f, .3f, .2f } });
        p.patch.add (jAOut, jX2, 1);
        all.push_back (p);
    }
    {
        auto p = make ({ "Five in a bar", rhythm, mCont12, 0.64f, 0.35f, 0.0f, 0.0f, { 0, 7, 3, 10, 5, 0, 0, 0, 0, 0, 0, 0 }, { 1, .3f, .6f, .3f, .6f } });
        levelsB (p, { .8f, .5f, .65f, .5f, .7f });
        p.patch.add (jTrig1 + 4, jReset, 2);
        all.push_back (p);
    }

    // ---- modulation: voltages for a filter, a pulse width, an amplifier; no tune intended
    {
        auto p = make ({ "Filter steps", mod, mCont12, 0.62f, 0.60f, 0.0f, 0.10f, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 1, .2f, .5f, .2f, .8f, .2f, .5f, .3f, 1, .2f, .6f, .4f } });
        levelsB (p, { .9f, .52f, .7f, .56f, .82f, .5f, .66f, .6f, .95f, .54f, .74f, .62f });
        all.push_back (p);
    }
    {
        auto p = make ({ "Slow staircase", mod, mCont24, 0.30f, 0.78f, 0.75f, 0.75f, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, .09f, .18f, .27f, .36f, .45f, .55f, .64f, .73f, .82f, .91f, 1 } });
        for (int i = 0; i < kSteps; ++i) { p.params.a[i] = 0.5f + 0.4f * (float) i / 11.0f; p.params.b[i] = 0.9f - 0.4f * (float) i / 11.0f; }
        all.push_back (p);
    }
    {
        auto p = make ({ "Scattered voltages", mod, mCont12, 0.68f, 0.50f, 0.0f, 0.0f, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { .62f, .11f, .87f, .35f, .5f, .96f, .2f, .71f, .05f, .44f, .8f, .28f } });
        const float a[kSteps] = { .58f, .31f, .77f, .46f, .66f, .22f, .84f, .39f, .52f, .71f, .27f, .62f };
        const float b[kSteps] = { .44f, .73f, .36f, .81f, .25f, .6f, .52f, .9f, .33f, .68f, .47f, .79f };
        for (int i = 0; i < kSteps; ++i) { p.params.a[i] = a[i]; p.params.b[i] = b[i]; }
        all.push_back (p);
    }
    {
        auto p = make ({ "Vibrato steps, 1 V range", mod, mCont12, 0.80f, 0.78f, 0.12f, 0.12f, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } });
        p.params.range5A = false; p.params.range5B = false;
        for (int i = 0; i < kSteps; ++i)
        {
            p.params.a[i] = 0.5f + 0.35f * (float) std::sin (2.0 * kPi * i / 12.0);
            p.params.b[i] = 0.5f + 0.35f * (float) std::sin (2.0 * kPi * i / 6.0);
        }
        all.push_back (p);
    }
}

// ---- What the rear panel adds (0.3.0). Step data per step: ratchet 1..4, chance %, gate % (0: DUTY), slide.
static void ratchets (Params& p, std::initializer_list<int> v) { int i = 0; for (int x : v) if (i < kSteps) p.step[i++].ratchet = (std::uint8_t) x; }
static void chances (Params& p, std::initializer_list<int> v) { int i = 0; for (int x : v) if (i < kSteps) p.step[i++].chance = (std::uint8_t) x; }
static void gates (Params& p, std::initializer_list<int> v) { int i = 0; for (int x : v) if (i < kSteps) p.step[i++].gate = (std::uint8_t) x; }
static void slides (Params& p, std::initializer_list<int> v) { int i = 0; for (int x : v) if (i < kSteps) p.step[i++].slide = x != 0; }
static void scaled (Preset& p, int scaleIndex, int key, bool bToo = false) { p.params.scale = scaleIndex; p.params.key = key; p.params.scaleB = bToo; }
static Params pattern (const Preset& base, std::initializer_list<int> a, std::initializer_list<float> c = {})
{
    Params q = base.params;
    int i = 0; for (int x : a) if (i < kSteps) q.a[i++] = knobForSemitone (x);
    i = 0; for (float x : c) if (i < kSteps) q.c[i++] = x;
    return q;
}

static void addRearPanel (std::vector<Preset>& all)
{
    const char* scales = "Scales and mutation"; const char* poly = "Polymeter and swing"; const char* steps = "Ratchets, chance, slide";
    const char* chains = "Pattern chains"; const char* ms50 = "Three channels for the MS-50";
    enum { chromatic = 1, major, minor, dorian, phrygian, lydian, mixolydian, harmonicMinor, majorPenta, minorPenta, blues, wholeTone };
    enum { C = 0, D = 2, E = 4, F = 5, G = 7, A = 9 };

    // ---- scales: the knobs snap to the scale; MUTATE moves notes a degree each pass, so the line evolves
    {
        auto p = make ({ "Dorian drift", scales, mCont12, 0.66f, 0.50f, 0.0f, 0.0f, { 2, 9, 5, 12, 2, 14, 9, 7, 2, 12, 5, 9 }, { .8f, .2f, .4f, .2f, .6f, .2f, .4f, .2f, .8f, .2f, .5f, .3f } });
        levelsB (p, { .7f, .55f, .6f, .5f, .65f, .55f, .62f, .5f, .7f, .55f, .6f, .5f });
        scaled (p, dorian, D); p.mutate = 0.35f;
        all.push_back (p);
    }
    {
        auto p = make ({ "Blues walk", scales, mCont12, 0.64f, 0.45f, 0.0f, 0.0f, { -12, -9, -7, -6, -5, -2, 0, -2, -5, -7, -9, -10 }, { 1, .3f, .5f, .3f, .7f, .3f, 1, .3f, .5f, .3f, .7f, .4f } });
        levelsB (p, { .75f, .55f, .62f, .55f, .7f, .55f, .8f, .55f, .62f, .55f, .7f, .6f });
        scaled (p, blues, A); p.params.swing = 0.3f; p.mutate = 0.15f;
        all.push_back (p);
    }
    {
        auto p = make ({ "Phrygian pulse", scales, mCont12, 0.70f, 0.30f, 0.0f, 0.0f, { 4, 5, 4, 4, 8, 7, 5, 4, 4, 5, 11, 12 }, { 1, .3f, .3f, .6f, .3f, .3f, .8f, .3f, 1, .3f, .3f, .6f } });
        levelsB (p, { .8f, .5f, .55f, .65f, .55f, .5f, .7f, .5f, .8f, .5f, .6f, .75f });
        scaled (p, phrygian, E); p.mutate = 0.2f;
        all.push_back (p);
    }
    {
        auto p = make ({ "Lydian bells", scales, mCont24, 0.62f, 0.25f, 0.0f, 0.0f, { 12, 19, 18, 24, 16, 19, 23, 26, 12, 18, 21, 28 }, { .6f, .2f, .3f, .8f, .2f, .3f, .5f, .9f, .6f, .3f, .3f, 1 } });
        notesB (p, { 24, 21, 19, 18, 16, 14, 12, 18, 19, 23, 26, 31 });
        scaled (p, lydian, F, true); p.params.portA = 0.1f;
        all.push_back (p);
    }
    {
        auto p = make ({ "Whole-tone dream", scales, mCont12, 0.55f, 0.85f, 0.45f, 0.0f, { 0, 4, 8, 12, 10, 6, 2, -2, 0, 6, 12, 18 }, { .5f, .4f, .4f, .7f, .4f, .4f, .5f, .3f, .5f, .4f, .6f, .9f } });
        levelsB (p, { .6f, .65f, .7f, .78f, .72f, .66f, .6f, .55f, .6f, .68f, .76f, .85f });
        scaled (p, wholeTone, C); p.mutate = 0.25f;
        all.push_back (p);
    }
    {
        // random notes in a scale: DICE on row A gives a new line in the same key
        auto p = make ({ "Harmonic minor generator", scales, mCont12, 0.68f, 0.45f, 0.0f, 0.0f, { 9, 11, 12, 16, 17, 20, 21, 20, 16, 12, 11, 8 }, { .9f, .2f, .4f, .2f, .7f, .2f, 1, .2f, .5f, .2f, .6f, .3f } });
        levelsB (p, { .7f, .5f, .58f, .5f, .66f, .5f, .8f, .5f, .6f, .5f, .62f, .55f });
        scaled (p, harmonicMinor, A); p.mutate = 0.5f;
        all.push_back (p);
    }

    // ---- polymeter: each row its own length and clock divide, so the rows drift against each other
    {
        auto p = make ({ "Five against seven", poly, mCont12, 0.68f, 0.45f, 0.0f, 0.0f, { 0, 7, 3, 10, 5, 0, 0, 0, 0, 0, 0, 0 }, { 1, .2f, .5f, .2f, .7f, .3f, .6f } });
        levelsB (p, { .9f, .5f, .7f, .55f, .8f, .5f, .65f });
        scaled (p, minorPenta, C); p.params.length[0] = 5; p.params.length[1] = 7; p.params.length[2] = 7;
        all.push_back (p);
    }
    {
        auto p = make ({ "Three clocks", poly, mCont12, 0.72f, 0.40f, 0.0f, 0.2f, { -12, 0, -12, 3, -12, 7, -12, 10, 0, 0, 0, 0 }, { 1, .5f, .7f, .3f } });
        levelsB (p, { .9f, .6f, .75f, .5f, .85f, .55f });
        scaled (p, minor, C); p.params.length[0] = 8; p.params.length[1] = 6; p.params.divide[1] = 2; p.params.length[2] = 4; p.params.divide[2] = 4;
        all.push_back (p);
    }
    {
        // eleven bass notes against a twelve-step filter: the accent comes round one step earlier each pass
        auto p = make ({ "Eleven over twelve", poly, mCont12, 0.70f, 0.40f, 0.0f, 0.0f, { -12, -12, 0, -12, -9, -12, -5, -12, 0, -2, -7, 0 }, { 1, .3f, .3f, .3f, .8f, .3f, .3f, .3f, .6f, .3f, .3f, .3f } });
        levelsB (p, { .95f, .5f, .55f, .5f, .8f, .5f, .55f, .5f, .7f, .5f, .55f, .5f });
        scaled (p, minor, G); p.params.length[0] = 11;
        all.push_back (p);
    }
    {
        auto p = make ({ "Shuffle groove", poly, mCont12, 0.70f, 0.55f, 0.0f, 0.0f, { -12, 0, -12, -2, -12, 0, 3, -12, -12, 0, -5, -2 }, { 1, .3f, .6f, .3f, 1, .3f, .6f, .4f, 1, .3f, .6f, .5f } });
        levelsB (p, { .8f, .55f, .65f, .55f, .8f, .55f, .7f, .55f, .8f, .55f, .65f, .6f });
        scaled (p, dorian, C); p.params.swing = 0.45f;
        all.push_back (p);
    }
    {
        auto p = make ({ "Half-time filter", poly, mCont12, 0.74f, 0.35f, 0.0f, 0.35f, { 0, 0, 12, 0, 3, 0, 10, 0, 7, 0, 12, 15 }, { 1, .3f, .5f, .3f, .8f, .3f, .5f, .3f } });
        levelsB (p, { .4f, .6f, .8f, .95f, .8f, .6f });
        scaled (p, minor, D); p.params.length[1] = 6; p.params.divide[1] = 2; p.params.length[2] = 8;
        all.push_back (p);
    }

    // ---- per-step ratchets, chance, gate length and slide
    {
        auto p = make ({ "Acid slide", steps, mCont12, 0.74f, 0.50f, 0.25f, 0.0f, { -12, 0, -12, -12, 3, -12, 12, -10, -12, 0, -2, 10 }, { 1, .2f, .3f, .9f, .2f, .3f, 1, .2f, .5f, .3f, .9f, .3f } });
        levelsB (p, { .7f, .5f, .55f, .85f, .5f, .55f, .9f, .5f, .6f, .55f, .85f, .6f });
        scaled (p, minor, C);
        slides (p.params, { 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1 });
        gates (p.params, { 40, 90, 30, 60, 90, 30, 95, 40, 30, 90, 50, 95 });
        all.push_back (p);
    }
    {
        auto p = make ({ "Stutter bass", steps, mCont12, 0.66f, 0.40f, 0.0f, 0.0f, { -12, -12, 0, -12, -9, -12, -7, -12, -12, -5, -12, 0 }, { 1, .3f, .5f, .3f, .7f, .3f, .5f, .3f, 1, .3f, .5f, .8f } });
        levelsB (p, { .75f, .5f, .6f, .5f, .7f, .5f, .6f, .5f, .75f, .5f, .6f, .8f });
        scaled (p, minor, E);
        ratchets (p.params, { 1, 1, 2, 1, 1, 1, 3, 1, 1, 2, 1, 4 });
        all.push_back (p);
    }
    {
        auto p = make ({ "Rolls and rests", steps, mCont12, 0.70f, 0.25f, 0.0f, 0.0f, { 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 7, 0 }, { 1, .2f, .5f, .2f, 1, .2f, .5f, .2f, 1, .2f, .7f, .4f } });
        levelsB (p, { .8f, .6f, .7f, .6f, .85f, .6f, .7f, .6f, .8f, .6f, .75f, .65f });
        ratchets (p.params, { 1, 2, 1, 3, 1, 2, 1, 4, 1, 2, 2, 3 });
        chances (p.params, { 100, 60, 90, 40, 100, 60, 80, 50, 100, 50, 90, 70 });
        gates (p.params, { 20, 15, 20, 15, 25, 15, 20, 15, 20, 15, 30, 15 });
        all.push_back (p);
    }
    {
        // every step plays only sometimes: a line that never repeats exactly
        auto p = make ({ "Maybe melody", steps, mCont12, 0.68f, 0.50f, 0.08f, 0.0f, { 0, 3, 7, 10, 12, 15, 14, 10, 7, 5, 3, 2 }, { .6f, .3f, .4f, .3f, .8f, .3f, .5f, .3f, .6f, .3f, .4f, .3f } });
        levelsB (p, { .6f, .62f, .66f, .7f, .75f, .8f, .78f, .72f, .66f, .62f, .6f, .58f });
        scaled (p, minor, A); p.mutate = 0.1f;
        chances (p.params, { 100, 70, 80, 50, 100, 60, 75, 45, 100, 65, 70, 40 });
        all.push_back (p);
    }
    {
        auto p = make ({ "Legato and staccato", steps, mCont12, 0.62f, 0.50f, 0.20f, 0.0f, { 0, 2, 4, 5, 7, 7, 9, 7, 5, 4, 2, -5 }, { .7f, .3f, .3f, .3f, .9f, .2f, .5f, .2f, .6f, .3f, .3f, .4f } });
        levelsB (p, { .65f, .66f, .68f, .7f, .75f, .6f, .72f, .6f, .7f, .66f, .62f, .55f });
        scaled (p, major, C);
        gates (p.params, { 95, 95, 95, 95, 10, 10, 95, 10, 95, 95, 95, 40 });
        slides (p.params, { 0, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0 });
        all.push_back (p);
    }

    // ---- pattern chains: four patterns played in turn (CHAIN 1-4), each its own bar
    {
        auto p = make ({ "Four-bar bass", chains, mCont12, 0.68f, 0.40f, 0.0f, 0.0f, { -12, 0, -12, -12, 0, -12, -2, 0, -12, 0, -12, 3 }, { 1, .3f, .6f, .3f, .8f, .3f, .6f, .3f, 1, .3f, .6f, .4f } });
        levelsB (p, { .75f, .55f, .65f, .55f, .7f, .55f, .65f, .55f, .75f, .55f, .65f, .6f });
        scaled (p, minor, C); p.chain = 2;
        p.more.push_back (pattern (p, { -12, 0, -12, -12, 0, -12, -2, 0, -12, 0, -5, -2 }));
        p.more.push_back (pattern (p, { -16, -4, -16, -16, -4, -16, -5, -4, -16, -4, -16, -2 }));
        auto q = pattern (p, { -14, -2, -14, -14, -2, -14, -5, -2, -9, -7, -5, -2 }); ratchets (q, { 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 3, 4 });
        p.more.push_back (q);
        all.push_back (p);
    }
    {
        auto p = make ({ "Verse and chorus", chains, mCont12, 0.64f, 0.55f, 0.06f, 0.0f, { 0, 4, 7, 4, 2, 4, 5, 4, 0, -1, 0, 2 }, { .6f, .3f, .4f, .3f, .6f, .3f, .4f, .3f, .7f, .3f, .4f, .3f } });
        levelsB (p, { .6f, .62f, .66f, .62f, .6f, .62f, .64f, .62f, .6f, .58f, .6f, .62f });
        scaled (p, major, G); p.chain = 2;
        p.more.push_back (pattern (p, { 0, 4, 7, 4, 2, 4, 5, 9, 7, 5, 4, 2 }));
        p.more.push_back (pattern (p, { 12, 11, 9, 7, 9, 7, 5, 4, 5, 4, 2, 0 }, { 1, .4f, .5f, .4f, .8f, .4f, .5f, .4f, .9f, .4f, .5f, .4f }));
        p.more.push_back (pattern (p, { 12, 14, 16, 12, 11, 9, 7, 11, 12, 7, 4, 0 }, { 1, .4f, .5f, .4f, .8f, .4f, .5f, .4f, 1, .4f, .6f, .8f }));
        all.push_back (p);
    }
    {
        auto p = make ({ "Call, answer, fill", chains, mCont12, 0.70f, 0.45f, 0.0f, 0.0f, { 0, 3, 5, 7, 0, 0, 0, 0, 0, 0, 0, 0 }, { .8f, .3f, .5f, .6f } });
        levelsB (p, { .7f, .6f, .65f, .75f });
        scaled (p, minorPenta, D); p.chain = 1; p.params.length[0] = p.params.length[1] = p.params.length[2] = 8;
        chances (p.params, { 100, 100, 100, 100, 0, 0, 0, 0 });
        auto q = pattern (p, { 10, 7, 5, 3, 0, -2, 0, 12 }, { .8f, .3f, .5f, .3f, .6f, .3f, .5f, 1 });
        ratchets (q, { 1, 1, 1, 1, 1, 2, 3, 4 });
        p.more.push_back (q);
        all.push_back (p);
    }

    // ---- for the MS-50's three-channel patch: Out 1 pitch and trigger, Out 2 B to the cutoff, C to the VCA level
    {
        auto p = make ({ "Three channels: bass", ms50, mCont12, 0.70f, 0.45f, 0.10f, 0.15f, { -12, 0, -12, -10, -12, 3, -12, -5, -12, 0, -2, 7 }, { 1, .4f, .6f, .4f, .9f, .4f, .6f, .4f, 1, .4f, .7f, .8f } });
        levelsB (p, { .75f, .55f, .62f, .55f, .85f, .55f, .62f, .55f, .9f, .55f, .7f, .8f });
        scaled (p, minor, C);
        slides (p.params, { 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1 });
        all.push_back (p);
    }
    {
        auto p = make ({ "Three channels: filter dance", ms50, mCont12, 0.72f, 0.50f, 0.0f, 0.25f, { 0, 0, 7, 0, 0, 10, 0, 12, 0, 0, 7, 3 }, { .9f, .5f, .7f, .4f, .9f, .6f, .5f, 1, .8f, .4f, .7f, .6f } });
        levelsB (p, { .5f, .65f, .8f, .95f, .55f, .7f, .85f, 1, .6f, .75f, .9f, .7f });
        scaled (p, dorian, A); p.params.length[1] = 7; p.params.swing = 0.25f;
        all.push_back (p);
    }
    {
        auto p = make ({ "Three channels: accents", ms50, mCont12, 0.68f, 0.40f, 0.0f, 0.0f, { 0, 12, 0, 7, 0, 12, 3, 10, 0, 12, 5, 7 }, { 1, .25f, .45f, .25f, .8f, .25f, .45f, .25f, 1, .25f, .6f, .35f } });
        levelsB (p, { .7f, .55f, .6f, .55f, .7f, .55f, .6f, .55f, .75f, .55f, .65f, .6f });
        scaled (p, mixolydian, E); p.params.length[2] = 9; p.mutate = 0.15f;
        ratchets (p.params, { 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 3 });
        all.push_back (p);
    }
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> all = []
    {
        std::vector<Preset> v = { blank(), twelveNotes(), twentyFourSteps(), eightSteps() };
        addContenu (v);
        addRearPanel (v);
        return v;
    }();
    return all;
}

} // namespace sq10
