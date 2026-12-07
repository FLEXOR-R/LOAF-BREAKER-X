// LOAF BREAKER X: the plugin as a host drives it, without a host. It plays through processBlock (a playhead moving
// like a DAW's, MIDI in), imports a break and a sample from files, saves its state and reads it back into a new
// instance (as a project saved and opened again), and saves a picture of its window (docs/window.png).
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

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static File writeTone(const File& f, double secs, double hz, double rate) {
    f.deleteFile();
    std::unique_ptr<OutputStream> os = std::make_unique<FileOutputStream>(f);
    WavAudioFormat wav;
    auto w = wav.createWriterFor(os, AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(16));
    AudioBuffer<float> b(2, (int)(secs * rate));
    for (int i = 0; i < b.getNumSamples(); ++i) {
        float t = (float)i / (float)rate, v = 0.5f * std::sin(6.2831853f * (float)hz * t) * std::exp(-4.0f * std::fmod(t, 0.25f));
        b.setSample(0, i, v); b.setSample(1, i, v);
    }
    w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    return f;
}

static float play(Processor& p, Head& head, int blocks, double fs, int blk, int noteAt = -1, int note = 60) {
    AudioBuffer<float> buf(2, blk);
    MidiBuffer midi;
    float peak = 0;
    for (int b = 0; b < blocks; ++b) {
        midi.clear();
        if (b == noteAt) midi.addEvent(MidiMessage::noteOn(1, note, (uint8)100), 10);
        if (b == noteAt + 20) midi.addEvent(MidiMessage::noteOff(1, note), 10);
        p.processBlock(buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < blk; ++i) { float v = buf.getSample(c, i); if (!std::isfinite(v)) return 99; peak = jmax(peak, std::abs(v)); }
        head.ppq += blk * head.bpm / 60.0 / fs;
    }
    return peak;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;
    String out = argc > 1 ? argv[1] : "snap.png";
    const double fs = 48000;
    const int blk = 512;
    std::unique_ptr<Processor> p(dynamic_cast<Processor*>(createPluginFilter()));
    p->setPlayConfigDetails(0, 2, fs, blk);
    p->prepareToPlay(fs, blk);
    Head head;
    p->setPlayHead(&head);
    p->engine.nextPattern.store(7);   // AMEN SEQ: the break's roles
    float peak = play(*p, head, (int)(fs * 5.6 / blk), fs, blk, 40);
    std::printf("plugin: %d breaks, peak %.2f\n", p->breakCount(), peak);
    CHECK(p->breakCount() == 6, "%d built-in breaks", p->breakCount());
    CHECK(peak > 0.05f && peak <= 1.0f, "peak %.2f", peak);
    CHECK(p->getLatencySamples() == p->engine.latency() && p->getLatencySamples() > 0, "latency told the host: %d", p->getLatencySamples());
    // a pattern picked by MIDI note 3 (pattern 4) comes in at the pattern's end
    play(*p, head, 4, fs, blk, 0, 3);
    CHECK(p->engine.nextPattern.load() == 3 || p->engine.patternNow.load() == 3, "MIDI note 3 asked nothing");

    // imports: a break of 2 bars at 160 BPM named so, a snare sample
    File tmp = File::getSpecialLocation(File::tempDirectory).getChildFile("lbx_test");
    tmp.createDirectory();
    File bf = writeTone(tmp.getChildFile("MY BREAK 160.wav"), 3.0, 220.0, 44100);
    File sf = writeTone(tmp.getChildFile("snare.wav"), 0.2, 900.0, 48000);
    String e1 = p->importBreak(bf), e2 = p->importSample(1, sf);
    CHECK(e1.isEmpty() && e2.isEmpty(), "imports: %s %s", e1.toRawUTF8(), e2.toRawUTF8());
    const lbx::Break* ub = p->breakAt(p->breakIndex());
    CHECK(ub && ub->user && ub->bars == 2 && std::abs(ub->bpm - 160.0f) < 0.5f, "the break imported: %d bars, %.1f BPM",
          ub ? ub->bars : 0, ub ? ub->bpm : 0.0f);
    peak = play(*p, head, 100, fs, blk);
    CHECK(peak > 0.05f && peak <= 1.0f, "with the imports: peak %.2f", peak);
    // edits and the state: into a new instance
    p->model[12].s[lbx::L_KICK][5].v = 1;
    p->model[12].s[lbx::L_KICK][5].rat = 3;
    p->model[12].len[lbx::L_HAT] = 7;
    p->toggleRole(3, lbx::R_S);
    uint8_t role3 = ub->roles[3];
    MemoryBlock st;
    p->getStateInformation(st);
    std::printf("state: %d KB\n", (int)st.getSize() / 1024);
    std::unique_ptr<Processor> q(dynamic_cast<Processor*>(createPluginFilter()));
    q->setPlayConfigDetails(0, 2, fs, blk);
    q->prepareToPlay(fs, blk);
    q->setStateInformation(st.getData(), (int)st.getSize());
    CHECK(q->model[12].s[lbx::L_KICK][5].v == 1 && q->model[12].s[lbx::L_KICK][5].rat == 3, "the state lost a step");
    CHECK(q->model[12].len[lbx::L_HAT] == 7, "the state lost a lane's length");
    CHECK(q->breakCount() == 7, "the imported break wasn't kept (%d breaks)", q->breakCount());
    const lbx::Break* qb = q->breakAt(q->breakIndex());
    CHECK(qb && qb->user && qb->name == "MY BREAK 160" && qb->roles[3] == role3, "the break picked after reading: %s",
          qb ? qb->name.c_str() : "none");
    CHECK(q->sampleAt(1) && q->sampleAt(1)->name == "SNARE" && std::abs(q->sampleAt(1)->len() - 9600) < 4, "the snare sample wasn't kept");
    Head h2;
    q->setPlayHead(&h2);
    peak = play(*q, h2, 100, fs, blk);
    CHECK(peak > 0.05f && peak <= 1.0f, "read back: peak %.2f", peak);
    tmp.deleteRecursively();

    // outputs of their own, as a DAW turns them on: the break leaves the main and comes out on its own
    {
        std::unique_ptr<Processor> m(dynamic_cast<Processor*>(createPluginFilter()));
        auto layout = m->getBusesLayout();
        for (int b = 1; b < layout.outputBuses.size(); ++b) layout.outputBuses.getReference(b) = AudioChannelSet::stereo();
        CHECK(m->setBusesLayout(layout), "the outputs of their own refused");
        m->prepareToPlay(fs, blk);
        Head h3;
        m->setPlayHead(&h3);
        m->engine.nextPattern.store(0);
        AudioBuffer<float> big(m->getTotalNumOutputChannels(), blk);
        MidiBuffer mid;
        float mainBrk = 0, own = 0;
        for (int b = 0; b < 200; ++b) {
            m->processBlock(big, mid);
            auto mb = m->getBusBuffer(big, false, 0), bb = m->getBusBuffer(big, false, 3);
            for (int i = 0; i < blk; ++i) { own = jmax(own, std::abs(bb.getSample(0, i))); mainBrk = jmax(mainBrk, std::abs(mb.getSample(0, i))); }
            h3.ppq += blk * h3.bpm / 60.0 / fs;
        }
        std::printf("outputs: %d channels, the break's own peak %.2f, the main (all three on their own) %.2f\n", big.getNumChannels(), own, mainBrk);
        CHECK(big.getNumChannels() == 8 && own > 0.05f, "the break's own output is silent");
    }

    // the window (the first instance: AMEN SEQ, the imports)
    p->engine.nextPattern.store(7);
    p->selectBreak(0);
    play(*p, head, 60, fs, blk);
    std::unique_ptr<AudioProcessorEditor> ed(p->createEditor());
    ed->setSize(Editor::W, Editor::H);
    if (auto* m = dynamic_cast<Editor*>(ed.get())) ignoreUnused(m);
    Image img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.0f);
    File f = File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    FileOutputStream os(f);
    PNGImageFormat().writeImageToStream(img, os);
    std::printf("window: %s\n", f.getFullPathName().toRawUTF8());
    ed.reset();
    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
