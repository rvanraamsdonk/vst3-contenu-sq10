#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
using FloatParam = juce::AudioParameterFloat;
using Attr = juce::AudioParameterFloatAttributes;
using sq10::Engine;

juce::String seconds (double s)
{
    return s < 1.0 ? juce::String (s * 1000.0, s < 0.1 ? 1 : 0) + " ms" : juce::String (s, 2) + " s";
}
juce::String hertz (double hz)
{
    return hz < 1.0 ? juce::String (1.0 / hz, 1) + " s per step" : hz < 10.0 ? juce::String (hz, 2) + " Hz" : juce::String (hz, 1) + " Hz";
}
juce::String volts (double v) { return (v > 0.0005 ? "+" : "") + juce::String (v, 2) + " V"; }

// Steps per quarter note for each "Clock from host tempo" choice (0: off).
constexpr double kStepsPerBeat[] = { 0.0, 0.25, 0.5, 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 };
constexpr int kChainLength[] = { 0, 2, 4, 8, 16 };
const juce::StringArray noteNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
juce::String percent (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }

// Where the host's position falls in a swung pair of steps: the step's phase (0..1) and whether it is the second.
std::pair<double, bool> swungPhase (double stepsPos, double swing)
{
    const double pair = stepsPos * 0.5 - std::floor (stepsPos * 0.5), first = 0.5 * (1.0 + swing);
    return pair < first ? std::make_pair (pair / first, false) : std::make_pair ((pair - first) / (1.0 - first), true);
}
int stepField (const sq10::Params::Step& s, int field) { return field == 0 ? s.ratchet : field == 1 ? s.chance : field == 2 ? s.gate : s.slide ? 1 : 0; }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout Sq10Processor::createLayout()
{
    const sq10::Params d;
    Layout l;
    const char* rowName[3] = { "A", "B", "C" };
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < sq10::kSteps; ++i)
        {
            const float def = row == 0 ? d.a[i] : row == 1 ? d.b[i] : d.c[i];
            auto text = row == 2 ? [] (float v, int) { return volts (5.0 * v); }
                                 : [] (float v, int) { return volts (10.0 * v - 5.0) + " on the 5 V range"; };
            l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::stepKnob (row, i), 1 }, juce::String ("Channel ") + rowName[row] + " Step " + juce::String (i + 1),
                                                 juce::NormalisableRange<float> (0.0f, 1.0f), def, Attr().withStringFromValueFunction (text)));
        }
    using Choice = juce::AudioParameterChoice; using Bool = juce::AudioParameterBool; using Int = juce::AudioParameterInt;
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::rangeA, 1 }, "Channel A Range", juce::StringArray { "+/-1 V", "+/-5 V" }, 1));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::rangeB, 1 }, "Channel B Range", juce::StringArray { "+/-1 V", "+/-5 V" }, 1));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::clock, 1 }, "Clock Speed", juce::NormalisableRange<float> (0.0f, 1.0f), d.clock,
        Attr().withStringFromValueFunction ([] (float v, int) { return hertz (2.4595 * std::exp2 (Engine::kOctPerVolt * Engine::kClockKnobGain * (2.0 * v - 1.0) * 7.5)); })));
    auto porta = [] (float v, int) { return seconds ((Engine::kPortaRmin + Engine::kPortaRpot * sq10::taperA (v)) * Engine::kPortaC); };
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::portA, 1 }, "Portamento A", juce::NormalisableRange<float> (0.0f, 1.0f), d.portA, Attr().withStringFromValueFunction (porta)));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::portB, 1 }, "Portamento B", juce::NormalisableRange<float> (0.0f, 1.0f), d.portB, Attr().withStringFromValueFunction (porta)));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::duty, 1 }, "Duty", juce::NormalisableRange<float> (0.0f, 1.0f), d.duty,
        Attr().withStringFromValueFunction ([] (float v, int)
        {
            const double dutyVolts = Engine::kDutyTop + (Engine::kDutyBottom - Engine::kDutyTop) * v;
            const double f = juce::jlimit (0.0, 1.0, (Engine::kRampTop - dutyVolts) / (Engine::kRampTop - Engine::kRampBottom));
            return juce::String (juce::roundToInt (f * 100.0)) + "% of the step";
        })));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::mode, 1 }, "Sequence Mode",
        juce::StringArray { "12 x 3, stepped", "12 x 3, continuous", "12 x 3, one time", "24 x 1, stepped", "24 x 1, continuous", "24 x 1, one time" }, d.mode));
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::startStop, 1 }, "Start/Stop Key", false));
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::step, 1 }, "Step Key", false));

    l.add (std::make_unique<Bool> (juce::ParameterID { ids::seriesSplit, 1 }, "24 Steps: A and B Both Plugged", false));

    // rear panel
    juce::StringArray scales;
    for (int i = 0; i < sq10::kNumScales; ++i) scales.add (sq10::scale (i).name);
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::scale, 2 }, "Scale", scales, 0));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::key, 2 }, "Key", noteNames, 0));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::scaleRows, 2 }, "Scale On", juce::StringArray { "A and B", "A", "B" }, 0));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::swing, 2 }, "Swing", juce::NormalisableRange<float> (0.0f, 0.75f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (50.0f + v * 50.0f)) + "%"; })));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::mutate, 2 }, "Mutate", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, Attr().withStringFromValueFunction (percent)));
    for (int row = 0; row < 3; ++row)
    {
        l.add (std::make_unique<Int> (juce::ParameterID { ids::length (row), 2 }, juce::String ("Length ") + rowName[row], 1, sq10::kSteps, sq10::kSteps));
        l.add (std::make_unique<Int> (juce::ParameterID { ids::divide (row), 2 }, juce::String ("Divide ") + rowName[row], 1, 8, 1));
    }
    l.add (std::make_unique<Int> (juce::ParameterID { ids::pattern, 2 }, "Pattern", 1, kPatterns, 1));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::chain, 2 }, "Chain", juce::StringArray { "Off", "1-2", "1-4", "1-8", "1-16" }, 0));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::morph, 2 }, "Morph", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return "A " + juce::String (juce::roundToInt ((1.0f - v) * 100.0f)) + " / B " + juce::String (juce::roundToInt (v * 100.0f)); })));
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::morphOn, 2 }, "Morph On", false));
    for (int i = 0; i < sq10::kSteps; ++i)
    {
        const auto name = "Step " + juce::String (i + 1) + " ";
        l.add (std::make_unique<Int> (juce::ParameterID { ids::stepData (0, i), 3 }, name + "Ratchet", 1, 4, 1));
        l.add (std::make_unique<Int> (juce::ParameterID { ids::stepData (1, i), 3 }, name + "Chance", 0, 100, 100,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + "%"; })));
        l.add (std::make_unique<Int> (juce::ParameterID { ids::stepData (2, i), 3 }, name + "Gate", 0, 100, 0,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? juce::String ("Duty") : juce::String (v) + "%"; })));
        l.add (std::make_unique<Bool> (juce::ParameterID { ids::stepData (3, i), 3 }, name + "Slide", false));
    }
    l.add (std::make_unique<Int> (juce::ParameterID { ids::transpose, 3 }, "Transpose", -24, 24, 0,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + " st"; })));
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::restart, 3 }, "Restart at Step 1", false));

    // instrument
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::transport, 1 }, "Start and Stop with the Host", false));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::tempoLock, 1 }, "Clock from Host Tempo",
        juce::StringArray { "Off", "1 bar", "1/2", "1/4", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32" }, 0));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::midiKeys, 2 }, "MIDI Keys",
        juce::StringArray { "Off", "Press STEP", "Transpose", "Transpose, play while held", "Jump to step", "Step record" }, 0));
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::keyRestart, 2 }, "Transpose: First Key Restarts", false));
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::transposeB, 2 }, "Transpose B Too", false));
    l.add (std::make_unique<Bool> (juce::ParameterID { ids::patternKeys, 2 }, "C1 to D#2 Pick the Pattern", false));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::midiOut, 1 }, "MIDI Notes Out", juce::StringArray { "Off", "Notes", "Notes + pitch bend" }, 0));
    auto cc = [] (int v, int) { return v < 0 ? juce::String ("Off") : "CC " + juce::String (v); };
    l.add (std::make_unique<Int> (juce::ParameterID { ids::ccB, 2 }, "Channel B as MIDI CC", -1, 127, -1, juce::AudioParameterIntAttributes().withStringFromValueFunction (cc)));
    l.add (std::make_unique<Int> (juce::ParameterID { ids::ccC, 2 }, "Channel C as MIDI CC", -1, 127, -1, juce::AudioParameterIntAttributes().withStringFromValueFunction (cc)));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::pitchLaw, 2 }, "A and B Pitch Law", juce::StringArray { "1 V/octave", "Hz/V" }, 0));
    l.add (std::make_unique<Choice> (juce::ParameterID { ids::fullScale, 1 }, "Voltage at Full Scale", juce::StringArray { "4 V", "10 V" }, 0));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::drift, 1 }, "Drift", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, Attr().withStringFromValueFunction (percent)));
    return l;
}

juce::AudioProcessor::BusesProperties Sq10Processor::buses()
{
    // The jacks as audio: volts, at 4 V (or 10 V) for full scale.
    auto b = BusesProperties().withOutput ("A + Trig", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("B + C", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Mixer + Gate", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Velocity + Wheel", juce::AudioChannelSet::stereo(), false);
    // Two voltages from the host, for the input jacks. An Audio Unit instrument takes no input.
    if (juce::PluginHostType::getPluginLoadedAs() != juce::AudioProcessor::wrapperType_AudioUnit)
        b = b.withInput ("Side-Chain", juce::AudioChannelSet::stereo(), false);
    return b;
}

Sq10Processor::Sq10Processor()
    : AudioProcessor (buses()), apvts (*this, nullptr, "state", createLayout())
{
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < sq10::kSteps; ++i) rawStep[row][i] = apvts.getRawParameterValue (ids::stepKnob (row, i));
    rawRangeA = apvts.getRawParameterValue (ids::rangeA); rawRangeB = apvts.getRawParameterValue (ids::rangeB);
    rawClock = apvts.getRawParameterValue (ids::clock);
    rawPortA = apvts.getRawParameterValue (ids::portA); rawPortB = apvts.getRawParameterValue (ids::portB);
    rawDuty = apvts.getRawParameterValue (ids::duty); rawMode = apvts.getRawParameterValue (ids::mode);
    rawStartStop = apvts.getRawParameterValue (ids::startStop); rawStepKey = apvts.getRawParameterValue (ids::step);
    rawSeriesSplit = apvts.getRawParameterValue (ids::seriesSplit);
    for (int j = 0; j < kStepData; ++j) rawStepData[j] = apvts.getRawParameterValue (ids::stepData (j / sq10::kSteps, j % sq10::kSteps));
    applyPreset (sq10::factoryPresets().front());
    undoStack.clear();
    editTimer.startTimerHz (30);
}

Sq10Processor::~Sq10Processor() { editTimer.stopTimer(); }

void Sq10Processor::setParam (const juce::String& id, float value)
{
    if (auto* q = apvts.getParameter (id))
    {
        const float n = q->convertTo0to1 (value);
        if (std::abs (q->getValue() - n) > 1e-7f) q->setValueNotifyingHost (n);
    }
}

// Everything but the 36 step knobs, which processBlock smooths on their way to the engine.
void Sq10Processor::readParams (sq10::Params& p) const
{
    auto f = [] (const std::atomic<float>* v) { return v->load (std::memory_order_relaxed); };
    p.range5A = f (rawRangeA) > 0.5f; p.range5B = f (rawRangeB) > 0.5f;
    p.clock = juce::jlimit (0.0f, 1.0f, f (rawClock));
    p.portA = juce::jlimit (0.0f, 1.0f, f (rawPortA)); p.portB = juce::jlimit (0.0f, 1.0f, f (rawPortB));
    p.duty = juce::jlimit (0.0f, 1.0f, f (rawDuty));
    p.mode = juce::jlimit (0, (int) sq10::kNumModes - 1, juce::roundToInt (f (rawMode)));
    p.seriesSplit = f (rawSeriesSplit) > 0.5f;
    p.drift = juce::jlimit (0.0f, 1.0f, param (ids::drift));
    p.scale = juce::roundToInt (param (ids::scale)); p.key = juce::roundToInt (param (ids::key));
    const int rows = juce::roundToInt (param (ids::scaleRows));
    p.scaleA = rows != 2; p.scaleB = rows != 1;
    p.swing = param (ids::swing);
    for (int r = 0; r < 3; ++r) { p.length[r] = juce::roundToInt (param (ids::length (r))); p.divide[r] = juce::roundToInt (param (ids::divide (r))); }
}

void Sq10Processor::prepareToPlay (double sampleRate, int)
{
    readParams (live);
    for (int k = 0; k < kKnobs; ++k) target[k] = lastRaw[k] = rawStep[k / 12][k % 12]->load();
    for (int j = 0; j < kStepData; ++j) lastStepData[j] = juce::roundToInt (rawStepData[j]->load());
    restartWasDown = false;
    for (int i = 0; i < sq10::kSteps; ++i) { live.a[i] = target[i]; live.b[i] = target[12 + i]; live.c[i] = target[24 + i]; }
    live.hostClock = false;
    engine.prepare (sampleRate);
    engine.setParams (live);
    { const juce::SpinLock::ScopedLockType lock (patchLock); engine.setPatch (patch); patchChanged.store (false); }
    knobSmooth = 1.0f - std::exp (-16.0f / (float) (0.004 * sampleRate));   // 4 ms, in steps of 16 samples
    heldNotes = numHeld = 0; transposeVolts = 0.0; hostWasPlaying = false; trigWasLow = false; soundingNote = -1;
    sentBend = 8192; sentCC[0] = sentCC[1] = -1; patternQueued = -1;
}

bool Sq10Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& main = layouts.getMainOutputChannelSet();
    if (main != juce::AudioChannelSet::stereo() && main != juce::AudioChannelSet::mono()) return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b)
    {
        const auto& set = layouts.outputBuses.getReference (b);
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo() && set != juce::AudioChannelSet::mono()) return false;
    }
    const auto& in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

//==============================================================================
// Audio thread: a knob changed by the sequencer itself; the parameter follows on the message thread.
void Sq10Processor::writeKnob (int k, float v)
{
    target[k] = v;
    const auto scope = editFifo.write (1);
    if (scope.blockSize1 > 0) edits[scope.startIndex1] = { k, v };
}

// Audio thread, bankLock held: the knobs go to the pattern they belong to, the new pattern's come out.
void Sq10Processor::switchPattern (int to)
{
    const int from = patternNow.load();
    patternQueued = -1;
    if (to == from) return;
    std::copy (target, target + kKnobs, bank[from].knob);
    for (int k = 0; k < kKnobs; ++k) writeKnob (k, bank[to].knob[k]);
    patternNow.store (to);
    std::copy (bank[to].step, bank[to].step + sq10::kSteps, steps);
    for (int i = 0; i < sq10::kSteps; ++i) { live.a[i] = target[i]; live.b[i] = target[12 + i]; live.c[i] = target[24 + i]; }
    const auto queue = [this] (int what, float v)
    {
        const auto scope = editFifo.write (1);
        if (scope.blockSize1 > 0) edits[scope.startIndex1] = { what, v };
    };
    queue (kKnobs, (float) to);
    for (int j = 0; j < kStepData; ++j) queue (kKnobs + 1 + j, (float) stepField (steps[j % sq10::kSteps], j / sq10::kSteps));
}

// Message thread: the step parameters show the pattern that plays (the audio thread reads them back unchanged).
void Sq10Processor::syncStepParams()
{
    for (int j = 0; j < kStepData; ++j) setParam (ids::stepData (j / sq10::kSteps, j % sq10::kSteps), (float) stepField (getStep (j % sq10::kSteps), j / sq10::kSteps));
    stepParamsStale.store (false, std::memory_order_release);
}

void Sq10Processor::applyAudioEdits()
{
    const auto scope = editFifo.read (editFifo.getNumReady());
    auto apply = [this] (int start, int n)
    {
        for (int i = start; i < start + n; ++i)
        {
            const int t = edits[i].target, j = t - kKnobs - 1;
            if (t < kKnobs) setParam (ids::stepKnob (t / 12, t % 12), edits[i].value);
            else if (t == kKnobs) setParam (ids::pattern, edits[i].value + 1.0f);
            else setParam (ids::stepData (j / sq10::kSteps, j % sq10::kSteps), edits[i].value);
        }
    };
    apply (scope.startIndex1, scope.blockSize1);
    apply (scope.startIndex2, scope.blockSize2);
}

// Audio thread: one MIDI message, at the sample it arrives.
void Sq10Processor::handleMidi (const juce::MidiMessage& m)
{
    const int keys = juce::roundToInt (param (ids::midiKeys));
    const bool series = sq10::isSeries (live.mode);
    if (m.isNoteOn())
    {
        midiActivity.fetch_add (1, std::memory_order_relaxed);
        const int note = m.getNoteNumber();
        velocityVolts = 5.0f * m.getFloatVelocity();
        if (param (ids::patternKeys) > 0.5f && note >= kFirstPatternNote && note < kFirstPatternNote + kPatterns)
        {
            patternQueued = note - kFirstPatternNote;
            return;
        }
        switch (keys)
        {
            case ids::keysStep: ++heldNotes; break;
            case ids::keysTranspose: case ids::keysHold:
                if (numHeld < 16) held[numHeld++] = note;
                transposeVolts = (note - kMidiNoteAtZeroVolts) / 12.0;
                if (numHeld == 1 && (keys == ids::keysHold || param (ids::keyRestart) > 0.5f)) engine.restart();
                break;
            case ids::keysJump:
                if (note >= kMidiNoteAtZeroVolts && note < kMidiNoteAtZeroVolts + (series ? 24 : 12))
                    engine.jumpTo ((note - kMidiNoteAtZeroVolts) % 12, note < kMidiNoteAtZeroVolts + 12);
                break;
            case ids::keysRecord:
            {
                const int row = recordAt < 12 ? 0 : 1, s = recordAt % 12;
                writeKnob (row * 12 + s, sq10::knobForRowVolts (row, (note - kMidiNoteAtZeroVolts) / 12.0, row == 0 ? live.range5A : live.range5B));
                writeKnob (24 + s, m.getFloatVelocity());
                recordAt = (recordAt + 1) % (series ? 24 : 12);
                break;
            }
            default: break;
        }
    }
    else if (m.isNoteOff())
    {
        const int note = m.getNoteNumber();
        if (keys == ids::keysStep) heldNotes = juce::jmax (0, heldNotes - 1);
        else if (keys == ids::keysTranspose || keys == ids::keysHold)
        {
            for (int i = 0; i < numHeld; ++i)
                if (held[i] == note) { std::copy (held + i + 1, held + numHeld, held + i); --numHeld; break; }
            if (numHeld > 0) transposeVolts = (held[numHeld - 1] - kMidiNoteAtZeroVolts) / 12.0;
            else if (keys == ids::keysHold) engine.stop();
        }
    }
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) wheelVolts = 5.0f * (float) v / 127.0f;
        else if (cc == 64 && v >= 64 && keys == ids::keysRecord) recordAt = (recordAt + 1) % (series ? 24 : 12);   // the pedal leaves a step as it is
        else if (cc == 120 || cc == 123) { heldNotes = 0; numHeld = 0; if (keys == ids::keysHold) engine.stop(); }
    }
    if (keys == ids::keysRecord) recordStep.store (recordAt, std::memory_order_relaxed);
}

void Sq10Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;
    auto f = [] (const std::atomic<float>* v) { return v->load (std::memory_order_relaxed); };

    if (patchChanged.load (std::memory_order_acquire))
    {
        const juce::SpinLock::ScopedTryLockType lock (patchLock);
        if (lock.isLocked()) { engine.setPatch (patch); patchChanged.store (false, std::memory_order_release); }
    }
    readParams (live);

    // ---- patterns, step data, snapshots: held for the block; when the editor has them, the block does without
    const juce::SpinLock::ScopedTryLockType bankHeld (bankLock);
    bool morphing = false;
    if (bankHeld.isLocked())
    {
        const int asked = juce::jlimit (0, kPatterns - 1, juce::roundToInt (param (ids::pattern)) - 1);
        if (asked != patternSeen) { patternSeen = asked; if (asked != patternNow.load()) patternQueued = asked; }   // a change of the parameter, not our own echo
        if (patternQueued >= 0 && ! engine.isRunning()) switchPattern (patternQueued);
        auto* now = bank[patternNow.load()].step;
        const bool stale = stepParamsStale.load (std::memory_order_acquire);
        for (int j = 0; j < kStepData; ++j)   // a step parameter the host moved goes into the pattern that plays
            if (const int v = juce::roundToInt (f (rawStepData[j])); v != lastStepData[j])
            {
                lastStepData[j] = v;
                if (stale) continue;
                auto& st = now[j % sq10::kSteps];
                switch (j / sq10::kSteps)
                {
                    case 0:  st.ratchet = (std::uint8_t) juce::jlimit (1, 4, v); break;
                    case 1:  st.chance = (std::uint8_t) juce::jlimit (0, 100, v); break;
                    case 2:  st.gate = (std::uint8_t) juce::jlimit (0, 100, v); break;
                    default: st.slide = v != 0; break;
                }
            }
        std::copy (now, now + sq10::kSteps, steps);
        morphing = param (ids::morphOn) > 0.5f && snapshotSet[0] && snapshotSet[1];
        if (morphing) std::copy (&snapshot[0][0], &snapshot[0][0] + 2 * kKnobs, &snap[0][0]);
    }
    std::copy (steps, steps + sq10::kSteps, live.step);
    const float morph = param (ids::morph);

    const double scale = 1.0 / voltsPerFullScale (juce::roundToInt (param (ids::fullScale)));
    const bool hzPerVolt = param (ids::pitchLaw) > 0.5f;
    const int keys = juce::roundToInt (param (ids::midiKeys));
    if (keys != lastMidiKeys)
    {
        lastMidiKeys = keys; heldNotes = numHeld = 0; transposeVolts = 0.0; recordAt = 0;
        recordStep.store (keys == ids::keysRecord ? 0 : -1, std::memory_order_relaxed);
    }
    const bool transposing = keys == ids::keysTranspose || keys == ids::keysHold;
    const int notesOut = juce::roundToInt (param (ids::midiOut));
    const int noteChannel = notesOut == 2 ? 2 : 1;
    const int ccNumber[2] = { juce::roundToInt (param (ids::ccB)), juce::roundToInt (param (ids::ccC)) };
    const double mutate = param (ids::mutate);
    const int chain = kChainLength[juce::jlimit (0, 4, juce::roundToInt (param (ids::chain)))];

    // ---- the host: tempo and transport
    const int lock = juce::jlimit (0, 8, juce::roundToInt (param (ids::tempoLock)));
    double bpm = 120.0, ppq = 0.0; bool playing = false, havePpq = false;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            playing = pos->getIsPlaying();
            if (const auto b = pos->getBpm()) bpm = *b;
            if (const auto q = pos->getPpqPosition()) { ppq = *q; havePpq = true; }
        }
    live.hostClock = lock > 0;
    live.hostClockHz = bpm / 60.0 * kStepsPerBeat[lock];
    const auto [stepPhase, oddStep] = swungPhase (ppq * kStepsPerBeat[lock], live.swing);
    const bool onStep = stepPhase < 0.002 || stepPhase > 0.998;
    if (param (ids::transport) > 0.5f)
    {
        if (playing && ! hostWasPlaying)
        {
            if (live.hostClock && havePpq && ! onStep) { engine.setParams (live); engine.setClockPhase (stepPhase); engine.setSwingOdd (oddStep); engine.startAtNextClock(); }
            else engine.start();
        }
        else if (! playing && hostWasPlaying) engine.stop();
    }
    if (live.hostClock && playing && havePpq && engine.isRunning())
    {
        // keep the ramp on the host's grid: after a jump, a loop or a tempo change
        const double current = (Engine::kRampTop - engine.rampVolts()) / (Engine::kRampTop - Engine::kRampBottom);
        double error = std::abs (current - stepPhase); error = std::min (error, 1.0 - error);
        if ((error > 0.05 || (live.swing > 0.0f && engine.isSwingOdd() != oddStep)) && ! onStep) { engine.setClockPhase (stepPhase); engine.setSwingOdd (oddStep); }
    }
    hostWasPlaying = playing;

    // ---- the side-chain, read before the outputs overwrite the shared buffer
    const int numIn = getTotalNumInputChannels();
    const int total = buffer.getNumChannels();
    float* chan[kNumOutChannels] = {};
    {
        int ch = 0;
        for (int b = 0; b < getBusCount (false); ++b)
        {
            const int n = getChannelCountOfBus (false, b);
            for (int c = 0; c < n && ch < total; ++c, ++ch)
                if (b * 2 + c < kNumOutChannels && c < 2) chan[b * 2 + c] = buffer.getWritePointer (ch);
        }
    }

    juce::MidiBuffer outMidi;
    auto midiIt = midi.cbegin();
    for (int i = 0; i < numSamples; ++i)
    {
        while (midiIt != midi.cend() && (*midiIt).samplePosition <= i)
        {
            handleMidi ((*midiIt).getMessage());
            ++midiIt;
        }
        if ((i & 15) == 0)
        {
            for (int k = 0; k < kKnobs; ++k)
            {
                const float raw = juce::jlimit (0.0f, 1.0f, f (rawStep[k / 12][k % 12]));
                if (raw != lastRaw[k]) { lastRaw[k] = raw; target[k] = raw; }
                const float want = morphing ? snap[0][k] + (snap[1][k] - snap[0][k]) * morph : target[k];
                float& v = k < 12 ? live.a[k] : k < 24 ? live.b[k - 12] : live.c[k - 24];
                v += knobSmooth * (want - v);
            }
            const double shift = (transposing ? transposeVolts : 0.0) + juce::roundToInt (param (ids::transpose)) / 12.0;
            live.transposeA = shift;
            live.transposeB = param (ids::transposeB) > 0.5f ? shift : 0.0;
            engine.setParams (live);
            engine.setStartStopButton (f (rawStartStop) > 0.5f);
            engine.setStepButton (f (rawStepKey) > 0.5f);
            if (const bool down = param (ids::restart) > 0.5f; down != restartWasDown) { restartWasDown = down; if (down) engine.restart(); }

            if (soundingNote >= 0 && notesOut == 2)
            {
                const int bend = juce::jlimit (0, 16383, 8192 + juce::roundToInt ((engine.glideVolts() * 12.0 + kMidiNoteAtZeroVolts - soundingNote) / 48.0 * 8192.0));
                if (bend != sentBend) { outMidi.addEvent (juce::MidiMessage::pitchWheel (noteChannel, bend), i); sentBend = bend; }
            }
        }
        engine.setStepRemote (heldNotes > 0);

        const double h1 = numIn > 0 ? (double) buffer.getReadPointer (0)[i] / scale : 0.0;
        const double h2 = numIn > 1 ? (double) buffer.getReadPointer (1)[i] / scale : h1;
        const auto o = engine.tick (h1, h2);

        // ---- the end of a pass: mutation, then the next pattern (queued, or the chain's)
        if (engine.takeWrapped())
        {
            if (mutate > 0.0)
            {
                float row[sq10::kSteps];
                std::copy (target, target + 12, row);
                const int scaleIndex = live.scale == 0 ? 1 : live.scale;
                sq10::mutateRow (row, live.length[0], sq10::scaleMask (scaleIndex, live.key), mutate * 0.25, rng, live.range5A);
                for (int s = 0; s < 12; ++s) if (row[s] != target[s]) writeKnob (s, row[s]);
            }
            if (bankHeld.isLocked())
            {
                if (patternQueued >= 0) switchPattern (patternQueued);
                else if (chain > 0) switchPattern ((patternNow.load() + 1) % chain);
                engine.setParams (live);
            }
        }

        // ---- MIDI out: a note for each multiple trigger, channels B and C as controllers
        const bool trigLow = o.multiTrig < 2.5;
        if (notesOut > 0 && trigLow != trigWasLow)
        {
            if (soundingNote >= 0) { outMidi.addEvent (juce::MidiMessage::noteOff (noteChannel, soundingNote), i); soundingNote = -1; }
            if (trigLow)
            {
                soundingNote = juce::jlimit (0, 127, kMidiNoteAtZeroVolts + juce::roundToInt (engine.noteVolts() * 12.0));
                if (notesOut == 2) { outMidi.addEvent (juce::MidiMessage::pitchWheel (noteChannel, 8192), i); sentBend = 8192; }
                outMidi.addEvent (juce::MidiMessage::noteOn (noteChannel, soundingNote, (juce::uint8) 100), i);
            }
        }
        trigWasLow = trigLow;
        if ((i & 15) == 0)
            for (int c = 0; c < 2; ++c)
                if (ccNumber[c] >= 0)
                {
                    const int v = juce::jlimit (0, 127, juce::roundToInt (c == 0 ? (o.b + 5.0) / 10.0 * 127.0 : o.c / 5.0 * 127.0));
                    if (v != sentCC[c]) { outMidi.addEvent (juce::MidiMessage::controllerEvent (1, ccNumber[c], v), i); sentCC[c] = v; }
                }

        auto pitch = [hzPerVolt] (double v) { return hzPerVolt ? std::exp2 (v) : v; };   // Hz/V: 0 V at 1 V/oct is 1 V, each octave doubles it
        const float v[kNumOutChannels] = { (float) (pitch (o.a) * scale), (float) (o.multiTrig * scale), (float) (pitch (o.b) * scale), (float) (o.c * scale),
                                            (float) (o.mix * scale), (float) ((Engine::kTrigHigh - std::min (o.multiTrig, Engine::kTrigHigh)) * scale),
                                            (float) (velocityVolts * scale), (float) (wheelVolts * scale) };
        for (int c = 0; c < kNumOutChannels; ++c) if (chan[c] != nullptr) chan[c][i] = v[c];
        if (i == numSamples - 1) { voltsA.store ((float) o.a, std::memory_order_relaxed); voltsB.store ((float) o.b, std::memory_order_relaxed); voltsC.store ((float) o.c, std::memory_order_relaxed); }
    }
    if (notesOut == 0 && soundingNote >= 0) { outMidi.addEvent (juce::MidiMessage::noteOff (noteChannel, soundingNote), 0); soundingNote = -1; }
    midi.swapWith (outMidi);

    // channels the layout has beyond the jacks (none in the usual layouts)
    for (int ch = 0; ch < total; ++ch)
    {
        bool used = false;
        for (auto* c : chan) if (c == buffer.getWritePointer (ch)) used = true;
        if (! used) buffer.clear (ch, 0, numSamples);
    }

    const auto l = engine.lamps();
    lamps.store ((l.step >= 0 ? 1 << l.step : 0) | (l.a ? 1 << 12 : 0) | (l.b ? 1 << 13 : 0) | (l.clock ? 1 << 14 : 0) | (engine.isRunning() ? 1 << 15 : 0),
                 std::memory_order_relaxed);
    clockHz.store ((float) engine.clockHz(), std::memory_order_relaxed);
}

//==============================================================================
sq10::Patch Sq10Processor::getPatch() const
{
    const juce::SpinLock::ScopedLockType lock (const_cast<juce::SpinLock&> (patchLock));
    return patch;
}

void Sq10Processor::setPatch (const sq10::Patch& p, bool undoable)
{
    if (getPatch() == p) return;
    if (undoable) pushUndo (true);
    {
        const juce::SpinLock::ScopedLockType lock (patchLock);
        patch = p;
    }
    patchChanged.store (true, std::memory_order_release);
    patchSerial.fetch_add (1);
}

//==============================================================================
void Sq10Processor::pushUndo (bool cables)
{
    undoStack.push_back ({ cables, getPatch(), getPattern (currentPattern()) });
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
}

juce::String Sq10Processor::undoName() const
{
    return undoStack.empty() ? juce::String() : undoStack.back().cables ? "Undo cable change" : "Undo change to the voltage controls";
}

void Sq10Processor::undo()
{
    if (undoStack.empty()) return;
    const auto e = undoStack.back();
    undoStack.pop_back();
    if (e.cables) { setPatch (e.patch, false); return; }
    setKnobs (e.pattern.knob, false);
    for (int i = 0; i < sq10::kSteps; ++i) setStep (i, e.pattern.step[i], false);
}

void Sq10Processor::getKnobs (float* k) const
{
    for (int i = 0; i < kKnobs; ++i) k[i] = rawStep[i / 12][i % 12]->load();
}

void Sq10Processor::setKnobs (const float* k, bool undoable)
{
    if (undoable) pushUndo (false);
    for (int i = 0; i < kKnobs; ++i)
        if (auto* q = apvts.getParameter (ids::stepKnob (i / 12, i % 12)); q != nullptr && std::abs (q->getValue() - k[i]) > 1e-7f)
        {
            q->beginChangeGesture();
            q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, k[i]));
            q->endChangeGesture();
        }
}

void Sq10Processor::applyRowTool (int tool, int row)
{
    float k[kKnobs];
    getKnobs (k);
    sq10::Random r; r.s ^= (std::uint32_t) juce::Time::getHighResolutionTicks();
    const int scaleIndex = juce::roundToInt (param (ids::scale));
    sq10::applyRowTool (tool, row, k + row * 12, sq10::kSteps, scaleIndex == 0 ? 0 : sq10::scaleMask (scaleIndex, juce::roundToInt (param (ids::key))), r);
    setKnobs (k);
}

// A row onto another; between A and B moved by a number of semitones.
void Sq10Processor::copyRow (int from, int to, int semitones)
{
    float k[kKnobs];
    getKnobs (k);
    for (int i = 0; i < sq10::kSteps; ++i)
    {
        const float v = k[from * 12 + i];
        k[to * 12 + i] = from == 2 || to == 2 ? v : sq10::knobForRowVolts (to, sq10::voltsForKnob (from, v) + semitones / 12.0);
    }
    setKnobs (k);
}

//==============================================================================
Sq10Processor::Pattern Sq10Processor::getPattern (int index) const
{
    Pattern p;
    {
        const juce::SpinLock::ScopedLockType lock (bankLock);
        p = bank[juce::jlimit (0, kPatterns - 1, index)];
    }
    if (index == currentPattern()) getKnobs (p.knob);
    return p;
}

void Sq10Processor::copyPatternTo (int index)
{
    const auto p = getPattern (currentPattern());
    const juce::SpinLock::ScopedLockType lock (bankLock);
    bank[juce::jlimit (0, kPatterns - 1, index)] = p;
}

sq10::Params::Step Sq10Processor::getStep (int i) const
{
    const juce::SpinLock::ScopedLockType lock (bankLock);
    return bank[patternNow.load()].step[juce::jlimit (0, sq10::kSteps - 1, i)];
}

void Sq10Processor::setStep (int i, sq10::Params::Step st, bool undoable)
{
    st.ratchet = (std::uint8_t) juce::jlimit (1, 4, (int) st.ratchet);
    st.chance = (std::uint8_t) juce::jlimit (0, 100, (int) st.chance);
    st.gate = (std::uint8_t) juce::jlimit (0, 100, (int) st.gate);
    if (getStep (i) == st) return;
    if (undoable) pushUndo (false);
    {
        const juce::SpinLock::ScopedLockType lock (bankLock);
        bank[patternNow.load()].step[juce::jlimit (0, sq10::kSteps - 1, i)] = st;
    }
    for (int field = 0; field < 4; ++field) setParam (ids::stepData (field, i), (float) stepField (st, field));
}

void Sq10Processor::storeSnapshot (int which)
{
    float k[kKnobs];
    getKnobs (k);
    const juce::SpinLock::ScopedLockType lock (bankLock);
    std::copy (k, k + kKnobs, snapshot[which & 1]);
    snapshotSet[which & 1] = true;
}

float Sq10Processor::morphedKnob (int k) const
{
    const float m = param (ids::morph);
    const juce::SpinLock::ScopedLockType lock (bankLock);
    return snapshot[0][k] + (snapshot[1][k] - snapshot[0][k]) * m;
}

// Every pattern the same knobs and plain steps; no snapshots (a program from the list).
void Sq10Processor::resetBank (const float* k)
{
    stepParamsStale.store (true, std::memory_order_release);
    const juce::SpinLock::ScopedLockType lock (bankLock);
    for (auto& p : bank) { std::copy (k, k + kKnobs, p.knob); std::fill (p.step, p.step + sq10::kSteps, sq10::Params::Step()); }
    snapshotSet[0] = snapshotSet[1] = false;
    patternNow.store (0); patternSeen = 0;
}

namespace
{
juce::String knobsToString (const float* k, int n)
{
    juce::String s;
    for (int i = 0; i < n; ++i) s << (i > 0 ? " " : "") << juce::String (k[i], 5);
    return s;
}
void knobsFromString (const juce::String& s, float* k, int n)
{
    const auto t = juce::StringArray::fromTokens (s, " ", "");
    for (int i = 0; i < n && i < t.size(); ++i) k[i] = juce::jlimit (0.0f, 1.0f, t[i].getFloatValue());
}
juce::String stepsToString (const sq10::Params::Step* st)
{
    juce::String s;
    for (int i = 0; i < sq10::kSteps; ++i)
        s << (i > 0 ? " " : "") << (int) st[i].ratchet << "/" << (int) st[i].chance << "/" << (int) st[i].gate << "/" << (st[i].slide ? 1 : 0);
    return s;
}
void stepsFromString (const juce::String& s, sq10::Params::Step* st)
{
    const auto t = juce::StringArray::fromTokens (s, " ", "");
    for (int i = 0; i < sq10::kSteps && i < t.size(); ++i)
    {
        const auto v = juce::StringArray::fromTokens (t[i], "/", "");
        if (v.size() < 4) continue;
        st[i].ratchet = (std::uint8_t) juce::jlimit (1, 4, v[0].getIntValue());
        st[i].chance = (std::uint8_t) juce::jlimit (0, 100, v[1].getIntValue());
        st[i].gate = (std::uint8_t) juce::jlimit (0, 100, v[2].getIntValue());
        st[i].slide = v[3].getIntValue() != 0;
    }
}
} // namespace

// The bank as a "Bank" child: p0..p15 knobs, s0..s15 step data, snapA and snapB, the pattern playing.
juce::ValueTree Sq10Processor::saveBank() const
{
    juce::ValueTree t ("Bank");
    for (int i = 0; i < kPatterns; ++i)
    {
        const auto p = getPattern (i);
        t.setProperty ("p" + juce::String (i), knobsToString (p.knob, kKnobs), nullptr);
        t.setProperty ("s" + juce::String (i), stepsToString (p.step), nullptr);
    }
    const juce::SpinLock::ScopedLockType lock (bankLock);
    for (int w = 0; w < 2; ++w)
        if (snapshotSet[w]) t.setProperty (w == 0 ? "snapA" : "snapB", knobsToString (snapshot[w], kKnobs), nullptr);
    t.setProperty ("now", patternNow.load(), nullptr);
    return t;
}

// Before the parameters: the pattern parameter then agrees with the pattern that plays.
void Sq10Processor::loadBank (const juce::ValueTree& t, const float* k)
{
    resetBank (k);
    if (! t.isValid()) return;
    const juce::SpinLock::ScopedLockType lock (bankLock);
    for (int i = 0; i < kPatterns; ++i)
    {
        knobsFromString (t.getProperty ("p" + juce::String (i)).toString(), bank[i].knob, kKnobs);
        stepsFromString (t.getProperty ("s" + juce::String (i)).toString(), bank[i].step);
    }
    for (int w = 0; w < 2; ++w)
        if (const auto v = t.getProperty (w == 0 ? "snapA" : "snapB").toString(); v.isNotEmpty())
        {
            knobsFromString (v, snapshot[w], kKnobs);
            snapshotSet[w] = true;
        }
    const int now = juce::jlimit (0, kPatterns - 1, (int) t.getProperty ("now", 0));
    patternNow.store (now); patternSeen = now;
}

juce::String Sq10Processor::patchToString (const sq10::Patch& p)
{
    juce::String s;
    for (int i = 0; i < p.count; ++i)
        s << (i > 0 ? ";" : "") << sq10::jackId (p.cables[i].a) << ">" << sq10::jackId (p.cables[i].b) << ":" << (int) p.cables[i].colour;
    return s;
}

sq10::Patch Sq10Processor::patchFromString (const juce::String& s)
{
    sq10::Patch p;
    for (const auto& item : juce::StringArray::fromTokens (s, ";", ""))
    {
        const auto ends = item.upToLastOccurrenceOf (":", false, false);
        const int a = sq10::jackFromId (ends.upToFirstOccurrenceOf (">", false, false).trim().toRawUTF8());
        const int b = sq10::jackFromId (ends.fromFirstOccurrenceOf (">", false, false).trim().toRawUTF8());
        if (a >= 0 && b >= 0) p.add (a, b, juce::jlimit (0, 4, item.fromLastOccurrenceOf (":", false, false).getIntValue()));
    }
    return p;
}

//==============================================================================
const juce::String Sq10Processor::getProgramName (int index)
{
    const auto& presets = sq10::factoryPresets();
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? juce::String (presets[(size_t) index].name) : juce::String();
}

// Sets the panel, the rear panel and the cables. The instrument settings (host, MIDI, output) stay.
void Sq10Processor::applyPreset (const sq10::Preset& preset)
{
    const auto& p = preset.params;
    float k[kKnobs];
    for (int i = 0; i < sq10::kSteps; ++i) { k[i] = p.a[i]; k[12 + i] = p.b[i]; k[24 + i] = p.c[i]; }
    resetBank (k);
    {
        const juce::SpinLock::ScopedLockType lock (bankLock);
        const auto store = [this] (int i, const sq10::Params& q)
        {
            for (int s = 0; s < sq10::kSteps; ++s) { bank[i].knob[s] = q.a[s]; bank[i].knob[12 + s] = q.b[s]; bank[i].knob[24 + s] = q.c[s]; }
            std::copy (q.step, q.step + sq10::kSteps, bank[i].step);
        };
        store (0, p);
        for (size_t i = 0; i < preset.more.size() && (int) i + 1 < kPatterns; ++i) store ((int) i + 1, preset.more[i]);
    }
    setParam (ids::pattern, 1.0f);
    for (int i = 0; i < kKnobs; ++i) setParam (ids::stepKnob (i / 12, i % 12), k[i]);
    setParam (ids::rangeA, p.range5A ? 1.0f : 0.0f); setParam (ids::rangeB, p.range5B ? 1.0f : 0.0f);
    setParam (ids::clock, p.clock); setParam (ids::portA, p.portA); setParam (ids::portB, p.portB); setParam (ids::duty, p.duty);
    setParam (ids::mode, (float) p.mode);
    setParam (ids::startStop, 0.0f); setParam (ids::step, 0.0f);
    setParam (ids::seriesSplit, p.seriesSplit ? 1.0f : 0.0f);
    setParam (ids::scale, (float) p.scale); setParam (ids::key, (float) p.key);
    setParam (ids::scaleRows, p.scaleA && ! p.scaleB ? 1.0f : ! p.scaleA && p.scaleB ? 2.0f : 0.0f);
    setParam (ids::swing, p.swing); setParam (ids::mutate, preset.mutate);
    for (int r = 0; r < 3; ++r) { setParam (ids::length (r), (float) p.length[r]); setParam (ids::divide (r), (float) p.divide[r]); }
    setParam (ids::transpose, 0.0f); setParam (ids::restart, 0.0f);
    syncStepParams();
    setParam (ids::chain, (float) preset.chain); setParam (ids::morph, 0.0f); setParam (ids::morphOn, 0.0f);
    setPatch (preset.patch);
}

void Sq10Processor::setCurrentProgram (int index)
{
    const auto& presets = sq10::factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;
    currentProgram = index;
    currentUserPreset.clear();
    applyPreset (presets[(size_t) index]);
}

void Sq10Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", stateVersion, nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("editorWidth", editorWidth.load(), nullptr);
    state.setProperty ("userPreset", currentUserPreset, nullptr);
    state.setProperty ("cables", patchToString (getPatch()), nullptr);
    // a held key is not part of a project
    for (auto child : state)
        if (ids::isKey (child.getProperty ("id").toString())) child.setProperty ("value", 0.0f, nullptr);
    state.appendChild (saveBank(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

namespace
{
// stateVersion 1 (0.1.0 to 0.2.0): seven tempo choices, a semitone switch, a MIDI step switch.
void migrateFrom1 (juce::ValueTree& state)
{
    auto value = [&state] (const char* id) -> juce::ValueTree { for (auto c : state) if (c.getProperty ("id").toString() == id) return c; return {}; };
    auto add = [&state] (const char* id, float v) { juce::ValueTree c ("PARAM"); c.setProperty ("id", id, nullptr); c.setProperty ("value", v, nullptr); state.appendChild (c, nullptr); };
    if (auto t = value (ids::tempoLock); t.isValid() && (int) t.getProperty ("value") > 0) t.setProperty ("value", (int) t.getProperty ("value") + 2, nullptr);
    if (auto q = value (ids::oldQuantise); q.isValid()) { if ((float) q.getProperty ("value") > 0.5f) add (ids::scale, 1.0f); state.removeChild (q, nullptr); }
    if (auto m = value (ids::oldMidiStep); m.isValid()) { if ((float) m.getProperty ("value") > 0.5f) add (ids::midiKeys, (float) ids::keysStep); state.removeChild (m, nullptr); }
}
} // namespace

void Sq10Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0) return;
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid()) return;
    if ((int) state.getProperty ("stateVersion", 1) < 2) migrateFrom1 (state);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("program", 0));
    // stateVersion 3 (0.3.3): the editor is on the MS-50's scale, 1085 wide at 100%; before, 1240 was 100%
    const int savedWidth = (int) state.getProperty ("editorWidth", 1085);
    editorWidth.store (juce::jlimit (600, 3200, (int) state.getProperty ("stateVersion", 1) < 3 ? juce::roundToInt (savedWidth * 0.875) : savedWidth));
    currentUserPreset = state.getProperty ("userPreset", juce::String()).toString();
    const bool hasCables = state.hasProperty ("cables");
    const auto cables = state.getProperty ("cables", juce::String()).toString();
    const auto bankTree = state.getChildWithName ("Bank");
    state.removeChild (bankTree, nullptr);

    // the bank first, so that the pattern parameter finds its pattern playing
    float k[kKnobs];
    getKnobs (k);
    for (const auto& c : state)
        for (int i = 0; i < kKnobs; ++i)
            if (c.getProperty ("id").toString() == ids::stepKnob (i / 12, i % 12)) k[i] = juce::jlimit (0.0f, 1.0f, (float) c.getProperty ("value"));
    loadBank (bankTree, k);

    apvts.replaceState (state);
    // A switch the host left between its two positions is not moved by replaceState when the saved
    // value is the one the tree already holds: set every parameter from the saved tree itself.
    for (const auto& child : state)
        if (auto* q = apvts.getParameter (child.getProperty ("id").toString()))
        {
            const float v = q->convertTo0to1 ((float) child.getProperty ("value", q->convertFrom0to1 (q->getDefaultValue())));
            if (std::abs (q->getValue() - v) > 1e-6f) q->setValueNotifyingHost (v);
        }
    for (const char* key : { ids::startStop, ids::step, ids::restart })
        if (auto* t = apvts.getParameter (key)) t->setValueNotifyingHost (0.0f);
    syncStepParams();
    if (hasCables) setPatch (patchFromString (cables), false);
    undoStack.clear();
}

//==============================================================================
juce::File Sq10Processor::dataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Contenu").getChildFile ("SQ-10");
}
juce::File Sq10Processor::userPresetFolder() { return dataFolder().getChildFile ("Presets"); }

juce::StringArray Sq10Processor::userPresetNames()
{
    juce::StringArray names;
    for (const auto& file : userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.sq10"))
        names.add (file.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

// A program file: the parameters as 0..1 values (version 2: plain values for the choices and numbers), the cables, the bank.
bool Sq10Processor::saveUserPreset (const juce::String& name)
{
    const auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty() || ! userPresetFolder().createDirectory()) return false;
    juce::XmlElement xml ("SQ10Preset");
    xml.setAttribute ("version", 2);
    xml.setAttribute ("name", safe);
    xml.setAttribute ("cables", patchToString (getPatch()));
    for (auto* p : getParameters())
        if (auto* q = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! ids::isKey (q->paramID) && ! ids::isInstrumentSetting (q->paramID))
                xml.setAttribute (q->paramID, (double) q->convertFrom0to1 (q->getValue()));
    xml.addChildElement (saveBank().createXml().release());
    if (! xml.writeTo (userPresetFolder().getChildFile (safe + ".sq10"))) return false;
    currentUserPreset = safe;
    return true;
}

bool Sq10Processor::loadUserPreset (const juce::String& name)
{
    const auto xml = juce::parseXML (userPresetFolder().getChildFile (name + ".sq10"));
    if (xml == nullptr || ! xml->hasTagName ("SQ10Preset")) return false;
    const bool plain = xml->getIntAttribute ("version", 1) >= 2;   // version 1 stored 0..1
    auto valueOf = [&xml, plain] (juce::RangedAudioParameter& q)
    {
        const double v = xml->getDoubleAttribute (q.paramID, q.convertFrom0to1 (q.getDefaultValue()));
        return plain || ! xml->hasAttribute (q.paramID) ? (float) v : q.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, (float) v));
    };
    float k[kKnobs];
    for (int i = 0; i < kKnobs; ++i)
        if (auto* q = apvts.getParameter (ids::stepKnob (i / 12, i % 12))) k[i] = valueOf (*q);
    pushUndo (false);
    loadBank (xml->getChildByName ("Bank") != nullptr ? juce::ValueTree::fromXml (*xml->getChildByName ("Bank")) : juce::ValueTree(), k);
    for (auto* p : getParameters())
        if (auto* q = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! ids::isKey (q->paramID) && ! ids::isInstrumentSetting (q->paramID))
                setParam (q->paramID, valueOf (*q));
    syncStepParams();
    if (! plain && xml->getDoubleAttribute (ids::oldQuantise) > 0.5) setParam (ids::scale, 1.0f);
    setPatch (patchFromString (xml->getStringAttribute ("cables")), false);
    currentUserPreset = name;
    return true;
}

bool Sq10Processor::deleteUserPreset (const juce::String& name)
{
    if (currentUserPreset == name) currentUserPreset.clear();
    return userPresetFolder().getChildFile (name + ".sq10").deleteFile();
}

//==============================================================================
// The pattern as a MIDI clip: one note per step of A (A then B in the 24-step modes), at the scale, with the
// step's gate, ratchets and (when C is used) C as velocity. Steps are the host-tempo division, else sixteenths.
juce::File Sq10Processor::writeMidiClip() const
{
    constexpr int ppqTicks = 960;
    const int lock = juce::roundToInt (param (ids::tempoLock));
    const double stepTicks = ppqTicks / (lock > 0 ? kStepsPerBeat[lock] : 4.0);
    const bool series = sq10::isSeries (juce::roundToInt (param (ids::mode)));
    const auto pat = getPattern (currentPattern());
    const int scaleIndex = juce::roundToInt (param (ids::scale));
    const auto mask = scaleIndex == 0 ? 0xfff : sq10::scaleMask (scaleIndex, juce::roundToInt (param (ids::key)));
    const double dutyVolts = Engine::kDutyTop + (Engine::kDutyBottom - Engine::kDutyTop) * param (ids::duty);
    const double duty = juce::jlimit (0.05, 1.0, (Engine::kRampTop - dutyVolts) / (Engine::kRampTop - Engine::kRampBottom));
    bool useC = false;
    for (int i = 0; i < sq10::kSteps; ++i) useC = useC || pat.knob[24 + i] > 0.01f;

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent (500000), 0.0);
    for (int n = 0; n < (series ? 24 : 12); ++n)
    {
        const int row = n < 12 ? 0 : 1, s = n % 12;
        const auto& st = pat.step[s];
        if (st.chance == 0) continue;
        const bool range5 = param (row == 0 ? ids::rangeA : ids::rangeB) > 0.5f;
        const int note = juce::jlimit (0, 127, kMidiNoteAtZeroVolts + sq10::nearestInScale ((std::uint16_t) mask, sq10::voltsForKnob (row, pat.knob[row * 12 + s], range5) * 12.0));
        const int vel = useC ? juce::jlimit (1, 127, 1 + juce::roundToInt (pat.knob[24 + s] * 126.0f)) : 100;
        const int r = juce::jlimit (1, 4, (int) st.ratchet);
        const double gate = st.gate > 0 ? st.gate / 100.0 : duty;
        for (int j = 0; j < r; ++j)
        {
            const double on = (n + (double) j / r) * stepTicks;
            seq.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) vel), on);
            seq.addEvent (juce::MidiMessage::noteOff (1, note), on + juce::jmax (1.0, stepTicks / r * gate - 1.0));
        }
    }
    seq.updateMatchedPairs();
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppqTicks);
    file.addTrack (seq);
    const auto out = dataFolder().getChildFile ("Clips").getChildFile ("SQ-10 pattern " + juce::String (currentPattern() + 1) + ".mid");
    out.getParentDirectory().createDirectory();
    out.deleteFile();
    juce::FileOutputStream stream (out);
    if (! stream.openedOk() || ! file.writeTo (stream)) return {};
    return out;
}

// A clip in: its first notes in time order (the highest of a chord) to A (then B in the 24-step modes),
// folded by octaves into +/-5 V; velocity to C.
bool Sq10Processor::readMidiClip (const juce::File& f)
{
    juce::FileInputStream in (f);
    juce::MidiFile file;
    if (! in.openedOk() || ! file.readFrom (in)) return false;
    juce::MidiMessageSequence all;
    for (int t = 0; t < file.getNumTracks(); ++t) all.addSequence (*file.getTrack (t), 0.0);
    all.sort();
    std::vector<std::pair<int, int>> notes;   // note, velocity
    double lastTime = -1.0;
    for (const auto* e : all)
    {
        if (! e->message.isNoteOn()) continue;
        if (std::abs (e->message.getTimeStamp() - lastTime) < 1.0 && ! notes.empty())
        {
            if (e->message.getNoteNumber() > notes.back().first) notes.back() = { e->message.getNoteNumber(), e->message.getVelocity() };
            continue;
        }
        notes.push_back ({ e->message.getNoteNumber(), e->message.getVelocity() });
        lastTime = e->message.getTimeStamp();
    }
    if (notes.empty()) return false;
    const bool series = sq10::isSeries (juce::roundToInt (param (ids::mode)));
    float k[kKnobs];
    getKnobs (k);
    for (int n = 0; n < (int) notes.size() && n < (series ? 24 : 12); ++n)
    {
        int semis = notes[(size_t) n].first - kMidiNoteAtZeroVolts;
        while (semis > 60) semis -= 12;
        while (semis < -60) semis += 12;
        const int row = n < 12 ? 0 : 1, s = n % 12;
        k[row * 12 + s] = sq10::knobForRowVolts (row, semis / 12.0, param (row == 0 ? ids::rangeA : ids::rangeB) > 0.5f);
        k[24 + s] = (float) notes[(size_t) n].second / 127.0f;
    }
    setKnobs (k);
    return true;
}

juce::AudioProcessorEditor* Sq10Processor::createEditor() { return new Sq10Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Sq10Processor(); }
