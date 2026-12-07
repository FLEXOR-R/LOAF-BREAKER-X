// LOAF BREAKER X: the plugin around the engine. Its settings are the host's parameters (automation, presets); the
// patterns are kept in its state. MIDI in: 36 kick, 38 snare, 42 hat, 46 open hat, 39 clap; 48 up to 79 the slices,
// held as long as the note.
#pragma once
#include "engine/Presets.h"
#include <juce_audio_utils/juce_audio_utils.h>

class Processor : public juce::AudioProcessor {
public:
    Processor();
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LOAF BREAKER X"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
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
    std::vector<lbx::Break> breaks;
    std::atomic<bool> hostPlaying{false};
    void applyKickPreset(int i);   // the message thread

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    // every parameter's value, looked up once (the audio thread never builds a string)
    struct Raw {
        std::atomic<float> *k_tune, *k_drop, *k_dropms, *k_decay, *k_click, *k_punch, *k_drive, *k_disto, *k_type, *k_tone,
            *k_xsub, *k_eql, *k_eqm, *k_eqmhz, *k_eqh, *k_level, *d[3][4], *b_index, *b_level, *b_pitch, *b_filter, *duck,
            *swing, *m_kick, *m_drums, *master, *tempo;
    } raw{};
    int brkShown = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
