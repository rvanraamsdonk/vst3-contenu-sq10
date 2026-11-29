// Engine tests. The numbered checks are the service manual's function test (section 5, items 3 to 39),
// item by item; the others check a value against the circuit diagram or the owner's manual.
#include "../core/Presets.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace sq10;

static int failures = 0, checks = 0;
static void check (bool ok, const std::string& what)
{
    ++checks;
    if (! ok) { ++failures; std::printf ("FAIL  %s\n", what.c_str()); }
}
static void near (double value, double want, double tolerance, const std::string& what)
{
    ++checks;
    if (! (std::fabs (value - want) <= tolerance))
    {
        ++failures;
        std::printf ("FAIL  %s: %.6g, expected %.6g +/- %.3g\n", what.c_str(), value, want, tolerance);
    }
}

// The control settings of the function test (fig. 3): row A alternates -5 / +5, row B goes in pairs,
// row C alternates 0 / +5; clock fast enough to test in reasonable time.
struct Rig
{
    Engine e;
    Params p;
    Patch patch;
    double fs;
    Outputs o;
    explicit Rig (int mode, double rate = 48000.0) : fs (rate)
    {
        for (int i = 0; i < kSteps; ++i)
        {
            p.a[i] = i % 2 ? 1.0f : 0.0f;
            p.b[i] = (i / 2) % 2 ? 1.0f : 0.0f;
            p.c[i] = i % 2 ? 1.0f : 0.0f;
        }
        p.clock = 0.85f; p.duty = 0.5f; p.mode = mode;
        e.prepare (fs);
        e.setParams (p);
    }
    void set() { e.setParams (p); }
    void cable (const char* a, const char* b)
    {
        if (! patch.add (jackFromId (a), jackFromId (b))) { std::printf ("bad cable %s -> %s\n", a, b); ++failures; }
        e.setPatch (patch);
    }
    void run (double seconds, double h1 = 0.0, double h2 = 0.0)
    {
        const int n = (int) std::llround (seconds * fs);
        for (int i = 0; i < n; ++i) o = e.tick (h1, h2);
    }
    void pressStep()      { e.setStepButton (true); run (0.05); e.setStepButton (false); run (0.05); }
    void pressStartStop() { e.setStartStopButton (true); run (0.002); e.setStartStopButton (false); run (0.002); }
    // The lit step LED each time it changes, as 1..12 (0: none), with the A/B lamp as +100 / +200.
    std::vector<int> watch (double seconds, double h1 = 0.0, double h2 = 0.0)
    {
        std::vector<int> seen;
        const int n = (int) std::llround (seconds * fs);
        int last = -99;
        for (int i = 0; i < n; ++i)
        {
            o = e.tick (h1, h2);
            const Lamps l = e.lamps();
            const int v = l.step + 1 + (l.a ? 100 : 0) + (l.b ? 200 : 0);
            if (v != last) { seen.push_back (v); last = v; }
        }
        return seen;
    }
    double stepSeconds() const { return 1.0 / e.clockHz(); }
};

static std::string list (const std::vector<int>& v)
{
    std::string s;
    for (int x : v) s += std::to_string (x) + " ";
    return s;
}
static bool startsWith (const std::vector<int>& v, std::initializer_list<int> want)
{
    if (v.size() < want.size()) return false;
    size_t i = 0;
    for (int w : want) if (v[i++] != w) return false;
    return true;
}

// ---- Function test 3 to 8: the six modes, LED by LED ---------------------------------------------
static void testModes()
{
    {   // 3: "12 LED turns on first. Then 1 and 2 each time step button is pressed. A and B LED's do not turn on."
        Rig r (mStep12);
        r.run (0.01);
        check (r.e.lamps().step == 11, "3: stepped mode shows LED 12 first");
        r.pressStep(); check (r.e.lamps().step == 0, "3: first press gives 1");
        r.pressStep(); check (r.e.lamps().step == 1, "3: second press gives 2");
        check (! r.e.lamps().a && ! r.e.lamps().b, "3: A and B lamps stay off");
        for (int i = 0; i < 10; ++i) r.pressStep();
        check (r.e.lamps().step == 11, "3: twelve presses come back to 12");
    }
    {   // 4: "LED's off at first. When S/S is pressed, sequence goes 1, 2 ... 12, 1, 2. Pressed again, LED's go out."
        Rig r (mCont12);
        r.run (0.05);
        check (r.e.lamps().step == -1, "4: continuous mode is dark at first");
        r.pressStartStop();
        const auto seen = r.watch (14.5 * r.stepSeconds());
        check (startsWith (seen, { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 1, 2 }), "4: runs 1..12, 1, 2: " + list (seen));
        r.pressStartStop(); r.run (0.01);
        check (r.e.lamps().step == -1 && ! r.e.isRunning(), "4: S/S again puts the LEDs out");
        check (! r.e.lamps().a && ! r.e.lamps().b, "4: A and B lamps stay off");
    }
    {   // 5: "advance 1, 2 ... 12 and then stop after one time. S/S between 1 and 12 stops it."
        Rig r (mOnce12);
        r.pressStartStop();
        const auto seen = r.watch (16.0 * r.stepSeconds());
        check (seen == std::vector<int> ({ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0 }), "5: one time runs 1..12 and stops: " + list (seen));
        check (! r.e.isRunning(), "5: stopped by itself");
        // step 12 lasts a whole clock period before the stop
        Rig t (mOnce12);
        t.pressStartStop();
        int n12 = 0; const int total = (int) (16.0 * t.stepSeconds() * t.fs);
        for (int i = 0; i < total; ++i) { t.e.tick(); if (t.e.lamps().step == 11) ++n12; }
        near (n12 / t.fs, t.stepSeconds(), 0.02 * t.stepSeconds(), "5: step 12 gets its full length");
        Rig s (mOnce12);
        s.pressStartStop(); s.run (4.5 * s.stepSeconds()); s.pressStartStop(); s.run (0.01);
        check (! s.e.isRunning() && s.e.lamps().step == -1, "5: S/S in mid-sequence stops it");
    }
    {   // 6: "B and 12 are on at first. A and 1 turn on when you first press Step ... again for B 1 ... 12; and again for A 1"
        Rig r (mStep24);
        r.run (0.01);
        check (r.e.lamps().step == 11 && r.e.lamps().b && ! r.e.lamps().a, "6: B and 12 lit at first");
        r.pressStep(); check (r.e.lamps().step == 0 && r.e.lamps().a, "6: first press gives A 1");
        for (int i = 0; i < 11; ++i) r.pressStep();
        check (r.e.lamps().step == 11 && r.e.lamps().a, "6: A 12");
        r.pressStep(); check (r.e.lamps().step == 0 && r.e.lamps().b, "6: then B 1");
        for (int i = 0; i < 12; ++i) r.pressStep();
        check (r.e.lamps().step == 0 && r.e.lamps().a, "6: and A 1 again");
    }
    {   // 7: "all off at the beginning. S/S: A 1 ... 12, B 1 ... 12, A 1 ... automatically. S/S again to stop."
        Rig r (mCont24);
        r.run (0.02);
        check (r.e.lamps().step == -1 && ! r.e.lamps().a && ! r.e.lamps().b, "7: dark at first");
        r.pressStartStop();
        const auto seen = r.watch (25.5 * r.stepSeconds());
        std::vector<int> want;
        for (int i = 1; i <= 12; ++i) want.push_back (100 + i);
        for (int i = 1; i <= 12; ++i) want.push_back (200 + i);
        want.push_back (101);
        check (seen.size() >= want.size() && std::equal (want.begin(), want.end(), seen.begin()), "7: A 1..12, B 1..12, A 1: " + list (seen));
        r.pressStartStop(); r.run (0.01);
        check (r.e.lamps().step == -1, "7: S/S stops");
    }
    {   // 8: "a single cycle of A 1 ... 12 and B 1 ... 12. Then it should stop."
        Rig r (mOnce24);
        r.pressStartStop();
        const auto seen = r.watch (28.0 * r.stepSeconds());
        std::vector<int> want;
        for (int i = 1; i <= 12; ++i) want.push_back (100 + i);
        for (int i = 1; i <= 12; ++i) want.push_back (200 + i);
        want.push_back (0);
        check (seen == want, "8: one cycle of 24 and stop: " + list (seen));
    }
}

// The voltage at a jack in the middle of each step, over n steps from the start.
static std::vector<double> voltages (Rig& r, int n, int which)
{
    std::vector<double> v;
    r.pressStartStop();
    const double T = r.stepSeconds();
    r.run (0.25 * T - 0.004);
    for (int i = 0; i < n; ++i)
    {
        v.push_back (which == 0 ? r.o.a : which == 1 ? r.o.b : r.o.c);
        r.run (T);
    }
    return v;
}

// ---- Function test 9 to 15: what each output plays ------------------------------------------------
static void testOutputs()
{
    const auto rowA = [] (int i) { return i % 2 ? 5.0 : -5.0; };
    const auto rowB = [] (int i) { return (i / 2) % 2 ? 5.0 : -5.0; };
    {   // 9, 10, 11: continuous, 12 steps: A alternates, B in pairs, C alternates
        Rig r (mCont12); const auto a = voltages (r, 12, 0);
        Rig s (mCont12); const auto b = voltages (s, 12, 1);
        Rig t (mCont12); const auto c = voltages (t, 12, 2);
        for (int i = 0; i < 12; ++i)
        {
            near (a[(size_t) i], rowA (i), 0.01, "9: A step " + std::to_string (i + 1));
            near (b[(size_t) i], rowB (i), 0.01, "10: B step " + std::to_string (i + 1));
            near (c[(size_t) i], i % 2 ? 5.0 : 0.0, 0.01, "11: C step " + std::to_string (i + 1));
        }
    }
    {   // 12, 13: 24 steps, one plug: either jack plays row A and then row B
        Rig r (mCont24); const auto a = voltages (r, 24, 0);
        Rig s (mCont24); const auto b = voltages (s, 24, 1);
        for (int i = 0; i < 24; ++i)
        {
            const double want = i < 12 ? rowA (i) : rowB (i - 12);
            near (a[(size_t) i], want, 0.01, "12: A jack, step " + std::to_string (i + 1) + " of 24");
            near (b[(size_t) i], want, 0.01, "13: B jack, step " + std::to_string (i + 1) + " of 24");
        }
    }
    {   // 14, 15: 24 steps, a plug in both: A plays its row and then rests, B rests and then plays its row
        Rig r (mCont24); r.p.seriesSplit = true; r.set(); const auto a = voltages (r, 24, 0);
        Rig s (mCont24); s.p.seriesSplit = true; s.set(); const auto b = voltages (s, 24, 1);
        for (int i = 0; i < 24; ++i)
        {
            near (a[(size_t) i], i < 12 ? rowA (i) : 0.0, 0.01, "14: A jack with both plugged, step " + std::to_string (i + 1));
            near (b[(size_t) i], i < 12 ? 0.0 : rowB (i - 12), 0.01, "15: B jack with both plugged, step " + std::to_string (i + 1));
        }
    }
    {   // standby: nothing on the outputs, multiple trigger at rest
        Rig r (mCont12); r.run (0.1);
        near (r.o.a, 0.0, 1e-9, "standby: A is 0 V"); near (r.o.b, 0.0, 1e-9, "standby: B is 0 V"); near (r.o.c, 0.0, 1e-9, "standby: C is 0 V");
        near (r.o.multiTrig, 5.0, 1e-9, "standby: multiple trigger rests at +5 V");
    }
}

// ---- Function test 16 to 27 --------------------------------------------------------------------------
static void testControls()
{
    {   // 16, 17: portamento on its own channel only; 0.44 s at full (2M x 0.22 uF)
        Rig r (mStep12); r.p.portA = 1.0f; r.set();
        r.pressStep(); r.run (3.0);            // step 1: -5 V, settled
        r.e.setStepButton (true); r.run (0.0116 + 0.4402);   // 11.6 ms for the key's R118/C8, then one time constant
        near (r.o.a, -5.0 + 10.0 * (1.0 - std::exp (-1.0)), 0.15, "16: portamento A, one time constant of 0.44 s");
        near (r.o.b, -5.0, 0.01, "17: portamento A leaves B alone");
        Rig s (mStep12); s.p.portB = 1.0f; s.set();
        s.pressStep(); s.pressStep(); s.run (3.0);   // step 2: A +5, B -5
        s.pressStep(); s.run (0.2);                  // step 3: A -5, B +5
        near (s.o.a, -5.0, 0.01, "17: portamento B leaves A alone");
        check (s.o.b > -4.0 && s.o.b < 4.0, "17: portamento B glides");
        Rig z (mStep12); z.pressStep(); z.pressStep(); z.run (0.003);
        near (z.o.a, 5.0, 0.001, "16: portamento at 0 settles within 3 ms (1k x 0.22 uF)");
    }
    {   // 18: duty "shorter when turned counterclockwise, longer when turned clockwise"
        double width[3];
        const float settings[3] = { 0.0f, 0.5f, 1.0f };
        for (int k = 0; k < 3; ++k)
        {
            Rig r (mCont12); r.p.duty = settings[k]; r.set();
            r.pressStartStop(); r.run (2.0 * r.stepSeconds());
            const int n = (int) (8.0 * r.stepSeconds() * r.fs); int low = 0;
            for (int i = 0; i < n; ++i) if (r.e.tick().multiTrig < 2.5) ++low;
            width[k] = (double) low / n;
        }
        check (width[0] < width[1] && width[1] < width[2], "18: duty grows clockwise");
        near (width[0], (Engine::kRampTop - Engine::kDutyTop) / (Engine::kRampTop - Engine::kRampBottom), 0.01, "18: shortest duty, from R5 / VR38 / R6");
        near (width[2], 1.0, 1e-9, "18: fully clockwise the trigger no longer returns between steps");
        // channel C is passed for the duty period (owner's manual, specification 5)
        Rig c (mCont12); c.p.duty = 0.3f; for (float& v : c.p.c) v = 1.0f; c.set();
        c.pressStartStop(); c.run (2.0 * c.stepSeconds());
        bool same = true;
        for (int i = 0; i < 20000; ++i) { const auto o = c.e.tick(); if ((o.multiTrig < 2.5) != (o.c > 2.5)) same = false; }
        check (same, "18: channel C is on exactly while the multiple trigger is");
    }
    {   // 19: "RESET TRIG IN to each of TRIG OUT 1 through 11 in turn: the sequence returns to 1 after the proper step"
        for (int n = 2; n <= 11; ++n)
        {
            Rig r (mCont12);
            r.cable (("trig." + std::to_string (n)).c_str(), "reset.in");
            r.pressStartStop();
            const auto seen = r.watch ((2.0 * n + 1.5) * r.stepSeconds());
            bool ok = (int) seen.size() >= 2 * n + 1;
            for (int i = 0; ok && i < 2 * n + 1; ++i) ok = seen[(size_t) i] == i % n + 1;
            check (ok, "19: trig " + std::to_string (n) + " into reset gives 1.." + std::to_string (n) + ": " + list (seen));
        }
        // in a 24-step mode the reset also changes the row
        Rig r (mCont24); r.cable ("trig.4", "reset.in"); r.pressStartStop();
        const auto seen = r.watch (9.5 * r.stepSeconds());
        check (startsWith (seen, { 101, 102, 103, 104, 201, 202, 203, 204, 101 }), "19: 24-step mode with reset: A 1..4, B 1..4: " + list (seen));
    }
    {   // 20: "TRIG OUT 12: only at the 12th step"
        Rig r (mCont12); r.pressStartStop();
        bool ok = true; int lows = 0;
        const int n = (int) (24.0 * r.stepSeconds() * r.fs);
        for (int i = 0; i < n; ++i)
        {
            r.e.tick();
            const bool low = r.e.jackVolts (jTrigLast) < 2.5;
            if (low != (r.e.lamps().step == 11)) ok = false;
            if (low) ++lows;
        }
        check (ok && lows > 0, "20: trig out 12 is low during step 12 and at no other time");
    }
    {   // 21: STEP jack, a contact to ground; 22: START/STOP jack
        Rig r (mStep24); r.cable ("host.1", "step.in");
        r.run (0.05, 7.5); check (r.e.lamps().step == 11, "21: step jack open: no step");
        r.run (0.05, 0.0); check (r.e.lamps().step == 0, "21: step jack to ground steps once");
        r.run (0.2, 0.0);  check (r.e.lamps().step == 0, "21: held: no second step");
        r.run (0.05, 7.5); r.run (0.05, 0.0); check (r.e.lamps().step == 1, "21: and again");
        near (r.o.multiTrig, 0.0, 1e-9, "21: multiple trigger is low while the step contact is closed");
        Rig s (mCont12); s.cable ("host.1", "ss.in");
        s.run (0.02, 5.0); check (! s.e.isRunning(), "22: S/S jack high: stopped");
        s.run (0.02, 0.0); check (s.e.isRunning(), "22: S/S jack to ground starts");
        s.run (0.02, 5.0); s.run (0.02, 0.0); check (! s.e.isRunning(), "22: and stops");
    }
    {   // 23 to 25: the three clock speed jacks
        Rig base (mCont12); base.p.clock = 0.5f; base.set(); base.run (0.01);
        const double f0 = base.e.clockHz();
        near (f0, (7.5 / 2.201e6) / (0.22e-6 * 6.3), 0.01, "clock at the centre of the knob: 2.46 Hz from R115, C10 and the ramp's 6.3 V");
        Rig lin (mCont12); lin.p.clock = 0.5f; lin.set(); lin.cable ("host.1", "clock.lin");
        lin.run (0.01, 5.0); const double f5 = lin.e.clockHz();
        lin.run (0.01, 2.5); const double f25 = lin.e.clockHz();
        near (f5 / f25, 2.0, 1e-6, "23: LINEAR IN is linear");
        check (f5 > f25, "23: faster toward +5 V");
        Rig x2 (mCont12); x2.p.clock = 0.5f; x2.set(); x2.cable ("host.1", "clock.x2");
        x2.run (0.01, 1.0); near (x2.e.clockHz() / f0, 2.0, 0.04, "24: x2/VOLT doubles the speed per volt");
        x2.run (0.01, 3.0); near (x2.e.clockHz() / f0, 8.0, 0.4, "24: 3 V gives 8 times (owner's manual)");
        Rig d2 (mCont12); d2.p.clock = 0.5f; d2.set(); d2.cable ("host.1", "clock.div2");
        d2.run (0.01, 1.0); near (d2.e.clockHz() / f0, 0.5, 0.01, "25: /2/VOLT halves the speed per volt");
    }
    {   // 26: "CLOCK all the way counterclockwise: 10 sec to 40 sec"
        Rig r (mCont12); r.p.clock = 0.0f; r.set(); r.run (0.01);
        check (1.0 / r.e.clockHz() > 10.0 && 1.0 / r.e.clockHz() < 40.0, "26: slowest cycle between 10 and 40 s: " + std::to_string (1.0 / r.e.clockHz()));
        r.p.clock = 1.0f; r.set(); r.run (0.01);
        check (r.e.clockHz() > 50.0, "26: clockwise is faster");
        // the LED follows the ramp, running or not
        Rig l (mCont12); int on = 0;
        l.run (0.01);
        const int n = (int) (10.0 * l.stepSeconds() * l.fs);
        for (int i = 0; i < n; ++i) { l.e.tick(); if (l.e.lamps().clock) ++on; }
        near ((double) on / n, (6.1 - 4.09) / 6.3, 0.02, "clock LED lit for the top of the ramp, while stopped");
    }
    {   // 27: "The sum of IN 1 and IN 2 voltages should appear in the OUT voltage"
        Rig r (mCont12); r.cable ("host.1", "mix.in1"); r.cable ("host.2", "mix.in2");
        r.run (0.01, 1.25, -3.0); r.run (0.001, 1.25, -3.0);
        near (r.o.mix, -1.75, 1e-9, "27: mixer out is IN 1 + IN 2");
    }
}

// ---- Output check 28 to 39 ---------------------------------------------------------------------------
static void testVoltages()
{
    const auto step1 = [] (int mode, float knob, bool r5a, bool r5b, int presses)
    {
        Rig r (mode);
        r.p.a[0] = r.p.b[0] = r.p.c[0] = knob; r.p.range5A = r5a; r.p.range5B = r5b; r.set();
        for (int i = 0; i < presses; ++i) r.pressStep();
        r.run (0.02);
        return r.o;
    };
    auto o = step1 (mStep12, 1.0f, true, true, 1);
    check (o.a >= 4.90 && o.a <= 5.10, "28: A, 5 V range, knob right: +4.90 to +5.10 V");
    check (o.b >= 4.90 && o.b <= 5.10, "30: B, 5 V range");
    check (o.c >= 4.90 && o.c <= 5.10, "32: C, knob right");
    o = step1 (mStep12, 1.0f, false, false, 1);
    check (o.a >= 0.95 && o.a <= 1.05, "29: A, 1 V range: +0.95 to +1.05 V");
    check (o.b >= 0.95 && o.b <= 1.05, "31: B, 1 V range");
    near (o.a, 5.0 * 60.04 / 301.0, 0.002, "29: 1 V range is R173 75k across R165 301k");
    o = step1 (mStep24, 1.0f, true, true, 1);
    check (o.a >= 4.85 && o.a <= 5.15, "33: 24 steps, A jack at A 1: +4.85 to +5.15 V");
    o = step1 (mStep24, 1.0f, true, true, 13);
    check (o.a >= 4.85 && o.a <= 5.15, "34: 24 steps, A jack at B 1");
    o = step1 (mStep24, 0.0f, true, true, 1);
    check (o.a <= -4.85 && o.a >= -5.15, "35: 24 steps, A jack at A 1, knob left");
    o = step1 (mStep24, 0.0f, true, true, 13);
    check (o.a <= -4.85 && o.a >= -5.15, "36: 24 steps, A jack at B 1, knob left");
    o = step1 (mStep12, 0.0f, true, true, 1);
    check (o.a <= -4.90 && o.a >= -5.10, "38: A, knob left: -4.90 to -5.10 V");
    check (o.b <= -4.90 && o.b >= -5.10, "37: B, knob left");
    check (o.c >= -0.10 && o.c <= 0.10, "39: C, knob left: -0.10 to +0.10 V");
    o = step1 (mStep12, 0.5f, true, true, 1);
    near (o.a, 0.0, 1e-6, "knob at 0: 0 V");
}

// ---- Additions and robustness -----------------------------------------------------------------------
static void testAdditions()
{
    {   // semitone quantise, off by default
        Rig r (mStep12); r.p.a[0] = 0.5f + 0.0537f; r.set(); r.pressStep(); r.run (0.01);
        near (r.o.a, 0.537, 1e-4, "quantise off: the knob's own voltage");
        r.p.scale = 1; r.set(); r.run (0.01);
        near (r.o.a, 6.0 / 12.0, 1e-6, "quantise on: the nearest 1/12 V");
    }
    {   // host clock
        Rig r (mCont12); r.p.hostClock = true; r.p.hostClockHz = 8.0; r.set(); r.pressStartStop();
        const auto seen = r.watch (1.0);
        check (seen.size() == 8 || seen.size() == 9, "host clock: 8 steps a second");
    }
    {   // start gives step 1 at once, with a whole first step (the latch on gate Q)
        Rig r (mCont12); r.p.clock = 0.3f; r.set(); r.run (0.37 * r.stepSeconds());
        r.pressStartStop();
        check (r.e.lamps().step == 0, "start: step 1 at once");
        int n1 = 0; const int total = (int) (1.5 * r.stepSeconds() * r.fs);
        for (int i = 0; i < total; ++i) { r.e.tick(); if (r.e.lamps().step == 0) ++n1; }
        near ((n1 + 0.004 * r.fs) / r.fs, r.stepSeconds(), 0.01 * r.stepSeconds(), "start: step 1 has its full length");
    }
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {   // the same at every sample rate
        Rig r (mCont12, fs); r.p.portA = 0.6f; r.set();
        r.pressStartStop();
        const auto seen = r.watch (12.5 * r.stepSeconds());
        check (seen.size() == 13, "rate " + std::to_string ((int) fs) + ": 12 steps in 12 periods");
        near (1.0 / r.stepSeconds(), 2.4595 * std::exp2 (Engine::kOctPerVolt * Engine::kClockKnobGain * 0.7 * 7.5), 0.05, "rate " + std::to_string ((int) fs) + ": same clock");
        Rig s (mStep12, fs); s.p.portA = 0.6f; s.set(); s.pressStep(); s.run (2.0);
        s.e.setStepButton (true); s.run (0.0116 + 0.05);
        near (s.o.a, -5.0 + 10.0 * (1.0 - std::exp (-0.05 / ((1e3 + 2e6 * taperA (0.6)) * 0.22e-6))), 0.12, "rate " + std::to_string ((int) fs) + ": same portamento");
        bool finite = true;
        for (int i = 0; i < 20000; ++i) { const auto o = r.e.tick (1e9, -1e9); if (! std::isfinite (o.a + o.b + o.c + o.mix + o.multiTrig)) finite = false; }
        check (finite, "rate " + std::to_string ((int) fs) + ": finite");
    }
    {   // factory programs load and run
        for (const auto& p : factoryPresets())
        {
            Engine e; e.prepare (48000.0); e.setParams (p.params); e.setPatch (p.patch);
            bool finite = true;
            e.start();
            int pulses = 0; bool low = false;
            for (int i = 0; i < 48000 * 4; ++i)
            {
                const auto o = e.tick();
                if (! std::isfinite (o.a + o.b + o.c)) finite = false;
                const bool l = o.multiTrig < 2.5; if (l && ! low) ++pulses; low = l;
            }
            check (finite, std::string ("program ") + p.name);
            if (! isManual (p.params.mode)) check (pulses >= 2, std::string ("program ") + p.name + " plays (" + std::to_string (pulses) + " notes in 4 s)");
            check (p.patch.count <= kMaxCables && std::string (p.group).size() > 0, std::string ("program ") + p.name + " has a group");
        }
        check (factoryPresets().size() >= 20, "factory programs");
    }
}


// ---- Rear panel: what the unit never had ------------------------------------------------------------
// Edges of the multiple trigger and the voltage on A at each, over a time.
struct Notes { int pulses = 0; std::vector<double> a; };
static Notes notes (Rig& r, double seconds)
{
    Notes n; bool low = false; int settle = -1;   // A is read 2 ms into the note, past its own slew
    const int total = (int) (seconds * r.fs);
    for (int i = 0; i < total; ++i)
    {
        r.o = r.e.tick();
        const bool l = r.o.multiTrig < 2.5;
        if (l && ! low) { ++n.pulses; settle = (int) (0.002 * r.fs); }
        if (settle >= 0 && settle-- == 0) n.a.push_back (r.o.a);
        low = l;
    }
    return n;
}

static void testAssist()
{
    {   // scales: masks, nearest note, scale steps
        check (scaleMask (2, 0) == 0b101010110101, "C major");
        check (scaleMask (2, 2) == 0b101011010110, "D major is C major two up");
        check (nearestInScale (scaleMask (2, 0), 1.0) == 0, "C# in C major: a tie goes down to C");
        check (nearestInScale (scaleMask (2, 0), 1.6) == 2, "C# and a bit: D");
        check (nearestInScale (scaleMask (2, 0), -1.2) == -1, "below C: B");
        check (nearestInScale (scaleMask (10, 9), 4.4) == 4, "A minor pentatonic: E");
        check (scaleStep (scaleMask (2, 0), 4, 1) == 5 && scaleStep (scaleMask (2, 0), 0, -1) == -1, "a scale step up from E is F, down from C is B");
        for (int i = 1; i < kNumScales; ++i) check (scale (i).mask & 1, std::string (scale (i).name) + " holds its key");
    }
    {   // a scale on A: every note of a sweep lands in it; off on B by choice
        Rig r (mCont12);
        for (int i = 0; i < kSteps; ++i) { r.p.a[i] = 0.5f + 0.017f * (float) i; r.p.b[i] = 0.5137f + 0.017f * (float) i; }
        r.p.scale = 10; r.p.key = 9; r.p.scaleB = false; r.set(); r.pressStartStop();
        const auto n = notes (r, 12.0 * r.stepSeconds());
        bool inScale = true;
        for (double v : n.a) inScale = inScale && sq10::inScale (scaleMask (10, 9), (int) std::lround (v * 12.0)) && std::fabs (v * 12.0 - std::lround (v * 12.0)) < 0.01;
        std::string got; for (double v : n.a) got += std::to_string (v * 12.0) + " ";
        check (inScale && n.a.size() >= 11, "A minor pentatonic: A plays only its notes (" + got + ")");
        check (std::fabs (r.o.b * 12.0 - std::lround (r.o.b * 12.0)) > 1e-3, "scale off on B: B as the knob");
    }
    {   // transpose, after the scale
        Rig r (mStep12); r.p.a[11] = 0.5f; r.p.scale = 2; r.p.transposeA = 3.0 / 12.0; r.set(); r.run (0.01);
        near (r.o.a, 0.25, 1e-6, "transpose: +3 semitones after the scale");
    }
    {   // jump to a step, restart
        Rig r (mCont12); r.set(); r.pressStartStop(); r.run (2.5 * r.stepSeconds());
        r.e.jumpTo (6); r.run (0.001);
        check (r.e.lamps().step == 6, "jump: step 7");
        r.e.restart(); r.run (0.001);
        check (r.e.lamps().step == 0 && r.e.isRunning(), "restart: step 1, running");
        Rig s (mCont24); s.set(); s.e.jumpTo (3, false); s.run (0.001);
        check (s.e.lamps().step == 3 && s.e.lamps().b && s.e.isRunning(), "jump, 24 steps: row B step 4, starts");
    }
    {   // rows of their own length and speed
        Rig r (mCont12);
        for (int i = 0; i < kSteps; ++i) r.p.a[i] = knobForSemitone (i);
        r.p.length[0] = 3; r.set(); r.pressStartStop();
        const auto n = notes (r, 9.0 * r.stepSeconds());
        std::string got; for (double v : n.a) got += std::to_string (std::lround (v * 12.0)) + " ";
        check (got.rfind ("0 1 2 0 1 2 0 1 2", 0) == 0, "length 3 on A: 0 1 2 0 1 2 ... (" + got + ")");
        Rig d (mCont12);
        for (int i = 0; i < kSteps; ++i) d.p.a[i] = knobForSemitone (i);
        d.p.divide[0] = 2; d.set(); d.pressStartStop();
        const auto m = notes (d, 6.0 * d.stepSeconds());
        got.clear(); for (double v : m.a) got += std::to_string (std::lround (v * 12.0)) + " ";
        check (got.rfind ("0 0 1 1 2 2", 0) == 0, "divide 2 on A: each step twice (" + got + ")");
    }
    {   // swing: the first step of a pair longer, the pair as long as two plain steps
        Rig r (mCont12); r.p.hostClock = true; r.p.hostClockHz = 8.0; r.p.swing = 0.5f; r.set(); r.pressStartStop();
        std::vector<int> starts; int last = -1;
        for (int i = 0; i < (int) (1.2 * r.fs); ++i) { r.e.tick(); const int st = r.e.lamps().step; if (st != last) { starts.push_back (i); last = st; } }
        const double first = (starts[2] - starts[1]) / r.fs, second = (starts[3] - starts[2]) / r.fs;
        near (first, 0.125 * 0.5, 0.002, "swing 75%: step 2, the second of its pair, is short");
        near (second, 0.125 * 1.5, 0.002, "swing 75%: step 3, the first of the next pair, is long");
    }
    {   // ratchets, chance, gate
        Rig r (mCont12); for (auto& s : r.p.step) s.ratchet = 3; r.set(); r.pressStartStop();
        const auto n = notes (r, 12.0 * r.stepSeconds());
        check (std::abs (n.pulses - 36) <= 2, "ratchet 3: three triggers a step (" + std::to_string (n.pulses) + ")");
        Rig c (mCont12); for (auto& s : c.p.step) s.chance = 0; c.set(); c.pressStartStop();
        const auto m = notes (c, 12.0 * c.stepSeconds());
        check (m.pulses <= 1, "chance 0: silent (" + std::to_string (m.pulses) + ")");
        Rig h (mCont12); for (auto& s : h.p.step) s.chance = 50; h.set(); h.pressStartStop();
        const auto q = notes (h, 200.0 * h.stepSeconds());
        check (q.pulses > 70 && q.pulses < 130, "chance 50: about half (" + std::to_string (q.pulses) + " of 200)");
        Rig g (mCont12); for (auto& s : g.p.step) s.gate = 20; g.set(); g.pressStartStop(); g.run (0.5 * g.stepSeconds());
        int low = 0; const int total = (int) (10.0 * g.stepSeconds() * g.fs);
        for (int i = 0; i < total; ++i) if (g.e.tick().multiTrig < 2.5) ++low;
        near ((double) low / total, 0.2, 0.02, "gate 20%: the trigger is low a fifth of the step");
    }
    {   // slide: a step marked so glides in, others jump as the hardware does
        Rig r (mStep12); r.p.a[0] = 0.0f; r.p.a[1] = 1.0f; r.p.step[1].slide = true; r.set();
        r.pressStep(); r.run (0.2);
        r.e.setStepButton (true); r.run (0.0116 + 0.03);
        check (r.o.a > -4.0 && r.o.a < 4.0, "slide: still on its way 30 ms in");
        r.run (0.5); near (r.o.a, 5.0, 0.01, "slide: arrives");
    }
    {   // row tools and mutation
        Random rng; float k[kSteps]; for (int i = 0; i < kSteps; ++i) k[i] = (float) i / 11.0f;
        applyRowTool (rotateRight, 0, k, kSteps, 0, rng);
        check (k[0] == 1.0f && k[1] == 0.0f, "rotate right");
        applyRowTool (rotateLeft, 0, k, kSteps, 0, rng); applyRowTool (reverse, 0, k, kSteps, 0, rng);
        check (k[0] == 1.0f && k[11] == 0.0f, "reverse");
        applyRowTool (randomise, 0, k, kSteps, scaleMask (2, 0), rng);
        bool ok = true; for (float v : k) { const double s = voltsForKnob (0, v) * 12.0; ok = ok && std::fabs (s - std::lround (s)) < 1e-3 && inScale (scaleMask (2, 0), (int) std::lround (s)); }
        check (ok, "dice in C major: only its notes");
        const int moved = mutateRow (k, kSteps, scaleMask (2, 0), 1.0, rng);
        ok = true; for (float v : k) ok = ok && inScale (scaleMask (2, 0), (int) std::lround (voltsForKnob (0, v) * 12.0));
        check (moved >= 6 && ok, "mutation moves within the scale");
    }
    {   // the end of a pass is reported once, at step 1
        Rig r (mCont12); r.set(); r.pressStartStop(); r.e.takeWrapped();
        int wraps = 0; for (int i = 0; i < (int) (24.5 * r.stepSeconds() * r.fs); ++i) { r.e.tick(); if (r.e.takeWrapped()) ++wraps; }
        check (wraps == 2, "two passes in 24 steps (" + std::to_string (wraps) + ")");
    }
}

int main()
{
    testModes();
    testOutputs();
    testControls();
    testVoltages();
    testAdditions();
    testAssist();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
