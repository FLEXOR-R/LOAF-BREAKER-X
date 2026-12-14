// LOAF BREAKER X: the plugin around the engine. Its settings are the host's parameters (automation); the patterns,
// the breaks and samples imported are kept in the project (the state: the audio as FLAC inside it).
// MIDI in: 0-15 the patterns (in at the pattern's end), 36 kick, 38 snare, 42 hat, 46 open hat, 39 clap, 48 up the
// slices, held as long as the note.
#pragma once
#include "engine/Presets.h"
#include "engine/Loudness.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>

class Processor : public juce::AudioProcessor, private juce::Timer {
public:
    Processor();
    ~Processor() override;
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    // the main output, stereo; KICK, DRUMS, BREAK outputs of their own, off unless the DAW turns them on (an element
    // sent there leaves the main mix)
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
        for (int i = 1; i < l.outputBuses.size(); ++i)
            if (!l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
        return true;
    }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LOAF BREAKER X"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }   // (the FM-1 as a controller: its LEDs, its keepalive)
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState params;
    lbx::Engine engine;
    std::atomic<bool> hostPlaying{false}, dawHeard{true}, loudReset{false};
    std::atomic<float> lufsM{-99}, lufsS{-99}, lufsI{-99}, lufsTP{-99};   // the output's loudness (shown only)

    // the message thread's side
    lbx::Pattern model[lbx::kPatterns];   // what the window edits; commit() hands one to the audio thread
    void commit(int i);
    // UNDO / REDO of the patterns (the window's thread): every commit that changed a pattern is a step; edits of the same
    // pattern within 600 ms one step (a drag); 200 kept. They return the pattern changed back (-1: nothing to undo)
    int undo();
    int redo();
    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    void applyKickPreset(int i);
    void applyKick(const lbx::KickParams& k);       // the KICK knobs set to a whole kick (told to the host)
    // the kick memories M1-M8: the knobs stored, recalled; a pattern may play one (Pattern.kick)
    lbx::KickParams kmem[lbx::kKickMems];
    bool kmemSet[lbx::kKickMems] = {};
    void storeKickMem(int i);
    bool recallKickMem(int i);
    void applyDrumPreset(int d, int i);   // 0 snare, 1 hat, 2 clap; lbx::drumPresets
    lbx::KickParams currentKick() const;            // the kick as its knobs are now (the screen's pictures)
    lbx::DrumParams currentDrum(int d) const;       // 0 snare, 1 hat, 2 clap
    float param(const char* id) const { return params.getRawParameterValue(id)->load(); }
    int breakCount() const { return (int)list.size(); }
    const lbx::Break* breakAt(int i) const { return i >= 0 && i < (int)list.size() ? list[(size_t)i] : nullptr; }
    // a pattern's break: its own, else the BREAK selector's; the one the window shows: the edited pattern's
    const lbx::Break* breakFor(int pattern) const {
        int a = pattern >= 0 && pattern < lbx::kPatterns ? model[pattern].brkA : 0;
        const lbx::Break* b = a ? breakAt(a - 1) : nullptr;
        return b ? b : breakAt(breakIndex());
    }
    std::atomic<int> uiPattern{0};   // the pattern the window edits
    const lbx::Break* breakShown() const { return breakFor(uiPattern.load()); }
    int shownIndex() const {   // the shown break's place in the list
        int p = uiPattern.load(), a = p >= 0 && p < lbx::kPatterns ? model[p].brkA : 0;
        return a && breakAt(a - 1) ? a - 1 : breakIndex();
    }
    int breakIndex() const;
    void selectBreak(int i);
    juce::String importBreak(const juce::File&);            // "" or what went wrong
    juce::String importSample(int lane, const juce::File&);  // lane 0 kick, 1 snare, 2 hat, 3 clap
    void clearSample(int lane);
    const lbx::SampleData* sampleAt(int lane) const { return cur[lane]; }
    void setBreakTiming(int bars, float bpm);                // the break shown: a new copy, its slices again
    void toggleRole(int slice, uint8_t role);                // the break shown
    static bool canImport(const juce::String& path);
    // the black keys: 12 keys, each a function (lbx::PF_*), held or latched; MIDI notes 16-27 play them too
    static constexpr int kPads = 12;
    std::atomic<uint8_t> padFn[kPads];
    bool padLatch[kPads] = {};
    void padSet(int i, bool on);                    // the window: a key down or up (latched: a press toggles)
    bool padIsOn(int i) const { return (padUi >> i) & 1u; }
    void setPadFn(int i, int fn) { padFn[i].store((uint8_t)fn); padOff(i); }
    void setPadLatch(int i, bool l) { padLatch[i] = l; padOff(i); }
    uint32_t kickSolo(uint32_t on, int j) const;   // X2 X4 TRI latched: one at a time
    void padOff(int i) { padUi &= ~(1u << i); engine.liveUi.store(padMask(padUi)); }
    juce::File exportMidi(int pattern, int bars);   // the pattern as a .mid (a temporary file, to drag into the DAW)
    static juce::File presetFolder();               // Documents/LOAF BREAKER X/Presets
    bool savePreset(const juce::File&);             // the whole plugin, as the DAW's project keeps it
    bool loadPreset(const juce::File&);

private:
    void timerCallback() override;
    void onMidi(const juce::MidiMessage&, const lbx::Transport&, int dawMode);
    lbx::Loudness loud;
    uint32_t padUi = 0, padMidi = 0;
public:
    // THE FM-1 AS A CONTROLLER (the firmware's CONTROLLER, 0.9.79: channel 16 both ways). On (the parameter fm1): CC 127 1
    // every second (the FM-1 goes quiet and sends its controls), CC 127 0 when turned off; in, its buttons (notes 0-13),
    // keys (16-42, by position F3..G5), encoders (CC 16-22, 64 + detents), MASTER (CC 25 its low 3 bits, CC 24 the rest);
    // out, its LEDs (notes: 0-13 the buttons, 14 PLAY's green, 16-42 the keys; velocity 1 the glow, 2 mid, 3 lit, off 0)
    std::atomic<bool> fm1Linked{false};   // the FM-1 answered within 3 s
    std::atomic<int> fm1Enc[7];           // detents waiting for the window's thread (SELECT ALGO PRESET K1-K4)
    std::atomic<int> fm1Master{-1};       // MASTER 0..1023 waiting, or -1
    void fm1Apply();                      // its encoders and MASTER into the parameters (the window's thread: the timer)
    static int whiteOf(int pos);          // a key's place F3..G5 to its white key (0..15) or black key (0..10), else -1
    static int blackOf(int pos);
private:
    void fm1In(const juce::MidiMessage&);
    void fm1Block(juce::MidiBuffer& out, int n, double fs, bool playing);
    bool fm1WasOn = false;
    double fm1Keep = 1e9, fm1Since = 1e9;  // samples since the last keepalive sent, since the FM-1's last word
    uint32_t fm1Btn = 0, ctlPad = 0;
    int fm1MasterLo = 0, fm1HeldKey = -1, fm1Preset = 0;
    int8_t ledB[15], ledK[27];             // the LEDs as last sent (-1: not yet)
    std::vector<std::pair<int, lbx::Pattern>> undoStack, redoStack;
    lbx::Pattern committed[lbx::kPatterns];
    bool undoOn = false;
    int lastUndoIdx = -1;
    juce::uint32 lastUndoMs = 0;
    void undoReset() { undoStack.clear(); redoStack.clear(); for (int i = 0; i < lbx::kPatterns; ++i) committed[i] = model[i]; }   // the keys on: the window's (message thread), MIDI's (audio thread)
    uint32_t padMask(uint32_t on) const;
    bool wasPlaying = false;
    double dawLastPpq = -1e9;   // the host's place at the last note on (CLIP GATE)
    float dawGain = 1.0f;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    bool readAudio(const juce::File&, double maxSecs, std::vector<float>& l, std::vector<float>& r, double& rate, juce::String& err);
    lbx::Break* addBreak(std::unique_ptr<lbx::Break>);
    void publishBreaks();
    juce::AudioFormatManager formats;
    std::vector<std::unique_ptr<lbx::Break>> owned;            // every break of the session (never freed while it runs)
    std::vector<lbx::Break*> list;                             // the ones offered, in order: built-in first
    std::array<std::atomic<const lbx::Break*>, 128> slots{};   // the audio thread's view of the list
    std::vector<std::unique_ptr<lbx::SampleData>> ownedSamples;
    const lbx::SampleData* cur[4] = {};
    uint32_t pending = 0;                                      // patterns the queue refused, sent again
    // every parameter's value, looked up once (the audio thread never builds a string)
    struct Raw {
        std::atomic<float> *k_tune, *k_drop, *k_dropms, *k_decay, *k_click, *k_punch, *k_drive, *k_disto, *k_type, *k_tone,
            *k_xsub, *k_eql, *k_eqm, *k_eqmhz, *k_eqh, *k_level, *k_body, *k_smp, *k_smptune, *d[3][4], *b_index, *b_level,
            *b_pitch, *b_filter, *b_keep, *duck, *swing, *m_kick, *m_drums, *master, *tempo, *daw;
    } raw{};
    std::map<std::string, std::atomic<float>*> more;   // (the later ones; looked up by a short key: no allocation)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
