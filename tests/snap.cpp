// LOAF BREAKER X: the plugin as a host drives it, without a host. It plays four bars through processBlock (a playhead
// moving like a DAW's, MIDI in), checks the sound, and saves a picture of the window (tests/snap.cpp: CI and the README).
#include "plugin/PluginEditor.h"

using namespace juce;

struct Head : AudioPlayHead {
    double ppq = 0, bpm = 172;
    bool playing = true;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo i;
        i.setIsPlaying(playing); i.setPpqPosition(ppq); i.setBpm(bpm);
        return i;
    }
};

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;
    String out = argc > 1 ? argv[1] : "snap.png";
    std::unique_ptr<Processor> p(dynamic_cast<Processor*>(createPluginFilter()));
    const double fs = 48000;
    const int blk = 512;
    p->setPlayConfigDetails(0, 2, fs, blk);
    p->prepareToPlay(fs, blk);
    Head head;
    p->setPlayHead(&head);
    p->engine.nextPattern.store(2);
    AudioBuffer<float> buf(2, blk);
    MidiBuffer midi;
    float peak = 0;
    bool bad = false;
    for (int b = 0; b < (int)(fs * 5.6 / blk); ++b) {
        midi.clear();
        if (b == 40) midi.addEvent(MidiMessage::noteOn(1, 60, (uint8)100), 10);   // a slice held by MIDI
        if (b == 60) midi.addEvent(MidiMessage::noteOff(1, 60), 10);
        p->processBlock(buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < blk; ++i) { float v = buf.getSample(c, i); if (!std::isfinite(v)) bad = true; peak = jmax(peak, std::abs(v)); }
        head.ppq += blk * head.bpm / 60.0 / fs;
    }
    std::printf("plugin: %zu breaks, peak %.2f%s\n", p->breaks.size(), peak, bad ? ", NaN!" : "");
    int fails = (p->breaks.size() == 6 ? 0 : 1) + (peak > 0.05f && peak <= 1.0f && !bad ? 0 : 1);
    // its state out and back in
    MemoryBlock st;
    p->engine.patterns[7].set(lbx::L_KICK, 5, 2);
    p->getStateInformation(st);
    p->engine.patterns[7].set(lbx::L_KICK, 5, 0);
    p->setStateInformation(st.getData(), (int)st.getSize());
    if (p->engine.patterns[7].get(lbx::L_KICK, 5) != 2) { std::printf("FAIL: the state lost a step\n"); ++fails; }
    // the window
    std::unique_ptr<AudioProcessorEditor> ed(p->createEditor());
    ed->setSize(Editor::W, Editor::H);
    Image img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.0f);
    File f = File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    FileOutputStream os(f);
    PNGImageFormat().writeImageToStream(img, os);
    std::printf("window: %s\n", f.getFullPathName().toRawUTF8());
    ed.reset();
    p->releaseResources();
    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
