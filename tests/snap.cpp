// LOAF BREAKER X: the plugin as a host drives it, without a host. It plays through processBlock (a playhead moving
// like a DAW's, MIDI in), imports a break and a sample from files, saves its state and reads it back into a new
// instance (as a project saved and opened again), and saves a picture of its window (docs/window.png).
#include "plugin/PluginEditor.h"
#include "plugin/Panels.h"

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
    // the black keys: a function and a latch kept; a press on a latched key stays, a second lets go; MIDI 16-27 hold them
    p->setPadFn(2, lbx::PF_BMX);
    p->setPadLatch(0, true);
    p->padSet(0, true); p->padSet(0, false);
    CHECK(p->engine.liveUi.load() == lbx::pfBit(lbx::PF_R8), "a latched key didn't stay on (%u)", p->engine.liveUi.load());
    p->padSet(0, true); p->padSet(0, false);
    CHECK(p->engine.liveUi.load() == 0, "a latched key didn't let go");
    p->padSet(4, true);
    CHECK(p->engine.liveUi.load() == lbx::pfBit(lbx::PF_RISE), "key 5 isn't RISE");
    p->padSet(4, false);
    // X2 X4 TRI latched (keys 8 7 6): one on at a time; one held without LATCH over a latched one leaves it
    {
        auto lu = [&] { return p->engine.liveUi.load(); };
        uint32_t X2 = lbx::pfBit(lbx::PF_X2), X4 = lbx::pfBit(lbx::PF_X4), TRI = lbx::pfBit(lbx::PF_TRI);
        p->padSet(7, true); p->padSet(7, false);
        p->padSet(6, true); p->padSet(6, false);
        CHECK(lu() == X4, "X4 latched didn't turn X2 off (%u)", lu());
        p->padSet(5, true); p->padSet(5, false);
        CHECK(lu() == TRI, "TRI latched didn't turn X4 off (%u)", lu());
        p->padSet(5, true); p->padSet(5, false);
        p->setPadLatch(6, false);
        p->padSet(7, true); p->padSet(7, false);
        p->padSet(6, true);
        CHECK(lu() == (X2 | X4), "X4 held turned X2 latched off (%u)", lu());
        p->padSet(6, false);
        CHECK(lu() == X2, "X2 latched gone after X4 held (%u)", lu());
        p->padSet(7, true); p->padSet(7, false);
        p->setPadLatch(6, true);
        CHECK(lu() == 0, "the kick keys left on (%u)", lu());
    }
    {
        AudioBuffer<float> b2(2, blk);
        MidiBuffer m2;
        m2.addEvent(MidiMessage::noteOn(1, 16 + 10, (uint8)100), 3);
        m2.addEvent(MidiMessage::noteOn(1, 16 + 2, (uint8)100), 5);
        p->processBlock(b2, m2);
        CHECK(p->engine.liveMidi.load() == (lbx::pfBit(lbx::PF_KIL) | lbx::pfBit(lbx::PF_BMX)), "MIDI 26 and 18 didn't hold KIL and BMX (%u)", p->engine.liveMidi.load());
        m2.clear();
        m2.addEvent(MidiMessage::noteOff(1, 16 + 10), 3);
        m2.addEvent(MidiMessage::noteOff(1, 16 + 2), 4);
        p->processBlock(b2, m2);
        CHECK(p->engine.liveMidi.load() == 0, "MIDI note offs didn't let the keys go");
    }
    // UNDO / REDO: two quick edits of a pattern one step, another pattern's another; undone, redone
    {
        uint8_t v0 = p->model[6].s[lbx::L_SNARE][3].v, w0 = p->model[9].s[lbx::L_HAT][1].v;
        p->model[6].s[lbx::L_SNARE][3].v = v0 ? 0 : 1; p->commit(6);
        p->model[6].s[lbx::L_SNARE][4].v ^= 1; p->commit(6);   // (a drag: the same step)
        p->model[9].s[lbx::L_HAT][1].v = w0 ? 0 : 1; p->commit(9);
        int u1 = p->undo(), u2 = p->undo(), u3 = p->undo();
        bool back = p->model[6].s[lbx::L_SNARE][3].v == v0 && p->model[9].s[lbx::L_HAT][1].v == w0;
        int r1 = p->redo();
        bool again = p->model[6].s[lbx::L_SNARE][3].v != v0 && p->model[9].s[lbx::L_HAT][1].v == w0;
        p->redo();
        std::printf("UNDO: %d then %d then %d (nothing); back as before %s; REDO pattern %d %s\n", u1, u2, u3, back ? "yes" : "NO", r1, again ? "again" : "NOT AGAIN");
        CHECK(u1 == 9 && u2 == 6 && u3 == -1 && back && r1 == 6 && again, "UNDO / REDO");
    }
    // a kick memory and a pattern playing it: kept
    {
        auto* tp = dynamic_cast<RangedAudioParameter*>(p->params.getParameter("k_tune"));
        float was = tp->convertFrom0to1(tp->getValue());
        tp->setValueNotifyingHost(tp->convertTo0to1(55.0f));
        p->storeKickMem(4);
        tp->setValueNotifyingHost(tp->convertTo0to1(was));
        p->model[3].kick = 5; p->commit(3);
        p->model[3].brkB = (uint8_t)p->breakCount(); p->commit(3);   // SPLIT: B the imported break (the last one)
        p->model[5].brkA = 3; p->commit(5);                            // pattern 6's own break: the third
    }
    MemoryBlock st;
    p->getStateInformation(st);
    std::printf("state: %d KB\n", (int)st.getSize() / 1024);
    std::unique_ptr<Processor> q(dynamic_cast<Processor*>(createPluginFilter()));
    q->setPlayConfigDetails(0, 2, fs, blk);
    q->prepareToPlay(fs, blk);
    q->setStateInformation(st.getData(), (int)st.getSize());
    CHECK(q->model[12].s[lbx::L_KICK][5].v == 1 && q->model[12].s[lbx::L_KICK][5].rat == 3, "the state lost a step");
    CHECK(q->model[12].len[lbx::L_HAT] == 7, "the state lost a lane's length");
    CHECK(q->model[5].brkA == 3 && q->breakFor(5) == q->breakAt(2) && q->breakFor(4) == q->breakAt(q->breakIndex()), "the state lost a pattern's own break");
    CHECK(q->model[3].brkB == q->breakCount() && q->breakAt(q->model[3].brkB - 1)->name == "MY BREAK 160", "the state lost SPLIT's B (%d)", q->model[3].brkB);
    CHECK(q->kmemSet[4] && std::abs(q->kmem[4].tune - 55.0f) < 0.01f && !q->kmemSet[0] && q->model[3].kick == 5, "the state lost the kick memory");
    CHECK(q->recallKickMem(4) && std::abs(q->params.getRawParameterValue("k_tune")->load() - 55.0f) < 0.01f, "M5 didn't come back on the knobs");
    CHECK(q->padFn[2].load() == lbx::PF_BMX && q->padLatch[0] && !q->padLatch[1] && q->padLatch[10] && q->padFn[11].load() == lbx::PF_KBR,
          "the state lost the black keys");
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

    // CHAOS's PRINT: the variation written into the pattern (pattern 1, LOOP), each step as chaosAt says, CHAOS off after
    {
        const lbx::Break* cb = q->breakAt(q->breakIndex());
        auto setP = [&](const char* id, float v) { auto* r = dynamic_cast<RangedAudioParameter*>(q->params.getParameter(id)); r->setValueNotifyingHost(r->convertTo0to1(v)); };
        setP("c_amt", 1.0f); setP("c_rev", 0.5f); setP("c_rolls", 0.5f); setP("c_seed", 11.0f); setP("c_target", 0.0f); setP("c_evolve", 0.0f);
        lbx::Pattern before = q->model[0];
        lbx::ChaosParams cp; cp.amount = 1; cp.rev = 0.5f; cp.rolls = 0.5f; cp.seed = 11;
        int n = chaosPrint(*q, 0), bl = before.len[lbx::L_BREAK], ns = cb->slices(), agree = 0, expect = 0;
        for (int st = 0; st < bl; ++st) {
            if (before.s[lbx::L_BREAK][(size_t)st].v != lbx::BK_LOOP) continue;
            auto hh = lbx::chaosAt(cp, cb->roles.data(), ns, st % ns, st, bl, 0);
            const auto& s2 = q->model[0].s[lbx::L_BREAK][(size_t)st];
            if (!hh.kind) { agree += s2.v == lbx::BK_LOOP; continue; }
            ++expect;
            agree += s2.v == lbx::BK_SLICE0 + hh.slice && ((s2.flags & lbx::SF_REV) != 0) == hh.rev && s2.rat == std::max(1, hh.rat);
        }
        std::printf("CHAOS PRINT: %d steps written (%d expected), %d of %d steps as drawn, AMOUNT after %.2f\n", n, expect, agree, bl,
                    q->params.getRawParameterValue("c_amt")->load());
        CHECK(n == expect && agree == bl && n > bl / 2 && q->params.getRawParameterValue("c_amt")->load() == 0.0f, "CHAOS PRINT wrote something else");
        q->model[0] = before; q->commit(0);
    }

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

    // ---- the FM-1 as a controller: a stand-in FM-1 on channel 16 ----
    {
        std::unique_ptr<Processor> c(dynamic_cast<Processor*>(createPluginFilter()));
        c->setPlayConfigDetails(0, 2, fs, blk);
        c->prepareToPlay(fs, blk);
        AudioBuffer<float> b(2, blk);
        auto run = [&](std::initializer_list<MidiMessage> in) {   // one block: the FM-1's messages in, VST-X's out
            MidiBuffer m;
            for (auto& x : in) m.addEvent(x, 0);
            c->processBlock(b, m);
            std::vector<MidiMessage> out;
            for (const auto ev : m) out.push_back(ev.getMessage());
            return out;
        };
        auto has = [](const std::vector<MidiMessage>& v, std::function<bool(const MidiMessage&)> f) { for (auto& x : v) if (f(x)) return true; return false; };
        auto off = run({MidiMessage::noteOn(16, 5, (uint8)100)});   // off: channel 16's note 5 is pattern 6, as any note
        bool offPattern = c->engine.patternNow.load() == 5 || c->engine.nextPattern.load() == 5;   // (stopped: taken at once)
        c->engine.nextPattern.store(-1);
        c->params.getParameter("fm1")->setValueNotifyingHost(1.0f);
        auto first = run({});
        bool keep = has(first, [](const MidiMessage& x) { return x.getChannel() == 16 && x.isController() && x.getControllerNumber() == 127 && x.getControllerValue() == 1; });
        bool quietBefore = !has(first, [](const MidiMessage& x) { return x.isNoteOn(); });   // no LEDs before it answers
        auto lit = run({MidiMessage::controllerEvent(16, 127, 1)});   // the FM-1: here
        bool glow = has(lit, [](const MidiMessage& x) { return x.isNoteOn() && x.getChannel() == 16 && x.getNoteNumber() == 10 && x.getVelocity() == 1; });
        std::vector<MidiMessage> o = run({MidiMessage::noteOn(16, 10, (uint8)127)});   // PLAY (its LED lit from this block)
        { auto v = run({MidiMessage::noteOff(16, 10)}); o.insert(o.end(), v.begin(), v.end()); }
        bool playOn = c->engine.internalPlay.load();
        for (int k = 0; k < 4; ++k) { auto v = run({}); o.insert(o.end(), v.begin(), v.end()); }
        bool playLit = has(o, [](const MidiMessage& x) { return x.isNoteOn() && x.getNoteNumber() == 10 && x.getVelocity() == 3; });
        run({MidiMessage::noteOn(16, 16 + 2, (uint8)127)});        // the 2nd white key (F3 G3: place 2)
        int held = c->engine.heldSlice.load();
        run({MidiMessage::noteOff(16, 16 + 2)});
        int let = c->engine.heldSlice.load();
        run({MidiMessage::noteOn(16, 16 + 1, (uint8)127)});        // the 1st black key: R8
        bool r8 = (c->engine.liveMidi.load() & lbx::pfBit(lbx::PF_R8)) != 0;
        run({MidiMessage::noteOff(16, 16 + 1)});
        bool r8off = (c->engine.liveMidi.load() & lbx::pfBit(lbx::PF_R8)) == 0;
        run({MidiMessage::noteOn(16, 1, (uint8)127), MidiMessage::noteOn(16, 16 + 4, (uint8)127)});   // SEL + the 3rd white key
        int pat = c->engine.nextPattern.load();
        run({MidiMessage::noteOff(16, 16 + 4), MidiMessage::noteOff(16, 1)});
        run({MidiMessage::noteOn(16, 5, (uint8)127)});             // on: channel 16's note 5 is its HOME button, no pattern
        bool noPattern = c->engine.nextPattern.load() == pat;
        float f0 = c->params.getRawParameterValue("b_filter")->load();
        run({MidiMessage::controllerEvent(16, 19, 64 + 5), MidiMessage::controllerEvent(16, 25, 3), MidiMessage::controllerEvent(16, 24, 64)});   // K1 +5, MASTER 515
        c->fm1Apply();   // (the window's thread, its timer, applies them)
        float f1 = c->params.getRawParameterValue("b_filter")->load(), mst = c->params.getRawParameterValue("master")->load();
        c->params.getParameter("fm1")->setValueNotifyingHost(0.0f);
        auto bye = run({});
        bool byeSent = has(bye, [](const MidiMessage& x) { return x.isController() && x.getControllerNumber() == 127 && x.getControllerValue() == 0; });
        std::printf("FM-1 controller: off its note 5 a pattern %s; on: keepalive %s, no LEDs before it answers %s, then they glow %s; PLAY %s and lit %s;"
                    " a white key slice %d then %d; a black key R8 %s / %s; SEL + key pattern %d; its HOME no pattern %s; K1 %.2f -> %.2f; MASTER %.3f; off: CC 127 0 %s\n",
                    offPattern ? "yes" : "NO", keep ? "sent" : "NOT SENT", quietBefore ? "yes" : "NO", glow ? "yes" : "NO", playOn ? "plays" : "DIDN'T",
                    playLit ? "yes" : "NO", held, let, r8 ? "on" : "NOT ON", r8off ? "off" : "STILL ON", pat, noPattern ? "yes" : "NO", f0, f1, mst,
                    byeSent ? "sent" : "NOT SENT");
        CHECK(offPattern && keep && quietBefore && glow && playOn && playLit && held == 1 && let == -1 && r8 && r8off && pat == 2 && noPattern &&
              std::abs(f1 - f0 - 0.1f) < 0.011f && std::abs(mst - 515.0f / 1023.0f) < 0.002f && byeSent, "the FM-1 as a controller");
    }

    // ---- the DAW ----
    auto fresh = [&](int dawMode) {
        std::unique_ptr<Processor> m(dynamic_cast<Processor*>(createPluginFilter()));
        m->setPlayConfigDetails(0, 2, fs, blk);
        m->prepareToPlay(fs, blk);
        auto* q = m->params.getParameter("daw");
        q->setValueNotifyingHost(dynamic_cast<RangedAudioParameter*>(q)->convertTo0to1((float)dawMode));
        return m;
    };
    // renders `blocks` blocks, the notes given as (sample from the start, note, velocity; velocity 0 a note off)
    struct Ev { int64 at; int note; int vel; };
    auto render = [&](Processor& m, Head& h, int blocks, const std::vector<Ev>& evs) {
        std::vector<float> out;
        AudioBuffer<float> b(2, blk);
        MidiBuffer mb;
        for (int k = 0; k < blocks; ++k) {
            mb.clear();
            for (auto& e : evs)
                if (e.at >= (int64)k * blk && e.at < (int64)(k + 1) * blk)
                    mb.addEvent(e.vel ? MidiMessage::noteOn(1, e.note, (uint8)e.vel) : MidiMessage::noteOff(1, e.note), (int)(e.at - (int64)k * blk));
            m.processBlock(b, mb);
            out.insert(out.end(), b.getReadPointer(0), b.getReadPointer(0) + blk);
            if (h.playing) h.ppq += blk * h.bpm / 60.0 / fs;
        }
        return out;
    };
    auto peakIn = [](const std::vector<float>& x, size_t a, size_t b) { float pk = 0; for (size_t i = a; i < b && i < x.size(); ++i) pk = jmax(pk, std::abs(x[i])); return pk; };
    // MIDI on its own sample: a kick note at sample 1300 of the run (block 2, at 276) sounds there, not at its block's start
    {
        auto m = fresh(2);
        Head h; h.playing = false; m->setPlayHead(&h);
        auto x = render(*m, h, 8, {{1300, 36, 127}});
        int lat = m->getLatencySamples();
        float before = peakIn(x, 0, (size_t)(1300 + lat - 24)), after = peakIn(x, (size_t)(1300 + lat - 4), (size_t)(1300 + lat + 200));
        std::printf("a kick note at sample 1300: before %.4f, from 1300 + %d: %.2f\n", before, lat, after);
        CHECK(before < 0.01f && after > 0.1f, "the note isn't on its sample (before %.4f, after %.2f)", before, after);
    }
    // the host's tempo followed, stopped
    {
        auto m = fresh(0);
        Head h; h.playing = false; h.bpm = 140; m->setPlayHead(&h);
        render(*m, h, 4, {});
        CHECK(std::abs(m->engine.tempoNow.load() - 140.0f) < 0.01f, "stopped, the tempo is %.1f (the host's 140 wanted)", m->engine.tempoNow.load());
    }
    // CLIP GATE: playing with no note, silent; a note, heard; two bars without, silent again
    {
        auto m = fresh(1);
        Head h; m->setPlayHead(&h);
        m->engine.nextPattern.store(1);
        double bar = fs * 60.0 / 172.0 * 4.0;
        auto x = render(*m, h, (int)(bar * 5 / blk), {{(int64)(bar * 1.5), 36, 100}});
        float quiet = peakIn(x, (size_t)(bar * 0.2), (size_t)(bar * 1.4)), heard = peakIn(x, (size_t)(bar * 1.6), (size_t)(bar * 2.9)),
              after = peakIn(x, (size_t)(bar * 3.1), (size_t)(bar * 4.9));
        std::printf("CLIP GATE: before the note %.3f, after it %.2f, two bars on %.3f\n", quiet, heard, after);
        CHECK(quiet < 0.001f && heard > 0.1f && after < 0.001f, "CLIP GATE: %.3f %.2f %.3f", quiet, heard, after);
    }
    // the pattern as a clip: GABBER written out, then played back in MIDI ONLY: the same sound as the sequencer's
    {
        auto a = fresh(0);
        Head ha; a->setPlayHead(&ha);
        a->engine.nextPattern.store(1);
        File mid = a->exportMidi(1, 2);
        MidiFile mf;
        FileInputStream in(mid);
        CHECK(in.openedOk() && mf.readFrom(in), "the .mid can't be read back");
        mf.convertTimestampTicksToSeconds();
        int kicks = 0, slices = 0, ons = 0;
        std::vector<Ev> evs;
        const MidiMessageSequence* tr0 = mf.getTrack(0);
        for (int i = 0; tr0 && i < tr0->getNumEvents(); ++i) {
            auto& msg = tr0->getEventPointer(i)->message;
            if (!msg.isNoteOnOrOff()) continue;
            // the clip's time at the plugin's tempo (the file says it), from the host's ppq 0
            int64 at = (int64)std::llround(msg.getTimeStamp() * 170.0 / 172.0 * fs);
            if (msg.isNoteOn()) { ++ons; kicks += msg.getNoteNumber() == 36; slices += msg.getNoteNumber() >= 48; }
            evs.push_back({at, msg.getNoteNumber(), msg.isNoteOn() ? msg.getVelocity() : 0});
        }
        std::printf("GABBER as a clip: %d notes, %d kicks, %d slices (%s)\n", ons, kicks, slices, mid.getFileName().toRawUTF8());
        CHECK(kicks == 8 && slices == 32, "the clip: %d kicks (8 wanted), %d slices (32 wanted)", kicks, slices);
        int blocks = (int)(fs * 60.0 / 172.0 * 8.0 / blk) - 4;
        auto x = render(*a, ha, blocks, {});
        auto b = fresh(2);
        Head hb; b->setPlayHead(&hb);
        auto y = render(*b, hb, blocks, evs);
        double xy = 0, xx = 0, yy = 0;
        for (size_t i = 0; i < x.size(); ++i) { xy += (double)x[i] * y[i]; xx += (double)x[i] * x[i]; yy += (double)y[i] * y[i]; }
        double corr = xy / std::sqrt(xx * yy + 1e-30);
        std::printf("the sequencer against its clip in MIDI ONLY: correlation %.3f\n", corr);
        CHECK(corr > 0.9, "the clip doesn't play what the pattern plays (correlation %.3f)", corr);
    }
    // a preset: written, read into another instance
    {
        File pf = File::getSpecialLocation(File::tempDirectory).getChildFile("lbx_test.lbxpreset");
        p->model[3].s[lbx::L_CLAP][9].v = 1;
        CHECK(p->savePreset(pf), "the preset wasn't written");
        auto q = fresh(0);
        CHECK(q->loadPreset(pf) && q->model[3].s[lbx::L_CLAP][9].v == 1, "the preset wasn't read back");
        pf.deleteFile();
    }

    // the window (the first instance: AMEN SEQ, the imports)
    p->engine.nextPattern.store(7);
    p->selectBreak(0);
    play(*p, head, 60, fs, blk);
    std::unique_ptr<AudioProcessorEditor> ed(p->createEditor());
    ed->setSize(Editor::W, Editor::H);
    // every floating window opens over the editor, inside it, and closes
    if (auto* e = dynamic_cast<Editor*>(ed.get())) {
        int opened = 0;
        for (auto id : {"kick", "preeq", "kickeq", "disto", "sub", "cross", "duck", "filter", "snare", "hat", "clap", "master", "brkmix", "chaos", "sculpt", "wavetable", "fx", "build", "keys"}) {
            e->content().openPanel(id);
            auto* c = e->content().panel(id);
            if (c && e->content().getLocalBounds().contains(c->getBounds())) ++opened;
            else std::printf("FAIL: the window %s %s\n", id, c ? "is outside the editor" : "didn't open");
            if (c) { Image tmpImg = c->createComponentSnapshot(c->getLocalBounds()); ignoreUnused(tmpImg); }
            e->content().openPanel(id);
            if (e->content().panel(id)) std::printf("FAIL: the window %s didn't close\n", id);
        }
        std::printf("floating windows: %d of 19 opened, drawn and closed\n", opened);
        if (opened != 19) ++fails;
    }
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
