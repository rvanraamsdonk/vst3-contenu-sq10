#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "../core/Presets.h"

namespace ids
{
    // The 36 voltage control knobs are "a1".."a12", "b1".."b12", "c1".."c12".
    inline juce::String stepKnob (int row, int step) { return juce::String::charToString ((juce::juce_wchar) ('a' + row)) + juce::String (step + 1); }
    inline constexpr const char* rangeA = "rangeA";
    inline constexpr const char* rangeB = "rangeB";
    inline constexpr const char* clock = "clock";
    inline constexpr const char* portA = "portamentoA";
    inline constexpr const char* portB = "portamentoB";
    inline constexpr const char* duty = "duty";
    inline constexpr const char* mode = "mode";
    inline constexpr const char* startStop = "startStop";   // the two keys: held, not latched
    inline constexpr const char* step = "step";
    // settings sheet, this program
    inline constexpr const char* seriesSplit = "seriesSplit";
    // rear panel, this program (not on the SQ-10; the defaults are the hardware)
    inline constexpr const char* scale = "scale";
    inline constexpr const char* key = "key";
    inline constexpr const char* scaleRows = "scaleRows";
    inline constexpr const char* swing = "swing";
    inline constexpr const char* mutate = "mutate";
    inline constexpr const char* pattern = "pattern";
    inline constexpr const char* chain = "chain";
    inline constexpr const char* morph = "morph";
    inline constexpr const char* morphOn = "morphOn";
    inline juce::String length (int row) { return juce::String ("length") + "ABC"[row]; }
    inline juce::String divide (int row) { return juce::String ("divide") + "ABC"[row]; }
    // the playing pattern's step data, for the host's automation and modulators: field 0 ratchet, 1 chance, 2 gate, 3 slide
    inline juce::String stepData (int field, int i) { static const char* const f[4] = { "ratchet", "chance", "gate", "slide" }; return f[field] + juce::String (i + 1); }
    inline constexpr const char* transpose = "transpose";
    inline constexpr const char* restart = "restart";
    // settings sheet, instrument: saved with the project, not in programs
    inline constexpr const char* transport = "hostTransport";
    inline constexpr const char* tempoLock = "tempoLock";
    inline constexpr const char* midiKeys = "midiKeys";
    inline constexpr const char* keyRestart = "keyRestart";
    inline constexpr const char* transposeB = "transposeB";
    inline constexpr const char* patternKeys = "patternKeys";
    inline constexpr const char* midiOut = "midiOut";
    inline constexpr const char* ccB = "ccB";
    inline constexpr const char* ccC = "ccC";
    inline constexpr const char* pitchLaw = "pitchLaw";
    inline constexpr const char* fullScale = "fullScale";
    inline constexpr const char* drift = "drift";
    inline bool isInstrumentSetting (const juce::String& id)
    {
        for (const char* s : { transport, tempoLock, midiKeys, keyRestart, transposeB, patternKeys, midiOut, ccB, ccC, pitchLaw, fullScale, drift })
            if (id == s) return true;
        return false;
    }
    inline bool isKey (const juce::String& id) { return id == startStop || id == step || id == restart; }

    // What incoming notes do ("MIDI keys")
    enum MidiKeys { keysOff, keysStep, keysTranspose, keysHold, keysJump, keysRecord };
    // Old parameters, read from earlier states and programs
    inline constexpr const char* oldQuantise = "quantise";
    inline constexpr const char* oldMidiStep = "midiStep";
}

class Sq10Processor : public juce::AudioProcessor, private juce::VST3ClientExtensions
{
public:
    // The input bus is a side-chain (VST3 aux bus), not a main input: only then does Cubase show the side-chain key.
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }
    bool getPluginHasMainInput() const override { return false; }

    static constexpr int stateVersion = 3;         // 2 (0.3.0): patterns, snapshots, step data; tempo choices; MIDI keys. 3 (0.3.3): editor width in the MS-50's units
    static constexpr int kNumOutChannels = 8;      // A, multiple trigger; B, C; mixer, positive gate; velocity, mod wheel
    static constexpr int kMidiNoteAtZeroVolts = 60;
    static constexpr int kPatterns = 16, kKnobs = 3 * sq10::kSteps;
    static constexpr int kStepData = 4 * sq10::kSteps;   // ratchet, chance, gate and slide of each step
    static constexpr int kFirstPatternNote = 36;   // C1..D#2 pick patterns 1..16

    // A pattern: the 36 voltage controls and the rear panel's step data.
    struct Pattern
    {
        float knob[kKnobs] = {};
        sq10::Params::Step step[sq10::kSteps];
    };

    Sq10Processor();
    ~Sq10Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SQ-10"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) sq10::factoryPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Cables. The editor works on a copy and hands the whole patch back.
    sq10::Patch getPatch() const;
    void setPatch (const sq10::Patch&, bool undoable = true);
    static juce::String patchToString (const sq10::Patch&);
    static sq10::Patch patchFromString (const juce::String&);
    std::atomic<int> patchSerial { 0 };            // counts changes, so an open editor follows them

    // ---- Undo (message thread): cable changes and the rear panel's edits to knobs and steps
    juce::String undoName() const;                 // empty: nothing to undo
    void undo();

    // ---- The voltage controls as a whole (message thread): row tools, MIDI clips, snapshots
    void getKnobs (float* k36) const;
    void setKnobs (const float* k36, bool undoable = true);
    void applyRowTool (int tool, int row);
    void copyRow (int from, int to, int semitones);

    // ---- Patterns and step data (message thread; the audio thread switches patterns at the end of a pass)
    int currentPattern() const { return patternNow.load(); }
    Pattern getPattern (int index) const;          // the current one with the knobs as they are
    void copyPatternTo (int index);
    sq10::Params::Step getStep (int i) const;
    void setStep (int i, sq10::Params::Step, bool undoable = true);

    // ---- Snapshots A and B, for MORPH
    void storeSnapshot (int which);
    bool hasSnapshot (int which) const { return snapshotSet[which]; }
    float morphedKnob (int k) const;               // what a knob gives while MORPH is on

    // ---- MIDI clips: the pattern out as a file, a file in as the pattern
    juce::File writeMidiClip() const;
    bool readMidiClip (const juce::File&);

    // ---- Edits the audio thread made (step record, mutation, a pattern change): applied to the parameters here
    void applyAudioEdits();
    std::atomic<int> recordStep { -1 };            // step record: the next step (0..23), else -1

    // ---- Your own programs: one small file each in the user's application data folder.
    static juce::File dataFolder();
    static juce::File userPresetFolder();
    static juce::StringArray userPresetNames();
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String currentUserPreset;                // empty while a factory program is selected

    static double voltsPerFullScale (int choice) { return choice == 1 ? 10.0 : 4.0; }

    juce::AudioProcessorValueTreeState apvts;

    // For the editor: bits 0..11 step LEDs, 12 A, 13 B, 14 clock, 15 running; the outputs in volts; MIDI lamp
    std::atomic<int> lamps { 0 };
    std::atomic<float> voltsA { 0.0f }, voltsB { 0.0f }, voltsC { 0.0f };
    std::atomic<float> clockHz { 0.0f };
    std::atomic<int> midiActivity { 0 };
    std::atomic<int> editorWidth { 1085 };
    std::atomic<bool> showRear { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties buses();
    void readParams (sq10::Params&) const;
    void applyPreset (const sq10::Preset&);
    void handleMidi (const juce::MidiMessage&);
    void writeKnob (int k, float v);                       // audio thread
    void switchPattern (int to);                           // audio thread, bank locked
    juce::ValueTree saveBank() const;
    void loadBank (const juce::ValueTree&, const float* k36);
    void resetBank (const float* k36);
    float param (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void setParam (const juce::String& id, float value);

    struct UndoEntry { bool cables; sq10::Patch patch; Pattern pattern; };
    void pushUndo (bool cables);

    sq10::Engine engine;
    sq10::Params live;                             // audio thread: what the engine has, knobs smoothed
    int currentProgram = 0;

    juce::SpinLock patchLock;
    sq10::Patch patch;                             // guarded by patchLock
    std::atomic<bool> patchChanged { true };
    std::vector<UndoEntry> undoStack;              // message thread

    // Patterns: guarded by bankLock; the audio thread only tries it
    mutable juce::SpinLock bankLock;
    Pattern bank[kPatterns];
    float snapshot[2][kKnobs] = {};
    bool snapshotSet[2] = { false, false };
    std::atomic<int> patternNow { 0 };
    int patternSeen = 0;                           // the pattern parameter's value last seen (under bankLock)
    int patternQueued = -1;                        // audio thread: waits for the end of the pass

    // Audio thread to message thread: knob writes (0..35), the pattern parameter (kKnobs), step data (after it)
    struct Edit { int target; float value; };
    juce::AbstractFifo editFifo { 1024 };
    Edit edits[1024];
    struct EditTimer : juce::Timer { Sq10Processor& p; explicit EditTimer (Sq10Processor& o) : p (o) {} void timerCallback() override { p.applyAudioEdits(); } } editTimer { *this };

    std::atomic<float>* rawStep[3][sq10::kSteps] = {};
    std::atomic<float>* rawStepData[kStepData] = {};
    void syncStepParams();                         // message thread: the step parameters follow the pattern that plays
    std::atomic<bool> stepParamsStale { false };   // a bank was loaded: until syncStepParams the parameters do not write into it
    std::atomic<float>* rawRangeA = nullptr, *rawRangeB = nullptr, *rawClock = nullptr, *rawPortA = nullptr, *rawPortB = nullptr,
                       *rawDuty = nullptr, *rawMode = nullptr, *rawStartStop = nullptr, *rawStepKey = nullptr, *rawSeriesSplit = nullptr;
    // audio thread
    float target[kKnobs] = {}, lastRaw[kKnobs] = {};
    int lastStepData[kStepData] = {};              // the step parameters as last seen
    bool restartWasDown = false;
    sq10::Params::Step steps[sq10::kSteps];
    float snap[2][kKnobs] = {};
    int heldNotes = 0;                             // MIDI keys: STEP
    int held[16] = {}, numHeld = 0;                // MIDI keys: transpose, last note first
    double transposeVolts = 0.0;
    float velocityVolts = 0.0f, wheelVolts = 0.0f;
    bool hostWasPlaying = false;
    bool trigWasLow = false;
    int soundingNote = -1, sentBend = 8192, sentCC[2] = { -1, -1 };
    int recordAt = 0, lastMidiKeys = 0;
    float knobSmooth = 1.0f;
    sq10::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sq10Processor)
};
