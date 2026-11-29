// Circuit-level model of the SQ-10 analog sequencer of 1978 (boards KLM-131, KLM-132, KLM-133).
// Plain C++17, no framework. Everything is in volts; one call of tick() is one sample.
// Part references (R165, C10, IC "N"...) are from the service manual's circuit diagram in sources/;
// docs/reference/NETLIST.md is the gate-level reading, docs/QUALITY.md lists what is read, computed
// and estimated.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Assist.h"

namespace sq10
{

constexpr int kSteps = 12;
constexpr double kPi = 3.14159265358979323846;
constexpr double kRail = 13.5;          // what an op-amp on +/-15 V can swing
constexpr double kLogic = 7.5;          // CMOS and reference supply, trimmed to 7.50 V (VR46, VR47)

inline double clampd (double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

// "A" (audio, log) taper: 10% of the track at half rotation.
inline double taperA (double p)
{
    p = clampd (p, 0.0, 1.0);
    return (std::exp (p * 4.394449154672439) - 1.0) / 80.0;
}

// ---- Sequence modes: the six positions of SW5, as the circuit names them (M1..M6) -----------------
enum Mode : int
{
    mStep12,   // M1  stepped, 12 steps x 3 rows
    mCont12,   // M2  continuous
    mOnce12,   // M3  one time
    mStep24,   // M4  stepped, rows A then B as 24 steps
    mCont24,   // M5
    mOnce24,   // M6
    kNumModes
};
inline bool isManual (int m) { return m == mStep12 || m == mStep24; }   // "M14"
inline bool isSeries (int m) { return m >= mStep24; }                   // "M456"

// ---- Jacks -----------------------------------------------------------------------------------------
enum Jack : int
{
    // outputs
    jAOut, jBOut, jCOut, jMultiTrig,
    jTrig1, jTrigLast = jTrig1 + kSteps - 1,
    jMixOut,
    jHost1, jHost2,              // not on the SQ-10: the host's side-chain, as two sources
    // inputs
    jReset, jStep, jStartStop, jLinear, jX2, jDiv2, jMixIn1, jMixIn2,
    kNumJacks
};
constexpr int kFirstInput = jReset;
inline bool isOutput (int j) { return j < kFirstInput; }

inline const char* jackId (int j)
{
    static const char* ids[kNumJacks] = {
        "a.out", "b.out", "c.out", "mtrig.out",
        "trig.1", "trig.2", "trig.3", "trig.4", "trig.5", "trig.6", "trig.7", "trig.8", "trig.9", "trig.10", "trig.11", "trig.12",
        "mix.out", "host.1", "host.2",
        "reset.in", "step.in", "ss.in", "clock.lin", "clock.x2", "clock.div2", "mix.in1", "mix.in2",
    };
    return ids[j];
}
inline int jackFromId (const char* id)
{
    for (int j = 0; j < kNumJacks; ++j)
    {
        const char* a = jackId (j); const char* b = id;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == 0 && *b == 0) return j;
    }
    return -1;
}

struct Cable { std::uint8_t a = 0, b = 0, colour = 0; };   // a: output jack, b: input jack
constexpr int kMaxCables = 8;                              // there are eight input jacks

struct Patch
{
    Cable cables[kMaxCables];
    int count = 0;

    bool plugged (int jack) const { return cableAt (jack) >= 0; }
    int cableAt (int jack) const
    {
        for (int i = 0; i < count; ++i) if (cables[i].a == jack || cables[i].b == jack) return i;
        return -1;
    }
    // One plug per jack, as on the unit, and a cable runs from an output to an input.
    bool add (int a, int b, int colour = 0)
    {
        if (a < 0 || b < 0 || a >= kNumJacks || b >= kNumJacks) return false;
        if (! isOutput (a)) std::swap (a, b);
        if (! isOutput (a) || isOutput (b) || count >= kMaxCables || plugged (a) || plugged (b)) return false;
        cables[count++] = { (std::uint8_t) a, (std::uint8_t) b, (std::uint8_t) colour };
        return true;
    }
    void remove (int index)
    {
        if (index < 0 || index >= count) return;
        for (int i = index; i + 1 < count; ++i) cables[i] = cables[i + 1];
        --count;
    }
    void clear() { count = 0; }
    bool operator== (const Patch& o) const
    {
        if (count != o.count) return false;
        for (int i = 0; i < count; ++i)
            if (cables[i].a != o.cables[i].a || cables[i].b != o.cables[i].b || cables[i].colour != o.cables[i].colour) return false;
        return true;
    }
};

// ---- Panel -----------------------------------------------------------------------------------------
struct Params
{
    // Wiper position of each voltage control knob, 0 (fully left) to 1.
    float a[kSteps] = { .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f };
    float b[kSteps] = { .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f };
    float c[kSteps] = {};
    bool range5A = true, range5B = true;   // SW3, SW4: +/-5 V, or +/-1 V
    float clock = 0.5f;                    // VR37
    float portA = 0.0f, portB = 0.0f;      // VR40, VR39
    float duty = 0.5f;                     // VR38
    int mode = mCont12;

    // Not on the SQ-10 (settings sheet and rear panel; the defaults are the hardware).
    bool seriesSplit = false;   // 24-step modes: as with a plug in both A and B (row A on A, row B on B)
    int scale = 0, key = 0;     // A and B snap to a scale (Assist.h; 0: off, 1: semitones)
    bool scaleA = true, scaleB = true;
    double transposeA = 0.0, transposeB = 0.0;   // volts added after the scale (MIDI keys)
    float drift = 0.0f;         // 0..1: warm-up drift of the clock and the reference
    bool hostClock = false;     // the clock rate comes from the host tempo
    double hostClockHz = 2.0;
    float swing = 0.0f;         // 0..0.75: the first step of each pair longer, the second shorter
    int length[3] = { 12, 12, 12 }, divide[3] = { 1, 1, 1 };   // per row, 12-step modes: own length and clock divider
    struct Step
    {
        std::uint8_t ratchet = 1;    // 1..4 triggers within the step
        std::uint8_t chance = 100;   // % that the step's trigger and C sound
        std::uint8_t gate = 0;       // 1..100 % of the step; 0: the DUTY knob
        bool slide = false;          // glide into this step (at least 60 ms)
        bool operator== (const Step& o) const { return ratchet == o.ratchet && chance == o.chance && gate == o.gate && slide == o.slide; }
    };
    Step step[kSteps];
};

// What the lamps show, for the panel.
struct Lamps
{
    int step = -1;          // lit step LED, 0..11, or -1
    bool a = false, b = false, clock = false;
};

struct Outputs
{
    double a = 0, b = 0, c = 0, multiTrig = 5.0, mix = 0;
};

class Engine
{
public:
    // ---- Circuit values ------------------------------------------------------------------------
    static constexpr double kStepVolts = 5.0;                                    // trimmed by VR42, VR44 (function test 28, 30)
    static constexpr double kRange1Gain = kRange1;                                  // R173 across R165: 0.1995
    static constexpr double kPortaC = 0.22e-6;                                   // C18, C19
    static constexpr double kPortaRmin = 1e3, kPortaRpot = 2e6;                  // R174, VR40 (2M A)
    static constexpr double kClockC = 0.22e-6;                                   // C10 "CT"
    static constexpr double kRampTop = 6.1, kRampBottom = -0.2;                  // computed, see QUALITY.md
    static constexpr double kRefAmps = kLogic / 2.201e6;                         // R115 2.2M + R116 1k from +7.5 V
    static constexpr double kMaxAmps = 2.5e-3;                                   // R125 2.2k limits the converter
    static constexpr double kOctPerVolt = (2.0 * 49.9 / (5620.0 + 49.9)) / (0.025852 * 0.6931471805599453); // R112/R108, R111, R124
    static constexpr double kClockKnobGain = 100.0 / 130.0;                      // R109 / R103
    static constexpr double kDutyTop = kLogic - 15.0 * 33.0 / 233.0;             // R5 33k, VR38 100k, R6 100k: +5.38 V
    static constexpr double kDutyBottom = -kLogic + 15.0 * 100.0 / 233.0;        //                              -1.06 V
    static constexpr double kClockLedVolts = kLogic * 120.0 / 220.0;             // R134 100k, R138 120k: 4.09 V
    static constexpr double kTrigHigh = 5.0;                                     // R142 2k, R139 1k from +15 V
    static constexpr double kStepThreshold = kLogic * 100.0 / 320.0;             // R126 100k, R113 220k: 2.34 V
    static constexpr double kStepRc = 1e6 * 0.01e-6;                             // R118, C8: 10 ms
    static constexpr double kResetThreshold = 0.6 * 133.0 / 33.0;                // R199 100k, R200 33k into Q23: 2.42 V
    static constexpr double kStartStopThreshold = 2.5;                           // estimated
    static constexpr double kManualTrigHigh = kRail / 2.8;                       // R119 1.8k, R120 1k: 4.8 V
    static constexpr double kSlideTau = 0.06;                                    // a slide step glides at least this long

    void prepare (double sampleRate)
    {
        fs = sampleRate; dt = 1.0 / fs;
        stepCoeff = 1.0 - std::exp (-dt / kStepRc);
        driftCoeff = 1.0 - std::exp (-dt / 20.0);
        reset();
        setParams (params);
    }

    // Power-on: the C6/R99 network clears every flip-flop; the start/stop flip-flop comes up stopped.
    void reset()
    {
        count = 0; n1 = n2 = false; running = false; turbo = armed = false;
        ticks = -1; swingOdd = false; muted = false;
        phase = 0.0; slewA = slewB = 0.0;
        stepFilter = kLogic; stepLow = false; resetHigh = false;
        ssButtonWas = false;
        for (double& v : jackV) v = 0.0;
        driftState = 0.0; rng = 0x1234567u;
        out = {};
        computeOutputs();
    }

    void setParams (const Params& p)
    {
        const int oldMode = params.mode;
        params = p;
        params.mode = std::clamp (p.mode, 0, (int) kNumModes - 1);
        if (p.portA != coeffForA || p.portB != coeffForB || dt != coeffForDt)
        {
            portaCoeffA = 1.0 - std::exp (-dt / ((kPortaRmin + kPortaRpot * taperA (p.portA)) * kPortaC));
            portaCoeffB = 1.0 - std::exp (-dt / ((kPortaRmin + kPortaRpot * taperA (p.portB)) * kPortaC));
            slideCoeffA = std::min (portaCoeffA, 1.0 - std::exp (-dt / kSlideTau));
            slideCoeffB = std::min (portaCoeffB, 1.0 - std::exp (-dt / kSlideTau));
            coeffForA = p.portA; coeffForB = p.portB; coeffForDt = dt;
        }
        dutyVolts = kDutyTop + (kDutyBottom - kDutyTop) * clampd (p.duty, 0.0, 1.0);   // shorter to the left (function test 18)
        mask[0] = params.scaleA ? scaleMask (params.scale, params.key) : 0;
        mask[1] = params.scaleB ? scaleMask (params.scale, params.key) : 0;
        poly = false;
        for (int r = 0; r < 3; ++r)
        {
            params.length[r] = std::clamp (p.length[r], 1, kSteps); params.divide[r] = std::clamp (p.divide[r], 1, 16);
            poly = poly || params.length[r] != kSteps || params.divide[r] != 1;
        }
        params.swing = (float) clampd (p.swing, 0.0, 0.75);
        if (oldMode != params.mode) modeChanged();
    }
    const Params& getParams() const { return params; }

    void setPatch (const Patch& p) { patch = p; }
    const Patch& getPatch() const { return patch; }

    // The two keys. They close a contact to ground while held.
    void setStartStopButton (bool down) { ssButton = down; }
    void setStepButton (bool down) { stepButton = down; }
    // A second pair of the same contacts, for the host (transport, a MIDI note).
    void setStepRemote (bool down) { stepRemote = down; }
    void start() { armed = false; if (! isManual (params.mode) && ! running) setRunning (true); }
    void stop()  { armed = false; if (running) setRunning (false); }
    // Host transport that starts inside a step: wait for the next clock, then begin at step 1.
    void startAtNextClock() { if (! isManual (params.mode) && ! running) armed = true; }
    // The voltage the current step's knob gives on the row that is playing, before portamento (for MIDI notes).
    double noteVolts() const { return isSeries (params.mode) && ! n1 ? knobVolts (1, params.b, params.range5B) : knobVolts (0, params.a, params.range5A); }
    // Channel A and B after portamento, before the switches (for MIDI pitch bend).
    double glideVolts() const { return isSeries (params.mode) && ! n1 ? slewB : slewA; }
    bool stepMuted() const { return muted; }
    // Host tempo lock: put the clock ramp at a position within the step (0..1), and say which step of a swung pair it is.
    void setClockPhase (double p) { phase = p - std::floor (p); }
    void setSwingOdd (bool odd) { swingOdd = odd; }
    bool isSwingOdd() const { return swingOdd; }
    // Jump to a step (0..11; in the 24-step modes row A or B) and play it from its start; starts a stopped automatic mode.
    void jumpTo (int s, bool rowA = true)
    {
        s = std::clamp (s, 0, kSteps - 1);
        count = (s + 1) % kSteps;
        if (isSeries (params.mode)) { n1 = rowA; n2 = false; }
        ticks = s; swingOdd = (s & 1) != 0; muted = false;
        phase = 0.0; armed = turbo = false;
        if (! isManual (params.mode)) running = true;
        computeOutputs();
    }
    void restart() { jumpTo (0, true); }
    // The step each row plays: its own length and divider in the 12-step modes, else the counter's.
    int rowStep (int row) const
    {
        if (! poly || isSeries (params.mode) || ticks < 0) return currentStep();
        return (ticks / params.divide[row]) % params.length[row];
    }
    // A sequence pass ended: the counter came round to step 1 (for pattern chains and mutation). Read once.
    bool takeWrapped() { const bool w = wrapped; wrapped = false; return w; }

    bool isRunning() const { return running; }
    bool isActive() const { return isManual (params.mode) || running; }
    int currentStep() const { return count == 0 ? kSteps - 1 : count - 1; }   // decoder O: count 0 is "S12"
    bool rowA() const { return n1; }
    double clockHz() const { return lastHz; }
    double rampVolts() const { return kRampTop - (kRampTop - kRampBottom) * phase; }

    Lamps lamps() const
    {
        Lamps l;
        const bool active = isActive();
        l.step = active ? currentStep() : -1;                 // Q22 returns the LEDs only when running or in a manual mode
        l.a = active && isSeries (params.mode) && n1;
        l.b = active && isSeries (params.mode) && ! n1;
        l.clock = rampVolts() > kClockLedVolts;               // IC "B" pins 1-3: follows the ramp, running or not
        return l;
    }
    double jackVolts (int j) const { return jackV[j]; }

    // One sample. host1 and host2 are the side-chain channels in volts.
    Outputs tick (double host1 = 0.0, double host2 = 0.0)
    {
        jackV[jHost1] = host1; jackV[jHost2] = host2;
        if (inStandbyReset()) resetHigh = input (jReset, 0.0) > kResetThreshold;   // a level that is already high is no edge

        // -- inputs, from what the cables carried a sample ago
        const double vX2   = input (jX2, 0.0);
        const double vDiv2 = input (jDiv2, 0.0);
        const double vMix  = input (jMixIn1, 0.0) + input (jMixIn2, 0.0);

        // -- START/STOP: the key or a contact to ground on the jack toggles the Q13/Q14 flip-flop
        const bool ssJackLow = patch.plugged (jStartStop) && input (jStartStop, kLogic) < kStartStopThreshold;
        const bool ssNow = ssButton || ssJackLow;
        if (ssNow && ! ssButtonWas && ! isManual (params.mode)) setRunning (! running);
        ssButtonWas = ssNow;

        // -- STEP: key, jack and host contact pull R117 to ground; R118/C8, then the comparator at 2.34 V
        const double stepNode = (stepButton || stepRemote) ? 0.0 : clampd (input (jStep, kLogic), 0.0, kLogic);
        stepFilter += stepCoeff * (stepNode - stepFilter);
        const bool stepNow = stepFilter < kStepThreshold;
        const bool stepEdge = stepNow && ! stepLow;
        stepLow = stepNow;

        // -- clock generator
        if (params.drift > 0.0f)
        {
            rng = rng * 1664525u + 1013904223u;
            const double white = (double) (rng >> 8) * (1.0 / 8388608.0) - 1.0;
            driftState += driftCoeff * (white * 40.0 - driftState);          // a slow wander
        }
        const double driftOct = params.drift * 0.02 * clampd (driftState, -1.0, 1.0);
        double hz;
        const double swingScale = ticks < 0 || params.swing <= 0.0f ? 1.0 : 1.0 / (swingOdd ? 1.0 - params.swing : 1.0 + params.swing);
        if (params.hostClock)
            hz = params.hostClockHz;
        else
        {
            const double knobVolts = (2.0 * clampd (params.clock, 0.0, 1.0) - 1.0) * kLogic;
            const double u = kClockKnobGain * knobVolts + vX2 - vDiv2;
            const double ref = patch.plugged (jLinear) ? std::max (0.0, input (jLinear, 0.0)) / 2.2e6 : kRefAmps;
            const double amps = std::min (kMaxAmps, ref * std::exp2 (kOctPerVolt * u + driftOct));
            hz = amps / (kClockC * (kRampTop - kRampBottom));
        }
        hz *= swingScale;
        lastHz = hz;
        bool cp = false;
        phase += hz * dt;
        if (phase >= 1.0) { phase -= std::floor (phase); cp = true; }
        if (armed && cp) { armed = false; if (! isManual (params.mode)) running = true; }
        if (turbo) { turbo = false; phase = 0.0; cp = true; }     // the "Q" latch runs the clock flat out until S12 falls

        // -- sequence counter
        if (isManual (params.mode)) { if (stepEdge) advance(); }   // gate R: STEP in M1 and M4, the clock otherwise
        else if (cp && running) advance();

        computeOutputs();

        // -- RESET IN acts on a rise; a step trigger rises as its step ends, so it is settled in the same sample
        const bool resetNow = input (jReset, 0.0) > kResetThreshold;
        if (resetNow && ! resetHigh && ! inStandbyReset()) { externalReset(); computeOutputs(); }
        resetHigh = input (jReset, 0.0) > kResetThreshold;

        jackV[jMixOut] = clampd (vMix, -kRail, kRail);             // IC "C": two inverting stages, 100k throughout
        out.mix = jackV[jMixOut];
        return out;
    }

private:
    double input (int j, double unplugged) const
    {
        const int i = patch.cableAt (j);
        return i < 0 ? unplugged : jackV[patch.cables[i].a];
    }

    // RESET net (gate Q, pin 4): held while stopped in an automatic mode. It clears all six flip-flops.
    bool inStandbyReset() const { return ! isManual (params.mode) && ! running; }

    void setRunning (bool on)
    {
        running = on;
        if (on) turbo = true;
        else { count = 0; n1 = n2 = false; ticks = -1; swingOdd = false; muted = false; }
    }

    void modeChanged()
    {
        if (isManual (params.mode)) running = false;        // D26: M14 holds the start/stop flip-flop off
        if (inStandbyReset()) { count = 0; n1 = n2 = false; ticks = -1; swingOdd = false; }
    }

    // A clock edge on the ripple counter L1-L2-M1-M2. Decoder P's outputs 4..7 (counts 12 to 15) clear it.
    void advance()
    {
        const bool wasS12 = count == 0;
        count = count + 1 >= kSteps ? 0 : count + 1;
        if (wasS12) clockRow();                              // gate J pin 10 = NOR (reset pulse, S12) clocks N1
        ++ticks; swingOdd = ticks > 0 && ! swingOdd;          // toggles, so the host can set which half of a pair this is
        if (poly && ! isSeries (params.mode)) { if (ticks % params.divide[0] == 0 && rowStep (0) == 0) wrapped = true; }   // a pass of row A
        else if (count == 1 && (! isSeries (params.mode) || n1)) wrapped = true;
        const int chance = params.step[currentStep()].chance;
        muted = ! isManual (params.mode) && chance < 100 && (int) (rngStep.uniform() * 100.0) >= chance;
        checkStop();
    }
    void clockRow()
    {
        n1 = ! n1;
        if (! n1) n2 = ! n2;                                 // N2 is clocked by N1's inverted output
    }
    // STOP (gate I): one-time modes end when N2 is set (M3), or N2 and N1 (M6).
    void checkStop()
    {
        const bool stop = (params.mode == mOnce12 && n2) || (params.mode == mOnce24 && n2 && n1);
        if (stop && running) setRunning (false);
    }
    // RESET IN pulse (Q23, Q19): sets L1 and clears L2, M1, M2, so the count is 1: step 1. Its trailing
    // edge clocks N1 through gate J, so in the 24-step modes the other row follows.
    void externalReset()
    {
        count = 1;
        clockRow();
        ticks = 0; swingOdd = false;
        checkStop();
    }

    // r: 0 for row A, 1 for row B
    double knobVolts (int r, const float* row, bool range5) const
    {
        const double v = (2.0 * clampd (row[rowStep (r)], 0.0, 1.0) - 1.0) * kStepVolts * (range5 ? 1.0 : kRange1Gain);
        return quantiseVolts (v, mask[r]) + (r == 0 ? params.transposeA : params.transposeB);
    }

    void computeOutputs()
    {
        const int mode = params.mode;
        const bool active = isActive();
        const bool series = isSeries (mode);
        const double driftVolts = params.drift * 0.004 * clampd (driftState, -1.0, 1.0);

        // IC "D" sums the selected column's pots; R174 + VR40 into C18, follower IC "E"
        slewA += (params.step[rowStep (0)].slide ? slideCoeffA : portaCoeffA) * (knobVolts (0, params.a, params.range5A) + driftVolts - slewA);
        slewB += (params.step[rowStep (1)].slide ? slideCoeffB : portaCoeffB) * (knobVolts (1, params.b, params.range5B) + driftVolts - slewB);

        // 4066 "H": ASW and BSW (gates U, V). Off in standby; in the 24-step modes only the current row's is on.
        const double av2 = active && ! (series && ! n1) ? slewA : 0.0;
        const double bv2 = active && ! (series && n1) ? slewB : 0.0;
        const double sum = av2 + bv2;                          // IC "F", trimmed to unity by VR45
        const bool dsw = active && ! series, esw = active && series;   // gates T and S
        const double mixA = dsw ? slewA : esw ? sum : 0.0;     // 4066 "G"
        const double mixB = dsw ? slewB : esw ? sum : 0.0;
        // The A and B jacks each carry a switch that works on the other jack: a plug in B gives A the row itself.
        const bool aPlugged = params.seriesSplit || patch.plugged (jAOut);
        const bool bPlugged = params.seriesSplit || patch.plugged (jBOut);
        out.a = clampd (bPlugged ? av2 : mixA, -kLogic - 0.6, kLogic + 0.6);
        out.b = clampd (aPlugged ? bv2 : mixB, -kLogic - 0.6, kLogic + 0.6);

        // Multiple trigger: comparator IC "B" on the ramp against DUTY, through Q18; in the manual modes the STEP line
        // (rear panel: a step's own gate length, ratchets as more ramps within the step, and its chance)
        const bool manual = isManual (mode);
        const Params::Step& st = params.step[currentStep()];
        const double duty = st.gate > 0 ? kRampTop - (kRampTop - kRampBottom) * std::min (100, (int) st.gate) / 100.0 : dutyVolts;
        const int ratchet = std::clamp ((int) st.ratchet, 1, 4);
        const double ramp = ratchet == 1 ? rampVolts() : kRampTop - (kRampTop - kRampBottom) * (phase * ratchet - std::floor (phase * ratchet));
        const bool dutyOn = ramp > duty && ! muted;
        if (manual) out.multiTrig = stepLow ? 0.0 : kManualTrigHigh;
        else        out.multiTrig = running && dutyOn ? 0.0 : kTrigHigh;

        // Channel C: 0 to +5 V, passed for the duty period (owner's manual, features and specification 5)
        const double cVolts = kStepVolts * clampd (params.c[rowStep (2)], 0.0, 1.0);
        out.c = active && (manual || dutyOn) ? cVolts : 0.0;

        jackV[jAOut] = out.a; jackV[jBOut] = out.b; jackV[jCOut] = out.c; jackV[jMultiTrig] = out.multiTrig;
        const int s = currentStep();
        for (int i = 0; i < kSteps; ++i) jackV[jTrig1 + i] = active && i == s ? 0.0 : kTrigHigh;   // Q1..Q12, open collector
    }

    Params params;
    Patch patch;
    double fs = 48000.0, dt = 1.0 / 48000.0;
    // counter
    int count = 0;              // L1, L2, M1, M2
    bool n1 = false, n2 = false;
    bool running = false, turbo = false, armed = false;
    // clock
    double phase = 0.0, lastHz = 0.0, dutyVolts = 2.0;
    // analog
    double slewA = 0.0, slewB = 0.0, portaCoeffA = 1.0, portaCoeffB = 1.0, slideCoeffA = 1.0, slideCoeffB = 1.0;
    // assist
    std::uint16_t mask[2] = { 0, 0 };
    bool poly = false, swingOdd = false, muted = false, wrapped = false;
    int ticks = -1;             // clock edges since the start, for the rows' own lengths
    Random rngStep;
    double coeffForDt = 0.0; float coeffForA = -1.0f, coeffForB = -1.0f;
    double stepFilter = kLogic, stepCoeff = 1.0;
    bool stepLow = false, resetHigh = false, ssButtonWas = false;
    bool ssButton = false, stepButton = false, stepRemote = false;
    double jackV[kNumJacks] = {};
    double driftState = 0.0, driftCoeff = 0.0;
    std::uint32_t rng = 0x1234567u;
    Outputs out;
};

} // namespace sq10
