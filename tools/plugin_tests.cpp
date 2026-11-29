// Tests of the plugin shell (ctest): the voltages as audio, the side-chain, the host's transport and tempo,
// MIDI in and out, state, programs, the editor.
#include "../plugin/PluginEditor.h"

#include <set>

static int failures = 0, checks = 0;
static void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok) { ++failures; std::printf ("FAIL  %s\n", what.toRawUTF8()); }
}

struct Transport : juce::AudioPlayHead
{
    bool playing = false; double bpm = 120.0, ppq = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (playing); info.setBpm (bpm); info.setPpqPosition (ppq);
        return info;
    }
};

struct Host
{
    Sq10Processor p;
    Transport transport;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midiOut;
    double fs; int block;
    std::function<void (juce::AudioBuffer<float>&, int)> feed;   // fills the side-chain; gets the samples done so far
    int done = 0;

    Host (double rate = 48000.0, int blockSize = 256, bool sideChain = false, bool out4 = false) : fs (rate), block (blockSize)
    {
        if (out4)
        {
            auto layout = p.getBusesLayout();
            layout.outputBuses.getReference (3) = juce::AudioChannelSet::stereo();
            check (p.setBusesLayout (layout), "Out 4 can be switched on");
        }
        if (sideChain)
        {
            auto layout = p.getBusesLayout();
            layout.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
            check (p.setBusesLayout (layout), "the side-chain input can be switched on");
        }
        p.setPlayHead (&transport);
        p.setRateAndBufferSizeDetails (rate, blockSize);
        p.prepareToPlay (rate, blockSize);
        buffer.setSize (juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), blockSize);
    }
    // Runs for a time. `each` sees every output sample: (channel values, sample index).
    void run (double seconds, juce::MidiBuffer first = {}, const std::function<void (const float*, int)>& each = {})
    {
        const int end = done + (int) (seconds * fs);
        while (done < end)
        {
            buffer.clear();
            if (feed) feed (buffer, done);
            p.processBlock (buffer, first);
            for (const auto meta : first) midiOut.addEvent (meta.getMessage(), done + meta.samplePosition);
            first.clear();
            float v[Sq10Processor::kNumOutChannels] = {};
            for (int i = 0; i < block; ++i)
            {
                for (int c = 0; c < juce::jmin (Sq10Processor::kNumOutChannels, p.getTotalNumOutputChannels()); ++c) v[c] = buffer.getSample (c, i);
                if (each) each (v, done + i);
            }
            done += block;
            if (transport.playing) transport.ppq += (double) block / fs * transport.bpm / 60.0;
        }
    }
    static juce::MidiBuffer one (const juce::MidiMessage& m) { juce::MidiBuffer b; b.addEvent (m, 0); return b; }
    int step() const { const int l = p.lamps.load() & 0xfff; for (int i = 0; i < 12; ++i) if (l == (1 << i)) return i + 1; return 0; }
    bool running() const { return (p.lamps.load() & (1 << 15)) != 0; }
    void press (const char* key) { set (key, 1.0f); run (0.05); set (key, 0.0f); run (0.05); }
    void set (const juce::String& id, float value)
    {
        auto* q = p.apvts.getParameter (id);
        q->setValueNotifyingHost (q->convertTo0to1 (value));
    }
    float get (const juce::String& id) const { return p.apvts.getRawParameterValue (id)->load(); }
};

// Falling edges of the multiple trigger (channel 1) while running.
struct Edges
{
    int count = 0; bool low = false; float minimum = 10.0f, maximum = -10.0f; bool finite = true;
    std::function<void (const float*, int)> watch()
    {
        return [this] (const float* v, int)
        {
            for (int c = 0; c < Sq10Processor::kNumOutChannels; ++c) if (! std::isfinite (v[c])) finite = false;
            const bool l = v[1] < 0.6f;
            if (l && ! low) ++count;
            low = l; minimum = juce::jmin (minimum, v[1]); maximum = juce::jmax (maximum, v[1]);
        };
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    {
        // ---- the voltages as audio: 4 V is full scale
        Host h;
        h.p.setCurrentProgram (0);
        h.set (ids::mode, (float) sq10::mCont12);
        for (int i = 0; i < 12; ++i) h.set (ids::stepKnob (0, i), sq10::knobForVolts (i % 2 == 0 ? 2.0 : -1.0));
        h.set (ids::stepKnob (1, 0), sq10::knobForVolts (3.0)); h.set (ids::stepKnob (2, 0), 0.4f);
        h.set (ids::clock, 0.7f); h.set (ids::duty, 0.5f);
        float a = 9.0f, trig = 0.0f, gate = 9.0f;
        h.run (0.3, {}, [&] (const float* v, int) { a = v[0]; trig = v[1]; gate = v[5]; });
        check (! h.running() && std::abs (a) < 1e-4f, "stopped: channel A is at 0 V");
        check (std::abs (trig - 1.25f) < 0.01f && std::abs (gate) < 0.01f, "stopped: the trigger rests at +5 V, the gate at 0 V");
        h.press (ids::startStop);
        check (h.running(), "START/STOP starts the sequence");
        Edges e; float seenA[2] = { 0, 0 }, seenB = 0, seenC = 0, gateHigh = 0;
        h.run (2.0, {}, [&, w = e.watch()] (const float* v, int)
        {
            w (v, 0);
            if (h.step() == 1 && v[1] < 0.3f) { seenA[0] = v[0]; seenB = v[2]; seenC = v[3]; gateHigh = v[5]; }
            if (h.step() == 2 && v[1] < 0.3f) seenA[1] = v[0];
        });
        check (e.finite && e.count > 5, "running: the multiple trigger pulses");
        check (std::abs (e.minimum) < 0.02f && std::abs (e.maximum - 1.25f) < 0.02f, "the trigger swings between ground and +5 V");
        check (std::abs (seenA[0] - 0.5f) < 0.01f && std::abs (seenA[1] + 0.25f) < 0.01f, "channel A: +2 V is 0.5, -1 V is -0.25");
        check (std::abs (seenB - 0.75f) < 0.01f && std::abs (seenC - 0.5f) < 0.01f, "channels B and C on the second output pair");
        check (std::abs (gateHigh - 1.25f) < 0.02f, "the gate is the trigger turned over");
        check (std::abs (h.p.voltsA.load()) < 5.01f && h.p.clockHz.load() > 1.0f, "the editor's readings");
        h.set (ids::fullScale, 1.0f);
        float peakA = 0.0f;
        h.run (1.0, {}, [&] (const float* v, int) { peakA = juce::jmax (peakA, v[0]); });
        check (std::abs (peakA - 0.2f) < 0.01f, "10 V for full scale: +2 V is 0.2");
        h.set (ids::fullScale, 0.0f);
        h.press (ids::startStop);
        check (! h.running(), "START/STOP stops it");
    }
    {
        // ---- the mixer output and a cable through the processor
        Host h;
        h.p.setCurrentProgram (0);
        sq10::Patch patch; patch.add (sq10::jCOut, sq10::jMixIn1, 0);
        h.p.setPatch (patch);
        h.set (ids::mode, (float) sq10::mStep12);
        for (int i = 0; i < 12; ++i) h.set (ids::stepKnob (2, i), 0.5f);
        float mix = 0.0f;
        h.run (0.2, {}, [&] (const float* v, int) { mix = v[4]; });
        check (std::abs (mix - 0.625f) < 0.01f, "C into the mixer: 2.5 V at the mixer output");
    }
    {
        // ---- the side-chain: a voltage from the host presses STEP, another resets
        Host h (48000.0, 256, true);
        check (h.p.getTotalNumInputChannels() == 2, "two side-chain channels");
        h.p.setCurrentProgram (0);
        sq10::Patch patch; patch.add (sq10::jHost1, sq10::jStep, 0); patch.add (sq10::jHost2, sq10::jReset, 1);
        h.p.setPatch (patch);
        h.set (ids::mode, (float) sq10::mStep12);
        h.feed = [] (juce::AudioBuffer<float>& b, int) { for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 1.25f); };
        h.run (0.1);
        const int start = h.step();
        // STEP is a contact to ground: the line rests high, a low pulse of 50 ms every 200 ms
        h.feed = [] (juce::AudioBuffer<float>& b, int done)
        {
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const int n = (done + i) % 9600;
                b.setSample (0, i, n < 2400 ? 0.0f : 1.25f);
                b.setSample (1, i, 0.0f);
            }
        };
        h.run (0.6);
        check (start == 12 && h.step() == 3, "three pulses on side-chain L step three times (step " + juce::String (h.step()) + ")");
        h.feed = [] (juce::AudioBuffer<float>& b, int) { for (int i = 0; i < b.getNumSamples(); ++i) { b.setSample (0, i, 1.25f); b.setSample (1, i, 1.25f); } };
        h.run (0.1);
        check (h.step() == 1, "+5 V on side-chain R resets to step 1");
    }
    {
        // ---- MIDI: a note presses STEP; notes out follow channel A
        Host h;
        h.p.setCurrentProgram (0);
        h.set (ids::mode, (float) sq10::mStep12);
        h.run (0.1);
        const int first = h.step();   // 12: the counter rests on its last step, so the first press gives step 1
        auto after = [first] (int presses) { return (first - 1 + presses) % 12 + 1; };
        h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100)));
        check (first == 12 && h.step() == first, "MIDI does nothing until it is switched on");
        h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 60)));
        h.set (ids::midiKeys, (float) ids::keysStep);
        for (int n = 0; n < 3; ++n)
        {
            h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 60 + n, (juce::uint8) 100)));
            h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 60 + n)));
        }
        check (h.step() == after (3), "three notes step three times");
        h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 40, (juce::uint8) 100)));
        h.run (0.05, Host::one (juce::MidiMessage::allNotesOff (1)));
        h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 41, (juce::uint8) 100)));
        h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 41)));
        check (h.step() == after (5), "all notes off lets go of the key");
        h.set (ids::midiKeys, 0.0f);

        h.set (ids::mode, (float) sq10::mCont12);
        for (int i = 0; i < 12; ++i) h.set (ids::stepKnob (0, i), sq10::knobForSemitone (i));
        h.set (ids::clock, 0.75f);
        h.run (0.1); h.midiOut.clear();
        h.press (ids::startStop);
        h.run (3.0);
        check (h.midiOut.isEmpty(), "no MIDI out until it is switched on");
        h.set (ids::midiOut, 1.0f);
        h.run (4.0);
        int on = 0, off = 0, wrong = 0, last = -1;
        for (const auto meta : h.midiOut)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) { ++on; if (m.getNoteNumber() < 60 || m.getNoteNumber() > 71) ++wrong; if (last >= 0 && m.getNoteNumber() != (last - 60 + 1) % 12 + 60) ++wrong; last = m.getNoteNumber(); }
            else if (m.isNoteOff()) ++off;
        }
        check (on > 10 && std::abs (on - off) <= 1 && wrong == 0, "MIDI out: a chromatic octave from C3, every note ended (" + juce::String (on) + " on, " + juce::String (wrong) + " wrong)");
        h.midiOut.clear();
        h.set (ids::midiOut, 0.0f);
        h.run (0.5);
        int danglingOff = 0; for (const auto meta : h.midiOut) if (meta.getMessage().isNoteOff()) ++danglingOff;
        check (danglingOff <= 1 && h.midiOut.getNumEvents() <= 1, "switching MIDI out off ends the sounding note and sends nothing more");
    }
    {
        // ---- the host: transport and tempo
        Host h;
        h.p.setCurrentProgram (0);
        h.set (ids::mode, (float) sq10::mCont12);
        h.transport.playing = true; h.run (0.2);
        check (! h.running(), "the host's transport does nothing until it is switched on");
        h.transport.playing = false; h.run (0.1);
        h.set (ids::transport, 1.0f); h.set (ids::tempoLock, 6.0f);   // 1/16
        h.transport.ppq = 0.0; h.transport.playing = true;
        Edges e; int firstEdge = -1; const int t0 = h.done;
        h.run (2.0, {}, [&, w = e.watch()] (const float* v, int n) { const int before = e.count; w (v, n); if (before == 0 && e.count == 1) firstEdge = n - t0; });
        check (h.running(), "host play starts the sequence");
        check (e.count == 16, "120 bpm, 1/16: sixteen steps in two seconds (" + juce::String (e.count) + ")");
        check (firstEdge >= 0 && firstEdge < 96, "the first step starts with the bar (" + juce::String (firstEdge) + " samples)");
        h.transport.bpm = 90.0;
        Edges slow; h.run (2.0, {}, slow.watch());
        check (slow.count == 12, "90 bpm: twelve steps in two seconds (" + juce::String (slow.count) + ")");
        h.transport.playing = false; h.run (0.1);
        check (! h.running(), "host stop stops it");
        // started in the middle of a step: waits for the next one
        h.transport.bpm = 120.0; h.transport.ppq = 4.1; h.transport.playing = true;
        Edges late; int lateEdge = -1; const int t1 = h.done;
        h.run (1.0, {}, [&, w = late.watch()] (const float* v, int n) { const int before = late.count; w (v, n); if (before == 0 && late.count == 1) lateEdge = n - t1; });
        const int expected = (int) (0.15 * 0.5 * 48000.0);   // 4.25 is the next sixteenth
        check (std::abs (lateEdge - expected) < 400, "play from the middle of a step waits for the next sixteenth (" + juce::String (lateEdge) + " vs " + juce::String (expected) + ")");
        h.transport.playing = false; h.run (0.1);
    }
    {
        // ---- rates and block sizes: finite, the same step length
        for (double fs : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int block : { 1, 16, 512, 4096 })
            {
                Host h (fs, block);
                h.p.setCurrentProgram (0);
                h.set (ids::mode, (float) sq10::mCont12);
                h.set (ids::clock, 0.8f);
                h.press (ids::startStop);
                Edges e;
                h.run (block == 1 ? 0.5 : 2.0, {}, e.watch());
                const double hz = h.p.clockHz.load(), expected = hz * (block == 1 ? 0.5 : 2.0);
                check (e.finite && std::abs (e.count - expected) < 2.5 + expected * 0.05 * (block == 4096 ? 4.0 : 1.0),
                       "steps at " + juce::String (fs) + " / " + juce::String (block) + " (" + juce::String (e.count) + " of " + juce::String (expected, 1) + ")");
            }
    }
    {
        // ---- every program through the processor
        Host h;
        check (h.p.getNumPrograms() == (int) sq10::factoryPresets().size() && h.p.getNumPrograms() >= 4, "programs listed for the host");
        h.set (ids::midiOut, 1.0f); h.set (ids::tempoLock, 2.0f); h.set (ids::fullScale, 1.0f);
        for (int i = 0; i < h.p.getNumPrograms(); ++i)
        {
            h.p.setCurrentProgram (i);
            check (h.p.getPatch() == sq10::factoryPresets()[(size_t) i].patch, "cables of " + h.p.getProgramName (i));
            check (h.get (ids::startStop) < 0.5f && h.get (ids::step) < 0.5f, h.p.getProgramName (i) + ": no key held");
            Edges e; h.run (0.3, {}, e.watch());
            check (e.finite, h.p.getProgramName (i) + " runs");
        }
        check (h.get (ids::midiOut) > 0.5f && juce::roundToInt (h.get (ids::tempoLock)) == 2 && juce::roundToInt (h.get (ids::fullScale)) == 1,
               "program recall keeps the instrument settings");
        // a program with patterns, step data and a chain over a row of 8: patterns change every 8 steps
        const auto& all = sq10::factoryPresets();
        for (int i = 0; i < (int) all.size(); ++i)
            if (juce::String (all[(size_t) i].name) == "Call, answer, fill")
            {
                h.set (ids::tempoLock, 0.0f);
                h.p.setCurrentProgram (i);
                h.p.applyAudioEdits();
                check (h.p.getPattern (1).step[7].ratchet == 4 && h.p.getStep (4).chance == 0 && juce::roundToInt (h.get (ids::chain)) == 1, "program: patterns, steps and chain loaded");
                h.set (ids::clock, 0.7f); h.press (ids::startStop);
                int switches = 0, last = h.p.currentPattern(), steps = 0, lastStep = h.step();
                for (int t = 0; t < 400; ++t)
                {
                    h.run (0.01); h.p.applyAudioEdits();
                    if (h.step() != lastStep && h.step() != 0) { ++steps; lastStep = h.step(); }
                    if (h.p.currentPattern() != last) { ++switches; last = h.p.currentPattern(); }
                }
                check (switches >= 5 && std::abs (steps - 8 * switches) <= 8, "chain over 8 steps: " + juce::String (switches) + " switches in " + juce::String (steps) + " steps");
            }
    }
    {
        // ---- state
        Host a;
        a.p.setCurrentProgram (2);
        a.set (ids::stepKnob (1, 7), 0.33f);
        a.set (ids::mode, (float) sq10::mOnce24);
        a.set (ids::rangeA, 0.0f); a.set (ids::scale, 3.0f); a.set (ids::tempoLock, 3.0f);
        a.set (ids::startStop, 1.0f);
        auto patch = a.p.getPatch(); if (patch.count > 0) patch.remove (0); patch.add (sq10::jTrig1 + 4, sq10::jReset, 3);
        a.p.setPatch (patch);
        a.p.editorWidth.store (930);
        juce::MemoryBlock state; a.p.getStateInformation (state);

        Host b;
        b.p.setStateInformation (state.getData(), (int) state.getSize());
        check (b.p.getCurrentProgram() == 2, "state: program");
        check (std::abs (b.get (ids::stepKnob (1, 7)) - 0.33f) < 1e-5f, "state: knob");
        check (juce::roundToInt (b.get (ids::mode)) == sq10::mOnce24 && b.get (ids::rangeA) < 0.5f && juce::roundToInt (b.get (ids::scale)) == 3 && juce::roundToInt (b.get (ids::tempoLock)) == 3, "state: switches and settings");
        check (b.p.getPatch() == patch, "state: cables");
        check (b.p.editorWidth.load() == 930, "state: editor size");
        check (b.get (ids::startStop) < 0.5f, "state: a held key is not saved");
        check (b.p.undoName().isEmpty(), "state: a loaded project starts with no undo");
        b.p.apvts.getParameter (ids::morphOn)->setValueNotifyingHost (0.61f);
        b.p.apvts.getParameter (ids::rangeA)->setValueNotifyingHost (0.2446f);
        b.p.setStateInformation (state.getData(), (int) state.getSize());
        check (b.p.apvts.getParameter (ids::morphOn)->getValue() == 0.0f && b.p.apvts.getParameter (ids::rangeA)->getValue() == 0.0f, "state: switches restored exactly");
        juce::MemoryBlock again; b.p.getStateInformation (again);
        check (again.getSize() == state.getSize(), "state: round trip is stable");

        // junk, empty and damaged state
        b.p.setStateInformation (nullptr, 0);
        const char junk[] = "this is not a state";
        b.p.setStateInformation (junk, (int) sizeof (junk));
        juce::MemoryBlock damaged (state);
        for (size_t i = 0; i < damaged.getSize(); i += 7) static_cast<char*> (damaged.getData())[i] ^= 0x55;
        b.p.setStateInformation (damaged.getData(), (int) damaged.getSize());
        Edges e; b.run (0.1, {}, e.watch());
        check (e.finite && b.p.getPatch() == patch, "junk state is ignored");

        // a state with cables that name unknown jacks, and values out of range
        juce::XmlElement xml ("state");
        xml.setAttribute ("stateVersion", 1); xml.setAttribute ("program", 9999); xml.setAttribute ("editorWidth", 99999);
        xml.setAttribute ("cables", "a.out>nowhere:1;a.out>mix.in1:99;b.out>mix.in1:0;b.out>mix.in2:0;mix.in1>mix.in2:0");
        juce::MemoryBlock odd; juce::AudioProcessor::copyXmlToBinary (xml, odd);
        b.p.setStateInformation (odd.getData(), (int) odd.getSize());
        check (b.p.getCurrentProgram() < b.p.getNumPrograms() && b.p.editorWidth.load() <= 3200, "state: out-of-range values are clamped");
        check (b.p.getPatch().count == 2, "state: unknown jacks, doubly used jacks and input-to-input cables are dropped (" + juce::String (b.p.getPatch().count) + ")");
    }
    {
        // ---- cables: one plug per jack, undo, two instances apart
        Host a, b;
        a.p.setCurrentProgram (1); b.p.setCurrentProgram (1);
        const auto before = a.p.getPatch();
        check (before.count > 0, "the second program has a cable");
        a.p.setPatch (sq10::Patch());
        check (a.p.getPatch().count == 0 && b.p.getPatch() == before, "two instances keep their own cables");
        a.p.undo();
        check (a.p.getPatch() == before, "undo brings the cables back");
        check (Sq10Processor::patchFromString (Sq10Processor::patchToString (before)) == before, "cables to text and back");
    }
    {
        // ---- user programs: saved, listed, loaded; the instrument settings are not in them
        Host h;
        const juce::String name ("plugin_tests temporary");
        h.p.setCurrentProgram (1);
        h.set (ids::stepKnob (0, 3), 0.77f);
        const auto patch = h.p.getPatch();
        check (h.p.saveUserPreset (name) && Sq10Processor::userPresetNames().contains (name), "user program saved");
        h.p.setCurrentProgram (0);
        h.set (ids::midiOut, 1.0f);
        check (h.p.loadUserPreset (name), "user program loaded");
        check (std::abs (h.get (ids::stepKnob (0, 3)) - 0.77f) < 1e-5f && h.p.getPatch() == patch, "user program restores knobs and cables");
        check (h.get (ids::midiOut) > 0.5f, "user program keeps the instrument settings");
        check (h.p.deleteUserPreset (name) && ! Sq10Processor::userPresetNames().contains (name), "user program deleted");
    }
    {
        // ---- MIDI keys: transpose, hold, jump, step record; pattern keys
        Host h;
        h.p.setCurrentProgram (0);
        h.set (ids::mode, (float) sq10::mCont12);
        for (int i = 0; i < 12; ++i) h.set (ids::stepKnob (0, i), 0.5f);
        h.set (ids::clock, 0.6f);
        h.set (ids::midiKeys, (float) ids::keysTranspose);
        h.press (ids::startStop);
        h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100)));
        float a = 0; h.run (0.1, {}, [&] (const float* v, int) { a = v[0]; });
        check (std::abs (a - 0.25f * 4.0f / 12.0f) < 1e-3f, "transpose: E3 moves A up 4 semitones");
        h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 64)));
        h.run (0.1, {}, [&] (const float* v, int) { a = v[0]; });
        check (std::abs (a - 0.25f * 4.0f / 12.0f) < 1e-3f, "transpose: it stays after the key comes up");
        h.press (ids::startStop);

        h.set (ids::midiKeys, (float) ids::keysHold);
        h.run (0.05);
        check (! h.running(), "hold: stopped");
        h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 55, (juce::uint8) 100)));
        check (h.running() && h.step() == 1, "hold: a key starts at step 1");
        h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 55)));
        check (! h.running(), "hold: letting go stops");

        h.set (ids::midiKeys, (float) ids::keysJump);
        h.run (0.02, Host::one (juce::MidiMessage::noteOn (1, 65, (juce::uint8) 100)));
        check (h.running() && h.step() == 6, "jump: F3 is step 6");

        h.press (ids::startStop);
        h.set (ids::midiKeys, (float) ids::keysRecord);
        h.run (0.02);
        check (h.p.recordStep.load() == 0, "step record: starts at step 1");
        h.run (0.02, Host::one (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 127)));
        h.run (0.02, Host::one (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 64)));
        h.run (0.02, Host::one (juce::MidiMessage::controllerEvent (1, 64, 127)));
        h.run (0.02, Host::one (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100)));
        h.p.applyAudioEdits();
        check (std::abs (h.get (ids::stepKnob (0, 0)) - sq10::knobForSemitone (2)) < 1e-5f && std::abs (h.get (ids::stepKnob (0, 1)) - sq10::knobForSemitone (7)) < 1e-5f
               && std::abs (h.get (ids::stepKnob (0, 3)) - sq10::knobForSemitone (-12)) < 1e-5f && std::abs (h.get (ids::stepKnob (0, 2)) - 0.5f) < 1e-5f,
               "step record: D3, G3, the pedal skips, C2");
        check (std::abs (h.get (ids::stepKnob (2, 0)) - 1.0f) < 1e-5f && h.p.recordStep.load() == 4, "step record: velocity to C; next is step 5");
        h.set (ids::midiKeys, 0.0f);
    }
    {
        // ---- patterns: switching keeps each pattern's knobs and steps; chain; pattern keys; state
        Host h;
        h.p.setCurrentProgram (0);
        h.set (ids::stepKnob (0, 0), 0.9f);
        auto st = h.p.getStep (2); st.ratchet = 3; h.p.setStep (2, st);
        h.run (0.02);
        h.set (ids::pattern, 2.0f); h.run (0.02); h.p.applyAudioEdits();
        check (h.p.currentPattern() == 1 && std::abs (h.get (ids::stepKnob (0, 0)) - 0.5f) < 1e-5f && h.p.getStep (2).ratchet == 1, "pattern 2: its own knobs and steps");
        h.set (ids::stepKnob (0, 0), 0.1f); h.run (0.02);
        h.set (ids::pattern, 1.0f); h.run (0.02); h.p.applyAudioEdits();
        check (std::abs (h.get (ids::stepKnob (0, 0)) - 0.9f) < 1e-5f && h.p.getStep (2).ratchet == 3, "pattern 1 again: as it was left");
        check (std::abs (h.p.getPattern (1).knob[0] - 0.1f) < 1e-5f, "pattern 2 kept its edit");

        juce::MemoryBlock state; h.p.storeSnapshot (0); h.p.getStateInformation (state);
        Host b; b.p.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (b.p.getPattern (1).knob[0] - 0.1f) < 1e-4f && b.p.getStep (2).ratchet == 3 && b.p.hasSnapshot (0) && ! b.p.hasSnapshot (1), "state: patterns, steps and snapshots");

        h.set (ids::mode, (float) sq10::mCont12); h.set (ids::clock, 0.9f); h.set (ids::chain, 1.0f);
        h.press (ids::startStop);
        std::set<int> seen;
        for (int i = 0; i < 60; ++i) { h.run (0.05); h.p.applyAudioEdits(); seen.insert (h.p.currentPattern()); }
        check (seen.size() == 2 && juce::roundToInt (h.get (ids::pattern)) == h.p.currentPattern() + 1, "chain 1-2: both patterns play, the parameter follows");
        h.set (ids::chain, 0.0f); h.set (ids::patternKeys, 1.0f);
        h.run (0.02, Host::one (juce::MidiMessage::noteOn (1, Sq10Processor::kFirstPatternNote + 4, (juce::uint8) 100)));
        for (int i = 0; i < 40 && h.p.currentPattern() != 4; ++i) { h.run (0.05); h.p.applyAudioEdits(); }
        check (h.p.currentPattern() == 4, "pattern keys: E1 picks pattern 5 at the end of the pass");
    }
    {
        // ---- morph, row tools, undo
        Host h;
        h.p.setCurrentProgram (0);
        float k[Sq10Processor::kKnobs]; for (auto& v : k) v = 0.0f;
        h.p.setKnobs (k); h.p.storeSnapshot (0);
        for (auto& v : k) v = 1.0f;
        h.p.setKnobs (k); h.p.storeSnapshot (1);
        h.set (ids::mode, (float) sq10::mStep12);
        h.set (ids::morphOn, 1.0f); h.set (ids::morph, 0.25f);
        float a = 0; h.run (0.1, {}, [&] (const float* v, int) { a = v[0]; });
        check (std::abs (h.p.morphedKnob (11) - 0.25f) < 1e-5f && std::abs (a - 0.25f * -2.5f) < 0.01f, "morph a quarter: A at -2.5 V");
        h.set (ids::morphOn, 0.0f);
        h.p.applyRowTool (sq10::clear, 0);
        check (std::abs (h.get (ids::stepKnob (0, 5)) - 0.5f) < 1e-5f, "row tool: clear");
        h.p.undo();
        check (std::abs (h.get (ids::stepKnob (0, 5)) - 1.0f) < 1e-5f, "undo the row tool");
        h.p.copyRow (0, 1, 7);
        check (std::abs (h.get (ids::stepKnob (1, 0)) - 1.0f) < 1e-5f, "copy A to B, a fifth up, stays in range");
    }
    {
        // ---- the host's parameters for step data, transpose and restart
        Host h;
        h.p.setCurrentProgram (0);
        h.set (ids::stepData (0, 3).toRawUTF8(), 3.0f); h.set (ids::stepData (1, 3).toRawUTF8(), 40.0f); h.set (ids::stepData (3, 5).toRawUTF8(), 1.0f);
        h.run (0.05);
        check (h.p.getStep (3).ratchet == 3 && h.p.getStep (3).chance == 40 && h.p.getStep (5).slide, "step parameters reach the pattern that plays");
        auto st = h.p.getStep (7); st.gate = 25; h.p.setStep (7, st);
        check (juce::roundToInt (h.get (ids::stepData (2, 7).toRawUTF8())) == 25, "an edit on the rear panel shows in the step parameter");
        h.set (ids::pattern, 2.0f); h.run (0.05); h.p.applyAudioEdits(); h.run (0.05);
        check (juce::roundToInt (h.get (ids::stepData (0, 3).toRawUTF8())) == 1 && h.p.getStep (3).ratchet == 1, "another pattern: the step parameters follow it");
        h.set (ids::pattern, 1.0f); h.run (0.05); h.p.applyAudioEdits(); h.run (0.05);
        check (juce::roundToInt (h.get (ids::stepData (0, 3).toRawUTF8())) == 3 && h.p.getStep (3).ratchet == 3 && h.p.getStep (7).gate == 25, "back: the first pattern kept its step data");
        juce::MemoryBlock saved; h.p.getStateInformation (saved);
        Host b; b.p.setStateInformation (saved.getData(), (int) saved.getSize()); b.run (0.05);
        check (b.p.getStep (3).ratchet == 3 && juce::roundToInt (b.get (ids::stepData (1, 3).toRawUTF8())) == 40, "state: step data and its parameters agree");
        h.set (ids::mode, (float) sq10::mStep12); h.run (0.1);
        float a0 = 0.0f, a1 = 0.0f;
        h.run (0.1, {}, [&] (const float* v, int) { a0 = v[0]; });
        h.set (ids::transpose, 12.0f);
        h.run (0.1, {}, [&] (const float* v, int) { a1 = v[0]; });
        check (std::abs ((a1 - a0) - 0.25f) < 0.003f, "transpose parameter: 12 semitones is 1 V on A");
        h.set (ids::transpose, 0.0f);
        h.press (ids::step); h.press (ids::step);
        const int before = h.step();
        h.press (ids::restart);
        check (before > 1 && h.step() == 1, "restart parameter: back to step 1 (was " + juce::String (before) + ")");
    }
    {
        // ---- outputs: MIDI CC, pitch bend, Hz/V, velocity and wheel on Out 4
        Host h (48000.0, 256, false, true);
        h.p.setCurrentProgram (0);
        h.set (ids::mode, (float) sq10::mStep12);
        for (int i = 0; i < 12; ++i) { h.set (ids::stepKnob (0, i), sq10::knobForVolts (1.0)); h.set (ids::stepKnob (1, i), sq10::knobForVolts (2.5)); }
        h.set (ids::ccB, 74.0f);
        h.run (0.1);
        bool cc = false; for (const auto m : h.midiOut) cc = cc || (m.getMessage().isControllerOfType (74) && m.getMessage().getControllerValue() == 95);
        check (cc, "B as CC 74: +2.5 V is 95");
        h.set (ids::pitchLaw, 1.0f);
        float a = 0, vel = 0, wheel = 0;
        juce::MidiBuffer in; in.addEvent (juce::MidiMessage::noteOn (1, 30, (juce::uint8) 127), 0); in.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 0);
        h.run (0.1, in, [&] (const float* v, int) { a = v[0]; vel = v[6]; wheel = v[7]; });
        check (std::abs (a - 0.5f) < 1e-3f, "Hz/V: +1 V at 1 V/oct is 2 V");
        check (std::abs (vel - 1.25f) < 1e-3f && std::abs (wheel - 1.25f) < 1e-3f, "Out 4: velocity and wheel, +5 V at full");
        h.set (ids::pitchLaw, 0.0f);

        h.set (ids::midiOut, 2.0f); h.set (ids::mode, (float) sq10::mCont12); h.set (ids::portA, 0.5f); h.midiOut.clear();
        for (int i = 0; i < 12; ++i) h.set (ids::stepKnob (0, i), sq10::knobForSemitone (i % 2 == 0 ? 0 : 7));
        h.press (ids::startStop); h.run (1.0);
        int bends = 0, channel2 = 0; for (const auto m : h.midiOut) { if (m.getMessage().isPitchWheel()) ++bends; if (m.getMessage().isNoteOn() && m.getMessage().getChannel() == 2) ++channel2; }
        check (bends > 10 && channel2 > 2, "notes + pitch bend: notes on channel 2, the glide as bend (" + juce::String (bends) + " bends)");
    }
    {
        // ---- MIDI clips: out and back in
        Host a; a.p.setCurrentProgram (0);
        for (int i = 0; i < 12; ++i) a.set (ids::stepKnob (0, i), sq10::knobForSemitone (i * 2 - 7));
        const auto file = a.p.writeMidiClip();
        check (file.existsAsFile(), "a clip is written");
        Host b; b.p.setCurrentProgram (0);
        check (b.p.readMidiClip (file), "the clip is read");
        bool same = true; for (int i = 0; i < 12; ++i) same = same && std::abs (b.get (ids::stepKnob (0, i)) - a.get (ids::stepKnob (0, i))) < 1e-4f;
        check (same, "the clip's notes are the pattern's");
        file.deleteFile();
    }
    {
        // ---- a 0.2.0 project (stateVersion 1): tempo choices moved, semitones and MIDI step became choices
        juce::XmlElement xml ("state");
        xml.setAttribute ("stateVersion", 1); xml.setAttribute ("editorWidth", 1240);
        auto add = [&xml] (const char* id, double v) { auto* c = xml.createNewChildElement ("PARAM"); c->setAttribute ("id", id); c->setAttribute ("value", v); };
        add (ids::tempoLock, 4.0); add (ids::oldQuantise, 1.0); add (ids::oldMidiStep, 1.0); add ("a3", 0.8);
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (xml, old);
        Host h; h.p.setStateInformation (old.getData(), (int) old.getSize());
        check (juce::roundToInt (h.get (ids::tempoLock)) == 6 && juce::roundToInt (h.get (ids::scale)) == 1 && juce::roundToInt (h.get (ids::midiKeys)) == ids::keysStep
               && std::abs (h.get ("a3") - 0.8f) < 1e-5f, "state version 1: 1/16, semitones and MIDI STEP carried over");
        check (std::abs (h.p.getPattern (5).knob[2] - 0.8f) < 1e-5f, "state version 1: every pattern starts as the panel");
        check (h.p.editorWidth.load() == 1085, "state before version 3: the editor width goes to the MS-50's scale (100% stays 100%)");
    }
    {
        // ---- parameters: names, text, the editor opens and closes
        Host h;
        check (h.p.getParameters().size() == 36 + 9 + 1 + 15 + 12 + 48 + 2, "parameter count (" + juce::String (h.p.getParameters().size()) + ")");
        for (auto* q : h.p.getParameters())
            check (q->getName (64).isNotEmpty() && q->getText (q->getValue(), 32).isNotEmpty(), "parameter has a name and text");
        std::unique_ptr<juce::AudioProcessorEditor> editor (h.p.createEditor());
        check (editor != nullptr && editor->getWidth() == Sq10Editor::baseWidth && Sq10Editor::baseWidth == 1085, "editor opens at 100%, 1085 wide: the MS-50's scale");
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        check (image.isValid() && image.getWidth() == editor->getWidth(), "editor paints");
        static_cast<Sq10Editor*> (editor.get())->showRear (true);
        check (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f).isValid() && h.p.showRear.load(), "rear panel paints");
        h.p.setCurrentProgram (2);                       // a change while the editor is open
        h.press (ids::startStop);
        static_cast<Sq10Editor*> (editor.get())->refreshNow();
        editor.reset();
        check (true, "editor closes");
    }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
