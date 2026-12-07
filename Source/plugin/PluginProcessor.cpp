#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "engine/Wav.h"

using namespace juce;
using P = AudioParameterFloat;

static const StringArray TYPES{"CLIP", "TANH", "FOLD", "RECT", "TUBE", "CRUSH"};

AudioProcessorValueTreeState::ParameterLayout Processor::layout() {
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    auto f = [&](const char* id, const char* name, float lo, float hi, float def, float skew = 1.0f, const char* unit = "") {
        NormalisableRange<float> r(lo, hi);
        if (skew > 1.0f) r.setSkewForCentre(skew);
        String u(unit);
        int dec = u == "dB" || u == "st" || u == "BPM" ? 1 : 0;
        auto txt = [u, dec, lo, hi](float x, int) {
            if (u.isEmpty()) return lo < 0 ? String(x > 0.005f ? "+" : "") + String(roundToInt(x * 100)) : String(roundToInt(x * 100)) + " %";
            if (u == "Hz" && lo <= 0 && x < 30) return String("OFF");
            String s = dec ? String(x, dec) : String(roundToInt(x));
            if ((u == "dB" || u == "st") && x > 0.04f) s = "+" + s;
            return s + " " + u;
        };
        ignoreUnused(hi);
        v.push_back(std::make_unique<P>(ParameterID{id, 1}, name, r, def,
                                        AudioParameterFloatAttributes().withLabel(unit).withStringFromValueFunction(txt)));
    };
    auto pct = [&](const char* id, const char* name, float def) { f(id, name, 0.0f, 1.0f, def); };
    // the kick (FLEXOR 12 to start)
    f("k_tune", "Kick Tune", 30.0f, 90.0f, 42.0f, 1.0f, "Hz");
    f("k_drop", "Kick Drop", 0.0f, 48.0f, 20.0f, 1.0f, "st");
    f("k_dropms", "Kick Drop Time", 10.0f, 400.0f, 170.0f, 80.0f, "ms");
    f("k_decay", "Kick Decay", 80.0f, 3000.0f, 1300.0f, 700.0f, "ms");
    pct("k_click", "Kick Click", 0.25f);
    pct("k_punch", "Kick Punch", 0.45f);
    pct("k_drive", "Kick Drive", 0.25f);
    pct("k_disto", "Kick Disto", 0.16f);
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"k_type", 1}, "Kick Disto Type", TYPES, 3));
    pct("k_tone", "Kick Tone", 0.55f);
    f("k_xsub", "Kick Sub Split", 0.0f, 200.0f, 40.0f, 1.0f, "Hz");
    f("k_eql", "Kick Pre Low", -12.0f, 12.0f, 6.0f, 1.0f, "dB");
    f("k_eqm", "Kick Pre Mid", -12.0f, 12.0f, 5.0f, 1.0f, "dB");
    f("k_eqmhz", "Kick Pre Mid Freq", 150.0f, 2000.0f, 340.0f, 500.0f, "Hz");
    f("k_eqh", "Kick Pre High", -12.0f, 12.0f, 2.0f, 1.0f, "dB");
    pct("k_level", "Kick Level", 0.8f);
    // the drums
    const char* dn[3] = {"s", "h", "c"};
    const char* dl[3] = {"Snare", "Hat", "Clap"};
    for (int d = 0; d < 3; ++d) {
        String id(dn[d]), nm(dl[d]);
        f((id + "_level").toRawUTF8(), (nm + " Level").toRawUTF8(), 0.0f, 1.0f, 0.7f);
        f((id + "_tune").toRawUTF8(), (nm + " Tune").toRawUTF8(), -12.0f, 12.0f, 0.0f, 1.0f, "st");
        f((id + "_decay").toRawUTF8(), (nm + " Decay").toRawUTF8(), 0.0f, 1.0f, 0.5f);
        f((id + "_tone").toRawUTF8(), (nm + " Tone").toRawUTF8(), 0.0f, 1.0f, 0.5f);
    }
    // the break and the mix
    v.push_back(std::make_unique<AudioParameterInt>(ParameterID{"b_index", 1}, "Break", 0, 15, 0));
    pct("b_level", "Break Level", 0.8f);
    f("b_pitch", "Break Pitch", -12.0f, 12.0f, 0.0f, 1.0f, "st");
    f("b_filter", "Break Filter", -1.0f, 1.0f, 0.0f);
    pct("duck", "Duck", 0.35f);
    pct("swing", "Swing", 0.0f);
    pct("m_kick", "Kick Mix", 0.85f);
    pct("m_drums", "Drums Mix", 0.7f);
    pct("master", "Master", 0.8f);
    f("tempo", "Tempo", 60.0f, 300.0f, 170.0f, 1.0f, "BPM");
    return {v.begin(), v.end()};
}

Processor::Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "LBX", layout()) {
    // the breaks: index.txt's lines "n|NAME|BPM|BARS", each bn.wav
    int sz = 0;
    const char* idx = BinaryData::getNamedResource("index_txt", sz);
    StringArray lines = StringArray::fromLines(String::fromUTF8(idx, sz));
    for (auto& ln : lines) {
        StringArray f = StringArray::fromTokens(ln, "|", "");
        if (f.size() < 4) continue;
        int n = 0;
        const char* w = BinaryData::getNamedResource(("b" + f[0] + "_wav").toRawUTF8(), n);
        lbx::Break b;
        if (!w || !lbx::readWav(w, (size_t)n, b)) continue;
        b.name = f[1].toStdString(); b.bpm = f[2].getFloatValue(); b.bars = f[3].getIntValue();
        b.normalize();
        breaks.push_back(std::move(b));
    }
    lbx::defaultPatterns(engine.patterns);
    auto g = [&](const char* id) { return params.getRawParameterValue(id); };
    raw.k_tune = g("k_tune"); raw.k_drop = g("k_drop"); raw.k_dropms = g("k_dropms"); raw.k_decay = g("k_decay");
    raw.k_click = g("k_click"); raw.k_punch = g("k_punch"); raw.k_drive = g("k_drive"); raw.k_disto = g("k_disto");
    raw.k_type = g("k_type"); raw.k_tone = g("k_tone"); raw.k_xsub = g("k_xsub"); raw.k_eql = g("k_eql");
    raw.k_eqm = g("k_eqm"); raw.k_eqmhz = g("k_eqmhz"); raw.k_eqh = g("k_eqh"); raw.k_level = g("k_level");
    const char* dn[3] = {"s", "h", "c"};
    const char* dk[4] = {"_level", "_tune", "_decay", "_tone"};
    for (int d = 0; d < 3; ++d)
        for (int q = 0; q < 4; ++q) raw.d[d][q] = g((String(dn[d]) + dk[q]).toRawUTF8());
    raw.b_index = g("b_index"); raw.b_level = g("b_level"); raw.b_pitch = g("b_pitch"); raw.b_filter = g("b_filter");
    raw.duck = g("duck"); raw.swing = g("swing"); raw.m_kick = g("m_kick"); raw.m_drums = g("m_drums");
    raw.master = g("master"); raw.tempo = g("tempo");
}

void Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine.prepare((float)sampleRate, samplesPerBlock);
    brkShown = -1;
}

void Processor::processBlock(AudioBuffer<float>& buf, MidiBuffer& midi) {
    ScopedNoDenormals nd;
    int n = buf.getNumSamples();
    // the settings, every block (cheap: a few filters' coefficients)
    auto v = [](std::atomic<float>* x) { return x->load(std::memory_order_relaxed); };
    lbx::KickParams k;
    k.tune = v(raw.k_tune); k.drop = v(raw.k_drop); k.dropMs = v(raw.k_dropms); k.decayMs = v(raw.k_decay);
    k.click = v(raw.k_click); k.punch = v(raw.k_punch); k.drive = v(raw.k_drive); k.disto = v(raw.k_disto);
    k.type = (int)v(raw.k_type); k.tone = v(raw.k_tone);
    float xs = v(raw.k_xsub); k.xfreq = xs < 30.0f ? 0.0f : xs;
    k.eqLow = v(raw.k_eql); k.eqMid = v(raw.k_eqm); k.eqMidHz = v(raw.k_eqmhz); k.eqHigh = v(raw.k_eqh); k.level = v(raw.k_level);
    engine.setKick(k);
    for (int d = 0; d < 3; ++d) {
        lbx::DrumParams dp;
        dp.level = v(raw.d[d][0]); dp.tune = v(raw.d[d][1]); dp.decay = v(raw.d[d][2]); dp.tone = v(raw.d[d][3]);
        engine.setDrum(d, dp);
    }
    lbx::MixParams m;
    m.kick = v(raw.m_kick); m.drums = v(raw.m_drums); m.brk = v(raw.b_level); m.master = v(raw.master);
    m.brkPitch = v(raw.b_pitch); m.brkFilter = v(raw.b_filter); m.duck = v(raw.duck); m.swing = v(raw.swing); m.tempo = v(raw.tempo);
    engine.setMix(m);
    int bi = breaks.empty() ? -1 : jlimit(0, (int)breaks.size() - 1, (int)v(raw.b_index));
    if (bi != brkShown) { brkShown = bi; engine.setBreak(bi >= 0 ? &breaks[(size_t)bi] : nullptr); }

    // MIDI: the drums and the slices
    for (const auto meta : midi) {
        auto msg = meta.getMessage();
        int note = msg.getNoteNumber();
        if (msg.isNoteOn()) {
            float vel = msg.getFloatVelocity();
            if (note == 36) engine.hit(0, vel);
            else if (note == 38 || note == 40) engine.hit(1, vel);
            else if (note == 42 || note == 44) engine.hit(2, vel);
            else if (note == 46) engine.hit(2, vel, true);
            else if (note == 39) engine.hit(3, vel);
            else if (note >= 48 && note < 48 + lbx::kSteps) engine.heldSlice.store(note - 48);
        } else if (msg.isNoteOff()) {
            if (note >= 48 && note < 48 + lbx::kSteps && engine.heldSlice.load() == note - 48) engine.heldSlice.store(-1);
        }
    }
    midi.clear();

    // the host's clock
    lbx::Transport tr;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            tr.hostPlaying = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
            if (auto ppq = pos->getPpqPosition()) tr.ppq = *ppq;
            if (auto bpm = pos->getBpm()) tr.bpm = *bpm;
        }
    }
    hostPlaying.store(tr.hostPlaying);
    float* l = buf.getWritePointer(0);
    float* r = buf.getNumChannels() > 1 ? buf.getWritePointer(1) : l;
    engine.process(l, r, n, tr);
}

void Processor::applyKickPreset(int i) {
    int nk;
    const lbx::KickPreset* K = lbx::kickPresets(nk);
    if (i < 0 || i >= nk) return;
    const lbx::KickParams& k = K[i].p;
    auto set = [&](const char* id, float v) {
        if (auto* q = params.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(v));
    };
    set("k_tune", k.tune); set("k_drop", k.drop); set("k_dropms", k.dropMs); set("k_decay", k.decayMs);
    set("k_click", k.click); set("k_punch", k.punch); set("k_drive", k.drive); set("k_disto", k.disto);
    set("k_type", (float)k.type); set("k_tone", k.tone); set("k_xsub", k.xfreq);
    set("k_eql", k.eqLow); set("k_eqm", k.eqMid); set("k_eqmhz", k.eqMidHz); set("k_eqh", k.eqHigh); set("k_level", k.level);
}

// the state: the parameters, then each pattern's lanes as hex (two digits a step)
void Processor::getStateInformation(MemoryBlock& dest) {
    auto st = params.copyState();
    ValueTree pats("PATTERNS");
    for (int i = 0; i < lbx::kPatterns; ++i) {
        ValueTree pt("P");
        for (int l = 0; l < lbx::L_N; ++l) {
            String s;
            for (int k = 0; k < lbx::kSteps; ++k) s << String::toHexString((int)engine.patterns[i].get(l, k)).paddedLeft('0', 2);
            pt.setProperty("l" + String(l), s, nullptr);
        }
        pats.appendChild(pt, nullptr);
    }
    st.removeChild(st.getChildWithName("PATTERNS"), nullptr);
    st.appendChild(pats, nullptr);
    st.setProperty("pattern", engine.patternNow.load(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary(*xml, dest);
}

void Processor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (!xml) return;
    auto st = ValueTree::fromXml(*xml);
    if (!st.hasType(params.state.getType())) return;
    auto pats = st.getChildWithName("PATTERNS");
    for (int i = 0; i < lbx::kPatterns && i < pats.getNumChildren(); ++i) {
        auto pt = pats.getChild(i);
        for (int l = 0; l < lbx::L_N; ++l) {
            String s = pt.getProperty("l" + String(l)).toString();
            for (int k = 0; k < lbx::kSteps && 2 * k + 1 < s.length(); ++k)
                engine.patterns[i].set(l, k, (uint8_t)s.substring(2 * k, 2 * k + 2).getHexValue32());
        }
    }
    engine.nextPattern.store(jlimit(0, lbx::kPatterns - 1, (int)st.getProperty("pattern", 0)));
    st.removeChild(pats, nullptr);
    params.replaceState(st);
}

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
