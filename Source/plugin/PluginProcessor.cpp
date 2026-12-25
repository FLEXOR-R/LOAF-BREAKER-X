#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "engine/Wav.h"
#include "engine/Export.h"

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
            if (u == "dB" && lo <= -30 && x <= -29.9f) return String("OFF");
            if (u == "Q") return "Q " + String(x, x < 1 ? 2 : 1);
            if (u == "ms" && x < 10) return String(x, 1) + " ms";
            String s = dec ? String(x, dec) : String(roundToInt(x));
            if ((u == "dB" || u == "st") && x > 0.04f) s = "+" + s;
            return s + " " + u;
        };
        ignoreUnused(hi);
        v.push_back(std::make_unique<P>(ParameterID{id, 1}, name, r, def,
                                        AudioParameterFloatAttributes().withLabel(unit).withStringFromValueFunction(txt)));
    };
    auto pct = [&](const char* id, const char* name, float def) { f(id, name, 0.0f, 1.0f, def); };
    // the kick a new project starts on: the first of Presets.h
    int nk;
    const lbx::KickParams k0 = lbx::kickPresets(nk)[0].p;
    f("k_tune", "Kick Tune", 30.0f, 90.0f, k0.tune, 1.0f, "Hz");
    f("k_drop", "Kick Drop", 0.0f, 48.0f, k0.drop, 1.0f, "st");
    f("k_dropms", "Kick Drop Time", 10.0f, 400.0f, k0.dropMs, 80.0f, "ms");
    f("k_decay", "Kick Decay", 80.0f, 3000.0f, k0.decayMs, 700.0f, "ms");
    pct("k_click", "Kick Click", k0.click);
    pct("k_punch", "Kick Punch", k0.punch);
    pct("k_drive", "Kick Drive", k0.drive);
    pct("k_disto", "Kick Disto", k0.disto);
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"k_type", 1}, "Kick Disto Type", TYPES, k0.type));
    pct("k_tone", "Kick Tone", k0.tone);
    f("k_xsub", "Kick Sub Split", 0.0f, 200.0f, k0.xfreq, 1.0f, "Hz");
    f("k_eql", "Kick Pre Low", -12.0f, 12.0f, k0.eqLow, 1.0f, "dB");
    f("k_eqm", "Kick Pre Mid", -12.0f, 12.0f, k0.eqMid, 1.0f, "dB");
    f("k_eqmhz", "Kick Pre Mid Freq", 150.0f, 2000.0f, k0.eqMidHz, 500.0f, "Hz");
    f("k_eqh", "Kick Pre High", -12.0f, 12.0f, k0.eqHigh, 1.0f, "dB");
    pct("k_level", "Kick Level", k0.level);
    f("k_eqlhz", "Kick Pre Low Freq", 30.0f, 400.0f, k0.eqLowHz, 100.0f, "Hz");
    f("k_eqlq", "Kick Pre Low Q", 0.2f, 8.0f, k0.eqLowQ, 1.0f, "Q");
    f("k_eqmq", "Kick Pre Mid Q", 0.2f, 12.0f, k0.eqMidQ, 1.5f, "Q");
    f("k_eqhhz", "Kick Pre High Freq", 800.0f, 12000.0f, k0.eqHighHz, 3000.0f, "Hz");
    f("k_eqhq", "Kick Pre High Q", 0.2f, 8.0f, k0.eqHighQ, 1.0f, "Q");
    f("k_pl", "Kick EQ Low", -12.0f, 12.0f, k0.postLow, 1.0f, "dB");
    f("k_plhz", "Kick EQ Low Freq", 20.0f, 300.0f, k0.postLowHz, 80.0f, "Hz");
    f("k_pm", "Kick EQ Mid", -12.0f, 12.0f, k0.postMid, 1.0f, "dB");
    f("k_pmhz", "Kick EQ Mid Freq", 200.0f, 8000.0f, k0.postMidHz, 1500.0f, "Hz");
    f("k_pmq", "Kick EQ Mid Q", 0.3f, 8.0f, k0.postMidQ, 1.0f, "Q");
    f("k_ph", "Kick EQ High", -12.0f, 12.0f, k0.postHigh, 1.0f, "dB");
    f("k_phhz", "Kick EQ High Freq", 2000.0f, 16000.0f, k0.postHighHz, 6000.0f, "Hz");
    f("k_attack", "Kick Attack", 0.1f, 10.0f, k0.attackMs, 1.5f, "ms");
    f("k_clickhz", "Kick Click Tone", 800.0f, 8000.0f, k0.clickHz, 2800.0f, "Hz");
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"k_tail", 1}, "Kick Tail Mode", StringArray{"CLASSIC", "CLEAN", "DIRTY", "CHOP"}, k0.tailMode));
    f("k_tailat", "Kick Tail At", 20.0f, 1500.0f, k0.tailAtMs, 300.0f, "ms");
    f("k_denv", "Kick Drive Env", -1.0f, 1.0f, k0.denvDepth);
    f("k_denvms", "Kick Drive Env Time", 10.0f, 1000.0f, k0.denvMs, 150.0f, "ms");
    for (int h = 2; h <= 5; ++h) {
        String id = "k_h" + String(h), nm = "Kick Harmonic " + String(h);
        f(id.toRawUTF8(), nm.toRawUTF8(), -1.0f, 1.0f, k0.harm[h - 2]);
    }
    pct("k_body", "Kick Body", 1.0f);
    pct("k_smp", "Kick Sample", 1.0f);
    f("k_smptune", "Kick Sample Tune", -12.0f, 12.0f, 0.0f, 1.0f, "st");
    // the layers GRIT and SYNTH (off to start)
    pct("k_grit", "Kick Grit", 0.0f);
    f("k_gritms", "Kick Grit Decay", 5.0f, 400.0f, 60.0f, 60.0f, "ms");
    f("k_grithz", "Kick Grit Tone", 100.0f, 12000.0f, 1200.0f, 1200.0f, "Hz");
    pct("k_syn", "Kick Synth", 0.0f);
    f("k_synms", "Kick Synth Decay", 10.0f, 2000.0f, 250.0f, 250.0f, "ms");
    pct("k_syntone", "Kick Synth Tone", 0.5f);
    pct("k_synshape", "Kick Synth Shape", 0.0f);
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"k_synoct", 1}, "Kick Synth Octave", StringArray{"-1", "0", "+1"}, 1));
    // SCREAM, WRECK, MB DRIVE (all off to start: the kick as before)
    pct("k_scream", "Kick Scream", 0.0f);
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"k_wreck", 1}, "Kick Wreck", StringArray{"OFF", "OCT", "RING", "SUB", "DIODE", "TAPE", "BIAS"}, 0));
    pct("k_wramt", "Kick Wreck Amount", 0.5f);
    pct("k_wrtone", "Kick Wreck Tone", 0.5f);
    pct("k_wrmix", "Kick Wreck Mix", 1.0f);
    pct("k_mbl", "Kick MB Drive Low", 0.0f);
    pct("k_mbm", "Kick MB Drive Mid", 0.0f);
    pct("k_mbh", "Kick MB Drive High", 0.0f);
    f("k_mbsplit", "Kick MB Drive Split", 40.0f, 800.0f, 150.0f, 150.0f, "Hz");
    // the WAVETABLE (the FM-1's KICK › DIST › WT): OFF keeps TYPE's shape; a table puts its curves in its place
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"k_wtab", 1}, "Kick Wavetable", StringArray{"OFF", "CLASSIC", "FAT", "FOLD", "DIGITAL"}, 0));
    v.push_back(std::make_unique<P>(ParameterID{"k_wpos", 1}, "Kick Wavetable Position", NormalisableRange<float>(0.0f, 8.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction([](float x, int) { return String(x + 1.0f, 1); })));
    v.push_back(std::make_unique<P>(ParameterID{"k_wscan", 1}, "Kick Wavetable Scan", NormalisableRange<float>(-4.0f, 4.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction([](float x, int) {
            return std::fabs(x) < 0.05f ? String("OFF") : String(x > 0 ? "+" : "") + String(x, 1); })));
    // the drums
    const char* dn[3] = {"s", "h", "c"};
    const char* dl[3] = {"Snare", "Hat", "Clap"};
    for (int d = 0; d < 3; ++d) {
        String id(dn[d]), nm(dl[d]);
        f((id + "_level").toRawUTF8(), (nm + " Level").toRawUTF8(), 0.0f, 1.0f, 0.7f);
        f((id + "_tune").toRawUTF8(), (nm + " Tune").toRawUTF8(), -12.0f, 12.0f, 0.0f, 1.0f, "st");
        f((id + "_decay").toRawUTF8(), (nm + " Decay").toRawUTF8(), 0.0f, 1.0f, 0.5f);
        f((id + "_tone").toRawUTF8(), (nm + " Tone").toRawUTF8(), 0.0f, 1.0f, 0.5f);
        pct((id + "_snap").toRawUTF8(), (nm + " Snap").toRawUTF8(), 0.0f);
        pct((id + "_shape").toRawUTF8(), (nm + " Shape").toRawUTF8(), 0.5f);
        pct((id + "_layer").toRawUTF8(), (nm + " Layer").toRawUTF8(), 0.0f);
        pct((id + "_gate").toRawUTF8(), (nm + " Gate").toRawUTF8(), 0.0f);
    }
    // the break and the mix
    v.push_back(std::make_unique<AudioParameterInt>(ParameterID{"b_index", 1}, "Break", 0, 127, 0));
    pct("b_level", "Break Level", 0.8f);
    f("b_pitch", "Break Pitch", -12.0f, 12.0f, 0.0f, 1.0f, "st");
    f("b_filter", "Break Filter", -1.0f, 1.0f, 0.0f);
    v.push_back(std::make_unique<AudioParameterBool>(ParameterID{"b_keep", 1}, "Break Keep Pitch", false));
    pct("duck", "Duck", 0.35f);
    pct("swing", "Swing", 0.0f);
    pct("m_kick", "Kick Mix", 0.85f);
    pct("m_drums", "Drums Mix", 0.7f);
    pct("master", "Master", 0.8f);
    f("tempo", "Tempo", 60.0f, 300.0f, 170.0f, 1.0f, "BPM");
    f("duck_rel", "Duck Release", 10.0f, 500.0f, 70.0f, 100.0f, "ms");
    f("bm_kick", "Break Mix Kicks", -30.0f, 12.0f, 0.0f, 1.0f, "dB");
    f("bm_snare", "Break Mix Snares", -30.0f, 12.0f, 0.0f, 1.0f, "dB");
    f("bm_hat", "Break Mix Hats", -30.0f, 12.0f, 0.0f, 1.0f, "dB");
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"bm_active", 1}, "Break Mix Active",
                                                       StringArray{"OFF", "KICK PLAYS", "KICK KILLED", "ALWAYS", "ON KICK", "ON 5+13"}, 0));
    pct("b_reso", "Break Filter Reso", 0.2f);
    pct("x_amt", "Cross Amount", 0.0f);
    f("x_len", "Cross Length", 2.0f, 200.0f, 30.0f, 40.0f, "ms");
    f("x_ret", "Cross Return", 2.0f, 200.0f, 40.0f, 40.0f, "ms");
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"x_on", 1}, "Cross On", StringArray{"BREAK SNARE", "SNARE LANE", "BOTH SNARES", "ANY HIT", "BRK MIX SNARE"}, 0));
    // the FX chain: four slots, all empty to start
    for (int i = 1; i <= 4; ++i) {
        String n(i), id = "fx" + n;
        v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{id + "_type", 1}, "FX " + n + " Type",
                                                           StringArray{"EMPTY", "REVERB", "DELAY", "FILTER", "PHASER", "CHORUS", "COMP"}, 0));
        v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{id + "_tgt", 1}, "FX " + n + " Target", StringArray{"BREAK", "DRUMS", "KICK", "MIX"}, 0));
        pct((id + "_a").toRawUTF8(), ("FX " + n + " A").toRawUTF8(), 0.5f);
        pct((id + "_b").toRawUTF8(), ("FX " + n + " B").toRawUTF8(), 0.5f);
        pct((id + "_c").toRawUTF8(), ("FX " + n + " C").toRawUTF8(), 0.3f);
        pct((id + "_mix").toRawUTF8(), ("FX " + n + " Mix").toRawUTF8(), 0.35f);
    }
    // the FM-1 as a controller (off to start)
    v.push_back(std::make_unique<AudioParameterBool>(ParameterID{"fm1", 1}, "FM-1 Controller", false));
    // BREAK TIME and the drums' DJ filter (the FM-1's)
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"b_time", 1}, "Break Time", StringArray{"NORMAL", "HALF", "HALF FAST", "DOUBLE"}, 0));
    f("d_filter", "Drum Filter", -1.0f, 1.0f, 0.0f);
    // the black keys' settings
    // BUILD and DROP
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"bld_bars", 1}, "Build Bars", StringArray{"1 BAR", "2 BARS", "4 BARS"}, 1));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"bld_style", 1}, "Build Style", StringArray{"ROLLS + RISE", "ROLLS", "RISE"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"bld_drums", 1}, "Build Drums", StringArray{"KEEP", "NO KICK", "NONE"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"bld_gap", 1}, "Build Gap", StringArray{"OFF", "1/16", "1/8", "1/4", "1/2 BAR", "1 BAR"}, 2));
    {
        StringArray after{"SAME", "NEXT"};
        for (int i = 1; i <= 16; ++i) after.add("P" + String(i));
        v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"bld_after", 1}, "Build After", after, 0));
    }
    // SHRED
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"shr_move", 1}, "Shred Move", StringArray{"STUTTER", "DRILL", "REVERSE", "TAPE STOP", "OCT UP", "SNARE RUSH"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"shr_every", 1}, "Shred Every", StringArray{"BY THE KEY", "EVERY BAR", "2 BARS", "4 BARS", "8 BARS"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"shr_len", 1}, "Shred Length", StringArray{"1/4 BAR", "1/2 BAR", "1 BAR"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"duck_spare", 1}, "Duck Spare", StringArray{"OFF", "SNARES", "HATS", "SNARES + HATS", "RAISED"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"r_start", 1}, "Rolls Start", StringArray{"NEXT 16TH", "NOW", "NEXT 8TH", "NEXT BEAT"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"kbr_mode", 1}, "Kill Break Mode", StringArray{"CUT", "FADE"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"kil_link", 1}, "Kill Kick Link", StringArray{"OFF", "FX 1", "FX 2", "FX 3", "FX 4"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"kil_lmode", 1}, "Kill Kick Link Mode", StringArray{"OFF WHILE KILLED", "ON WHILE KILLED"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"kil_what", 1}, "Kill Mutes", StringArray{"KICKS", "DRUMS", "ALL"}, 0));
    // CHAOS: the break varied, the same every loop
    pct("c_amt", "Chaos Amount", 0.0f);
    pct("c_rev", "Chaos Reverse", 0.3f);
    pct("c_rolls", "Chaos Rolls", 0.3f);
    v.push_back(std::make_unique<AudioParameterInt>(ParameterID{"c_seed", 1}, "Chaos Seed", 0, 99, 1));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"c_evolve", 1}, "Chaos Evolve", StringArray{"OFF", "EVERY LOOP", "2 LOOPS", "4 LOOPS", "8 LOOPS"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"c_target", 1}, "Chaos Target", StringArray{"ALL", "NO KICK", "SNARES", "HATS"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"c_where", 1}, "Chaos Where", StringArray{"EVERYWHERE", "EVEN BARS", "LAST BEAT", "LAST BAR", "OFFBEATS"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"c_mode", 1}, "Chaos Mode", StringArray{"ALWAYS", "ON THE KEY"}, 0));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID{"daw", 1}, "DAW Mode", StringArray{"OFF", "CLIP GATE", "MIDI ONLY"}, 0));
    return {v.begin(), v.end()};
}

Processor::Processor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", AudioChannelSet::stereo(), true)
                         .withOutput("Kick", AudioChannelSet::stereo(), false)
                         .withOutput("Drums", AudioChannelSet::stereo(), false)
                         .withOutput("Break", AudioChannelSet::stereo(), false)),
      params(*this, nullptr, "LBX", layout()) {
    formats.registerBasicFormats();
    // the built-in breaks: index.txt's lines "n|NAME|BPM|BARS", each bn.wav
    int sz = 0;
    const char* idx = BinaryData::getNamedResource("index_txt", sz);
    for (auto& ln : StringArray::fromLines(String::fromUTF8(idx, sz))) {
        StringArray f = StringArray::fromTokens(ln, "|", "");
        if (f.size() < 4) continue;
        int n = 0;
        const char* w = BinaryData::getNamedResource(("b" + f[0] + "_wav").toRawUTF8(), n);
        auto b = std::make_unique<lbx::Break>();
        if (!w || !lbx::readWav(w, (size_t)n, *b)) continue;
        b->name = f[1].toStdString(); b->bpm = f[2].getFloatValue(); b->bars = f[3].getIntValue();
        b->normalize();
        b->analyse();
        addBreak(std::move(b));
    }
    publishBreaks();
    // the FM-1's FLEXOR LAYOUT (R8 R16 R32 DUB ARP(RISE) TRI X4 X2 ..., CHS KIL), GATE and KILL BREAK where its second ARP
    // and its REC were; TRI X4 X2 CHS KIL KBR latch, as on the FM-1
    static const int PD[kPads] = {lbx::PF_R8, lbx::PF_R16, lbx::PF_R32, lbx::PF_DUB, lbx::PF_RISE, lbx::PF_TRI, lbx::PF_X4,
                                  lbx::PF_X2, lbx::PF_GAT, lbx::PF_CHS, lbx::PF_KIL, lbx::PF_KBR};
    for (int i = 0; i < kPads; ++i) { padFn[i].store((uint8_t)PD[i]); padLatch[i] = (i >= 5 && i <= 7) || i >= 9; }
    lbx::defaultPatterns(model);
    for (int i = 0; i < lbx::kPatterns; ++i) commit(i);
    undoReset();
    undoOn = true;
    for (auto& e : fm1Enc) e.store(0);
    for (auto& x : ledB) x = -1;
    for (auto& x : ledK) x = -1;
    auto g = [&](const char* id) { return params.getRawParameterValue(id); };
    raw.k_tune = g("k_tune"); raw.k_drop = g("k_drop"); raw.k_dropms = g("k_dropms"); raw.k_decay = g("k_decay");
    raw.k_click = g("k_click"); raw.k_punch = g("k_punch"); raw.k_drive = g("k_drive"); raw.k_disto = g("k_disto");
    raw.k_type = g("k_type"); raw.k_tone = g("k_tone"); raw.k_xsub = g("k_xsub"); raw.k_eql = g("k_eql");
    raw.k_eqm = g("k_eqm"); raw.k_eqmhz = g("k_eqmhz"); raw.k_eqh = g("k_eqh"); raw.k_level = g("k_level");
    for (auto id : {"k_eqlhz", "k_eqlq", "k_eqmq", "k_eqhhz", "k_eqhq", "k_pl", "k_plhz", "k_pm", "k_pmhz", "k_pmq", "k_ph", "k_phhz",
                    "k_attack", "k_clickhz", "k_tail", "k_tailat", "k_denv", "k_denvms", "k_h2", "k_h3", "k_h4", "k_h5", "k_scream", "k_wreck", "k_wramt", "k_wrtone", "k_wrmix",
                    "k_mbl", "k_mbm", "k_mbh", "k_mbsplit", "k_wtab", "k_wpos", "k_wscan", "k_grit", "k_gritms", "k_grithz", "k_syn", "k_synms", "k_syntone",
                    "k_synshape", "k_synoct", "duck_rel", "bm_kick", "bm_snare", "bm_hat", "bm_active", "b_reso", "x_amt", "x_len", "x_ret", "x_on",
                    "c_amt", "c_rev", "c_rolls", "c_seed", "c_evolve", "c_target", "c_where", "c_mode",
                    "r_start", "kbr_mode", "kil_link", "kil_lmode", "kil_what", "duck_spare", "bld_bars", "bld_style", "bld_drums", "bld_gap", "bld_after", "shr_move", "shr_every", "shr_len", "fm1", "b_time", "d_filter"})
        more[id] = g(id);
    for (int i = 1; i <= 4; ++i)
        for (auto sfx : {"_type", "_tgt", "_a", "_b", "_c", "_mix"}) { String id = "fx" + String(i) + sfx; more[id.toStdString()] = g(id.toRawUTF8()); }
    for (auto d : {"s", "h", "c"})
        for (auto sfx : {"_snap", "_shape", "_layer", "_gate"}) { String id = String(d) + sfx; more[id.toStdString()] = g(id.toRawUTF8()); }
    raw.k_body = g("k_body"); raw.k_smp = g("k_smp"); raw.k_smptune = g("k_smptune");
    const char* dn[3] = {"s", "h", "c"};
    const char* dk[4] = {"_level", "_tune", "_decay", "_tone"};
    for (int d = 0; d < 3; ++d)
        for (int q = 0; q < 4; ++q) raw.d[d][q] = g((String(dn[d]) + dk[q]).toRawUTF8());
    raw.b_index = g("b_index"); raw.b_level = g("b_level"); raw.b_pitch = g("b_pitch"); raw.b_filter = g("b_filter"); raw.b_keep = g("b_keep");
    raw.duck = g("duck"); raw.swing = g("swing"); raw.m_kick = g("m_kick"); raw.m_drums = g("m_drums");
    raw.master = g("master"); raw.tempo = g("tempo"); raw.daw = g("daw");
    engine.prepare(44100.0f, 1024);
    setLatencySamples(engine.latency());   // (a host may ask before prepareToPlay; it is told again there)
    startTimerHz(20);
}

Processor::~Processor() { stopTimer(); }

lbx::Break* Processor::addBreak(std::unique_ptr<lbx::Break> b) {
    owned.push_back(std::move(b));
    list.push_back(owned.back().get());
    return list.back();
}
void Processor::publishBreaks() {
    for (size_t i = 0; i < slots.size(); ++i) slots[i].store(i < list.size() ? list[i] : nullptr);
}
int Processor::breakIndex() const {
    return list.empty() ? -1 : jlimit(0, (int)list.size() - 1, (int)raw.b_index->load());
}
void Processor::selectBreak(int i) {
    auto* q = params.getParameter("b_index");
    q->setValueNotifyingHost(dynamic_cast<RangedAudioParameter*>(q)->convertTo0to1((float)i));
}

void Processor::commit(int i) {
    if (undoOn && std::memcmp(&model[i], &committed[i], sizeof(lbx::Pattern)) != 0) {
        auto now = Time::getMillisecondCounter();
        if (!(i == lastUndoIdx && now - lastUndoMs < 600 && !undoStack.empty() && undoStack.back().first == i)) {
            undoStack.emplace_back(i, committed[i]);
            if (undoStack.size() > 200) undoStack.erase(undoStack.begin());
        }
        redoStack.clear();
        lastUndoIdx = i; lastUndoMs = now;
        committed[i] = model[i];
    }
    if (!engine.queue.push(i, model[i])) pending |= 1u << i;
    else pending &= ~(1u << i);
}
int Processor::undo() {
    if (undoStack.empty()) return -1;
    auto [i, p] = undoStack.back();
    undoStack.pop_back();
    redoStack.emplace_back(i, model[i]);
    model[i] = committed[i] = p;
    lastUndoIdx = -1;
    commit(i);
    return i;
}
int Processor::redo() {
    if (redoStack.empty()) return -1;
    auto [i, p] = redoStack.back();
    redoStack.pop_back();
    undoStack.emplace_back(i, model[i]);
    model[i] = committed[i] = p;
    lastUndoIdx = -1;
    commit(i);
    return i;
}
void Processor::timerCallback() {
    for (int i = 0; i < lbx::kPatterns; ++i)
        if (pending & (1u << i)) commit(i);
    fm1Apply();
}
void Processor::fm1Apply() {
    // the FM-1's encoders and MASTER (the audio thread counts them, the parameters are told here): SELECT the tempo,
    // ALGORITHM the break, PRESETS the kick's preset, K1 the break's filter, K2 the DUCK, K3 the DRIVE, K4 the DISTO
    auto nudge = [this](const char* id, float by, float lo, float hi) {
        if (auto* q = dynamic_cast<RangedAudioParameter*>(params.getParameter(id)))
            q->setValueNotifyingHost(q->convertTo0to1(jlimit(lo, hi, params.getRawParameterValue(id)->load() + by)));
    };
    int d[7];
    for (int k = 0; k < 7; ++k) d[k] = fm1Enc[k].exchange(0);
    if (d[0]) nudge("tempo", (float)d[0], 60.0f, 300.0f);
    if (d[1] && breakCount()) selectBreak(((breakIndex() + d[1]) % breakCount() + breakCount()) % breakCount());
    if (d[2]) { int nk; lbx::kickPresets(nk); fm1Preset = ((fm1Preset + d[2]) % nk + nk) % nk; applyKickPreset(fm1Preset); }
    if (d[3]) nudge("b_filter", 0.02f * (float)d[3], -1.0f, 1.0f);
    if (d[4]) nudge("duck", 0.02f * (float)d[4], 0.0f, 1.0f);
    if (d[5]) nudge("k_drive", 0.02f * (float)d[5], 0.0f, 1.0f);
    if (d[6]) nudge("k_disto", 0.02f * (float)d[6], 0.0f, 1.0f);
    int mv = fm1Master.exchange(-1);
    if (mv >= 0) nudge("master", (float)mv / 1023.0f - params.getRawParameterValue("master")->load(), 0.0f, 1.0f);
}

void Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine.prepare((float)sampleRate, jmax(samplesPerBlock, 1024));
    loud.prepare(sampleRate);
    dawGain = 1.0f;
    setLatencySamples(engine.latency());   // (the kick's filter and the limiter's look-ahead: the DAW makes up for it)
}

void Processor::processBlock(AudioBuffer<float>& buf, MidiBuffer& midi) {
    ScopedNoDenormals nd;
    int n = buf.getNumSamples();
    auto v = [](std::atomic<float>* x) { return x->load(std::memory_order_relaxed); };
    lbx::KickParams k;
    k.tune = v(raw.k_tune); k.drop = v(raw.k_drop); k.dropMs = v(raw.k_dropms); k.decayMs = v(raw.k_decay);
    k.click = v(raw.k_click); k.punch = v(raw.k_punch); k.drive = v(raw.k_drive); k.disto = v(raw.k_disto);
    k.type = (int)v(raw.k_type); k.tone = v(raw.k_tone);
    float xs = v(raw.k_xsub); k.xfreq = xs < 30.0f ? 0.0f : xs;
    k.eqLow = v(raw.k_eql); k.eqMid = v(raw.k_eqm); k.eqMidHz = v(raw.k_eqmhz); k.eqHigh = v(raw.k_eqh); k.level = v(raw.k_level);
    k.body = v(raw.k_body); k.smpLevel = v(raw.k_smp); k.smpTune = v(raw.k_smptune);
    auto mv = [&](const char* id) { return v(more.at(id)); };
    k.eqLowHz = mv("k_eqlhz"); k.eqLowQ = mv("k_eqlq"); k.eqMidQ = mv("k_eqmq"); k.eqHighHz = mv("k_eqhhz"); k.eqHighQ = mv("k_eqhq");
    k.postLow = mv("k_pl"); k.postLowHz = mv("k_plhz"); k.postMid = mv("k_pm"); k.postMidHz = mv("k_pmhz"); k.postMidQ = mv("k_pmq");
    k.postHigh = mv("k_ph"); k.postHighHz = mv("k_phhz"); k.attackMs = mv("k_attack"); k.clickHz = mv("k_clickhz");
    k.tailMode = (int)mv("k_tail"); k.tailAtMs = mv("k_tailat"); k.denvDepth = mv("k_denv"); k.denvMs = mv("k_denvms");
    k.harm[0] = mv("k_h2"); k.harm[1] = mv("k_h3"); k.harm[2] = mv("k_h4"); k.harm[3] = mv("k_h5");
    k.scream = mv("k_scream"); k.wreck = (int)mv("k_wreck"); k.wrAmt = mv("k_wramt"); k.wrTone = mv("k_wrtone"); k.wrMix = mv("k_wrmix");
    k.mbLow = mv("k_mbl"); k.mbMid = mv("k_mbm"); k.mbHigh = mv("k_mbh"); k.mbSplit = mv("k_mbsplit");
    k.wtTable = (int)mv("k_wtab"); k.wtPos = mv("k_wpos"); k.wtScan = mv("k_wscan");
    k.grit = mv("k_grit"); k.gritMs = mv("k_gritms"); k.gritHz = mv("k_grithz");
    k.synth = mv("k_syn"); k.synthMs = mv("k_synms"); k.synthTone = mv("k_syntone"); k.synthShape = mv("k_synshape"); k.synthOct = (int)mv("k_synoct") - 1;
    engine.setKick(k);
    for (int d = 0; d < 3; ++d) {
        lbx::DrumParams dp;
        dp.level = v(raw.d[d][0]); dp.tune = v(raw.d[d][1]); dp.decay = v(raw.d[d][2]); dp.tone = v(raw.d[d][3]);
        static const char* LAB[3][4] = {{"s_snap", "s_shape", "s_layer", "s_gate"}, {"h_snap", "h_shape", "h_layer", "h_gate"}, {"c_snap", "c_shape", "c_layer", "c_gate"}};
        dp.snap = mv(LAB[d][0]); dp.shape = mv(LAB[d][1]); dp.layer = mv(LAB[d][2]); dp.gate = mv(LAB[d][3]);
        engine.setDrum(d, dp);
    }
    lbx::MixParams m;
    m.kick = v(raw.m_kick); m.drums = v(raw.m_drums); m.brk = v(raw.b_level); m.master = v(raw.master);
    m.brkPitch = v(raw.b_pitch); m.brkFilter = v(raw.b_filter); m.duck = v(raw.duck); m.swing = v(raw.swing); m.tempo = v(raw.tempo);
    m.brkKeep = v(raw.b_keep) > 0.5f;
    m.duckRelMs = mv("duck_rel"); m.duckSpare = (int)mv("duck_spare"); m.brkReso = mv("b_reso");
    m.bmKick = mv("bm_kick"); m.bmSnare = mv("bm_snare"); m.bmHat = mv("bm_hat"); m.bmActive = (int)mv("bm_active");
    m.crossAmt = mv("x_amt"); m.crossLen = mv("x_len"); m.crossRet = mv("x_ret"); m.crossOn = (int)mv("x_on");
    m.chaos.amount = mv("c_amt"); m.chaos.rev = mv("c_rev"); m.chaos.rolls = mv("c_rolls"); m.chaos.seed = (int)mv("c_seed");
    m.chaos.evolve = (int)mv("c_evolve"); m.chaos.target = (int)mv("c_target"); m.chaos.where = (int)mv("c_where");
    m.chaosOnKey = (int)mv("c_mode") == 1;
    { static const int BB[3] = {1, 2, 4}; m.buildBars = BB[jlimit(0, 2, (int)mv("bld_bars"))]; }
    m.buildStyle = (int)mv("bld_style"); m.buildDrums = (int)mv("bld_drums"); m.buildGap = (int)mv("bld_gap"); m.buildAfter = (int)mv("bld_after");
    { static const int SE[5] = {0, 1, 2, 4, 8}; m.shredEvery = SE[jlimit(0, 4, (int)mv("shr_every"))]; }
    m.shredMove = (int)mv("shr_move"); m.shredLen = (int)mv("shr_len");
    m.breakTime = (int)mv("b_time"); m.drumFilter = mv("d_filter");
    m.rollStart = (int)mv("r_start"); m.kbrMode = (int)mv("kbr_mode"); m.kilLink = (int)mv("kil_link"); m.kilLinkMode = (int)mv("kil_lmode");
    m.kilWhat = (int)mv("kil_what");
    static const char* FXID[4][6] = {{"fx1_type", "fx1_tgt", "fx1_a", "fx1_b", "fx1_c", "fx1_mix"}, {"fx2_type", "fx2_tgt", "fx2_a", "fx2_b", "fx2_c", "fx2_mix"},
                                     {"fx3_type", "fx3_tgt", "fx3_a", "fx3_b", "fx3_c", "fx3_mix"}, {"fx4_type", "fx4_tgt", "fx4_a", "fx4_b", "fx4_c", "fx4_mix"}};
    for (int i = 0; i < 4; ++i) {
        auto& f = m.fx[i];
        f.type = (int)mv(FXID[i][0]); f.target = (int)mv(FXID[i][1]);
        f.a = mv(FXID[i][2]); f.b = mv(FXID[i][3]); f.c = mv(FXID[i][4]); f.mix = mv(FXID[i][5]);
    }
    engine.setMix(m);
    // the break (b_index may be automated: the slots are the audio thread's own view of the list)
    int bi = jlimit(0, (int)slots.size() - 1, (int)v(raw.b_index));
    const lbx::Break* b = slots[(size_t)bi].load();
    if (!b) b = slots[0].load();
    engine.wantBreak.store(b);
    // each pattern's own break and SPLIT's B, from the same audio-thread view of the list
    for (int i = 0; i < lbx::kPatterns; ++i) {
        const lbx::Pattern& pt = engine.pattern(i);
        auto at = [this](int k) { return k >= 1 && k <= (int)slots.size() ? slots[(size_t)(k - 1)].load() : nullptr; };
        engine.patA[i].store(at(pt.brkA));
        engine.patB[i].store(at(pt.brkB));
    }

    // the host's clock (its tempo followed playing or stopped)
    lbx::Transport tr;
    double barQ = 4.0;   // quarters a bar
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            tr.hostPlaying = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
            if (auto ppq = pos->getPpqPosition()) tr.ppq = *ppq;
            if (auto bpm = pos->getBpm()) { tr.bpm = *bpm; tr.hostTempo = *bpm > 20; }
            if (auto ts = pos->getTimeSignature()) barQ = ts->numerator * 4.0 / jmax(1, ts->denominator);
        }
    }
    if (tr.hostPlaying && !wasPlaying) { loud.reset(); dawLastPpq = -1e9; }   // a start: the integrated loudness again
    wasPlaying = tr.hostPlaying;
    hostPlaying.store(tr.hostPlaying);
    int dawMode = (int)v(raw.daw);   // 0 OFF, 1 CLIP GATE, 2 MIDI ONLY
    engine.seqMute.store(dawMode == 2);

    auto mainBuf = getBusBuffer(buf, false, 0);
    float* l = mainBuf.getWritePointer(0);
    float* r = mainBuf.getNumChannels() > 1 ? mainBuf.getWritePointer(1) : l;
    // the outputs of their own the DAW turned on
    float* st[6] = {};
    bool anyStem = false;
    for (int b = 1; b <= 3; ++b) {
        auto* bus = getBus(false, b);
        bool on = bus && bus->isEnabled() && bus->getNumberOfChannels() == 2;
        engine.stemOn[b - 1].store(on);
        if (on) {
            auto sb = getBusBuffer(buf, false, b);
            st[2 * (b - 1)] = sb.getWritePointer(0);
            st[2 * (b - 1) + 1] = sb.getWritePointer(1);
            anyStem = true;
        }
    }
    // the block in pieces: cut at each MIDI event (a note lands on its own sample) and at most 1024 long
    double fsr = getSampleRate();
    auto it = midi.begin();
    for (int i = 0; i < n;) {
        while (it != midi.end() && (*it).samplePosition <= i) { onMidi((*it).getMessage(), tr, dawMode); ++it; }
        int next = it != midi.end() ? jlimit(i + 1, n, (*it).samplePosition) : n;
        int m2 = jmin(next - i, 1024);
        float* sp[6];
        for (int c = 0; c < 6; ++c) sp[c] = st[c] ? st[c] + i : nullptr;
        engine.process(l + i, r + i, m2, tr, anyStem ? sp : nullptr);
        // CLIP GATE: while the host plays, heard only from a note on, until a whole bar has passed without one (at the
        // bar line); the engine runs on meanwhile, so it comes back in time. Stopped: heard, to edit.
        bool open = true;
        if (dawMode == 1 && tr.hostPlaying) {
            double barNow = std::floor(tr.ppq / barQ), barLast = std::floor(dawLastPpq / barQ);
            open = dawLastPpq > -1e8 && barNow <= barLast + 1;
        }
        float target = open ? 1.0f : 0.0f, step = 1.0f / (0.005f * (float)fsr);
        for (int j = 0; j < m2; ++j) {
            dawGain += jlimit(-step, step, target - dawGain);
            if (dawGain < 1.0f) {
                l[i + j] *= dawGain; r[i + j] *= dawGain;
                for (int c = 0; c < 6; ++c) if (sp[c]) sp[c][j] *= dawGain;
            }
        }
        dawHeard.store(dawGain > 0.5f);
        loud.run(l + i, r + i, m2);
        if (tr.hostPlaying) tr.ppq += m2 * tr.bpm / 60.0 / fsr;
        i += m2;
    }
    midi.clear();
    fm1Block(midi, n, fsr, engine.patStep.load() >= 0);
    lufsM.store(loud.momentary); lufsS.store(loud.shortTerm); lufsI.store(loud.integrated); lufsTP.store(loud.truePeakDb());
    if (loudReset.exchange(false)) loud.reset();
}

// a MIDI message at its own sample: 0-15 the patterns; 36 kick, 38 / 40 snare, 42 / 44 hat, 46 open hat, 39 clap; 48 up
// the slices (held while the note is, or in MIDI ONLY played as a sampler: on until the next)
void Processor::onMidi(const MidiMessage& msg, const lbx::Transport& tr, int dawMode) {
    if (msg.getChannel() == 16 && more.at("fm1")->load() > 0.5f) { fm1In(msg); return; }   // the FM-1's own
    int note = msg.getNoteNumber();
    if (msg.isNoteOn()) {
        dawLastPpq = tr.hostPlaying ? tr.ppq : 0.0;
        float vel = msg.getFloatVelocity();
        if (note < lbx::kPatterns) { if (dawMode != 2) engine.nextPattern.store(note); }
        else if (note == 36) engine.hit(0, vel);
        else if (note == 38 || note == 40) engine.hit(1, vel);
        else if (note == 42 || note == 44) engine.hit(2, vel);
        else if (note == 46) engine.hit(2, vel, true);
        else if (note == 39) engine.hit(3, vel);
        else if (note >= 48) {
            if (dawMode == 2) engine.playSlice(note - 48, vel);
            else engine.heldSlice.store(note - 48);
        } else if (note >= 16 && note < 16 + kPads) { padMidi |= 1u << (note - 16); engine.liveMidi.store(padMask(padMidi)); }
    } else if (msg.isNoteOff()) {
        if (note >= 16 && note < 16 + kPads) { padMidi &= ~(1u << (note - 16)); engine.liveMidi.store(padMask(padMidi)); }
        if (note >= 48 && dawMode != 2 && engine.heldSlice.load() == note - 48) engine.heldSlice.store(-1);
    }
}

// ---- the FM-1 as a controller (the firmware's CONTROLLER protocol) ----

int Processor::whiteOf(int pos) {
    static const int W[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    for (int i = 0; i < 16; ++i) if (W[i] == pos) return i;
    return -1;
}
int Processor::blackOf(int pos) {
    static const int B[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
    for (int i = 0; i < 11; ++i) if (B[i] == pos) return i;
    return -1;
}
// its buttons (plat.h's order) as VST-X reads them: PLAY the transport (when the host isn't playing), OCT- / OCT+ the
// pattern before / after, SEL held: the white keys pick a pattern; REC the twelfth black key; ENV a BUILD; SEQ a SHRED
// fill. Its keys: the white ones the slices, the black ones the black keys 1-11 (their LATCH as set)
enum { FB_FX, FB_SEL, FB_ENV, FB_LFO, FB_EDIT, FB_GLO, FB_HOME, FB_SAVE, FB_ARP, FB_SEQ, FB_PLAY, FB_REC, FB_OCTDN, FB_OCTUP, FB_N };
void Processor::fm1In(const MidiMessage& msg) {
    fm1Since = 0;
    fm1Linked.store(true);
    if (msg.isController()) {
        int cc = msg.getControllerNumber(), v = msg.getControllerValue();
        if (cc == 127) return;                                  // its answer: here
        if (cc >= 16 && cc <= 22) { fm1Enc[cc - 16].fetch_add(v - 64); return; }
        if (cc == 25) { fm1MasterLo = v & 7; return; }
        if (cc == 24) { fm1Master.store((v << 3) | fm1MasterLo); return; }
        return;
    }
    if (!msg.isNoteOnOrOff()) return;
    bool down = msg.isNoteOn();
    int note = msg.getNoteNumber();
    auto padPress = [this](int j, bool d) {   // a black key: held, or (LATCH) a press on, a press off
        if (j < 0 || j >= kPads) return;
        if (padLatch[j]) { if (d) ctlPad = kickSolo(ctlPad ^ 1u << j, j); }
        else ctlPad = d ? ctlPad | 1u << j : ctlPad & ~(1u << j);
        engine.liveMidi.store(padMask(padMidi | ctlPad));
    };
    if (note < FB_N) {
        uint32_t bit = 1u << note;
        fm1Btn = down ? fm1Btn | bit : fm1Btn & ~bit;
        if (!down) { if (note == FB_REC) padPress(11, false); return; }
        switch (note) {
        case FB_PLAY: engine.internalPlay.store(!engine.internalPlay.load()); break;
        case FB_OCTDN: case FB_OCTUP: {
            int cur = engine.nextPattern.load();
            if (cur < 0) cur = engine.patternNow.load();
            engine.nextPattern.store((cur + (note == FB_OCTUP ? 1 : lbx::kPatterns - 1)) % lbx::kPatterns);
            break;
        }
        case FB_REC: padPress(11, true); break;
        case FB_ENV: engine.buildAsk.store(true); break;
        case FB_SEQ: engine.shredAsk.store(true); break;
        default: break;
        }
        return;
    }
    int pos = note - 16;
    if (pos < 0 || pos >= 27) return;
    int w = whiteOf(pos), b = blackOf(pos);
    if (w >= 0) {
        if (fm1Btn & (1u << FB_SEL)) { if (down) engine.nextPattern.store(w); return; }   // SEL + a white key: a pattern
        if (down) { engine.heldSlice.store(w); fm1HeldKey = w; }
        else if (fm1HeldKey == w) { engine.heldSlice.store(-1); fm1HeldKey = -1; }
    } else if (b >= 0) padPress(b, down);
}
void Processor::fm1Block(MidiBuffer& out, int n, double fs, bool playing) {
    bool on = more.at("fm1")->load() > 0.5f;
    if (!on) {
        if (fm1WasOn) {   // turned off: the FM-1 is itself again; what it held is let go
            out.addEvent(MidiMessage::controllerEvent(16, 127, 0), 0);
            fm1WasOn = false;
            fm1Linked.store(false);
            if (ctlPad) { ctlPad = 0; engine.liveMidi.store(padMask(padMidi)); }
            if (fm1HeldKey >= 0) { engine.heldSlice.store(-1); fm1HeldKey = -1; }
        }
        return;
    }
    if (!fm1WasOn) { fm1WasOn = true; fm1Keep = 1e9; for (auto& x : ledB) x = -1; for (auto& x : ledK) x = -1; }
    fm1Keep += n; fm1Since += n;
    if (fm1Since > 3.0 * fs && fm1Linked.load()) {   // no word for 3 s: not there (the LEDs sent again when it comes back)
        fm1Linked.store(false);
        for (auto& x : ledB) x = -1;
        for (auto& x : ledK) x = -1;
    }
    if (fm1Keep >= fs) { out.addEvent(MidiMessage::controllerEvent(16, 127, 1), 0); fm1Keep = 0; }
    if (!fm1Linked.load()) return;
    // the LEDs: buttons with a job glow, lit while they act; the white keys glow, the slice sounding mid, the one held lit
    // (SEL held: the pattern playing's); the black keys glow when they have a function, lit while it's on
    auto led = [&out, n](int note, int lv, int8_t& last) {
        if (last == lv) return;
        last = (int8_t)lv;
        if (lv <= 0) out.addEvent(MidiMessage::noteOff(16, note), n > 1 ? 1 : 0);
        else out.addEvent(MidiMessage::noteOn(16, note, (uint8)lv), n > 1 ? 1 : 0);
    };
    int bl[15] = {};
    for (int bb : {FB_SEL, FB_OCTDN, FB_OCTUP, FB_REC, FB_ENV, FB_SEQ, FB_PLAY}) bl[bb] = 1;
    if (fm1Btn & (1u << FB_SEL)) bl[FB_SEL] = 3;
    if (playing) { bl[FB_PLAY] = 3; bl[14] = 3; }
    if (engine.buildNow.load() > 0) bl[FB_ENV] = 3;
    if (engine.shredNow.load()) bl[FB_SEQ] = 3;
    uint32_t live = engine.liveNow.load();
    int f12 = padFn[11].load();   // REC: the twelfth black key
    if (f12 != lbx::PF_NONE && ((live & lbx::pfBit(f12)) || ((ctlPad | padUi) >> 11 & 1u))) bl[FB_REC] = 3;
    for (int i = 0; i < 15; ++i) led(i, bl[i], ledB[i]);
    bool sel = (fm1Btn & (1u << FB_SEL)) != 0;
    int sounding = engine.sliceNow.load(), held = engine.heldSlice.load(), patNow = engine.patternNow.load();
    for (int pos = 0; pos < 27; ++pos) {
        int w = whiteOf(pos), b = blackOf(pos), lv = 0;
        if (w >= 0) lv = sel ? (w == patNow ? 3 : 1) : w == held ? 3 : (playing && sounding >= 0 && sounding % 16 == w) ? 2 : 1;
        else if (b >= 0 && b < kPads) {
            int f = padFn[b].load();
            lv = f == lbx::PF_NONE ? 0 : (live & lbx::pfBit(f)) || ((ctlPad | padUi) >> b & 1u) ? 3 : 1;
        }
        led(16 + pos, lv, ledK[pos]);
    }
}

// ---- the black keys ----

uint32_t Processor::padMask(uint32_t on) const {
    uint32_t m = 0;
    for (int i = 0; i < kPads; ++i)
        if ((on >> i) & 1u) m |= lbx::pfBit(padFn[i].load());
    return m & ~lbx::pfBit(lbx::PF_NONE);
}
// X2, X4 and TRI latched: one on at a time (the firmware's x2_solo, 14 Dec 2026): key j latched on turns off the other
// latched keys doing one of the three in the same set (the window's, the FM-1's); their LATCH kept
uint32_t Processor::kickSolo(uint32_t on, int j) const {
    auto kx = [](int f) { return f == lbx::PF_X2 || f == lbx::PF_X4 || f == lbx::PF_TRI; };
    if (!((on >> j) & 1u) || !kx(padFn[j].load())) return on;
    for (int i = 0; i < kPads; ++i)
        if (i != j && padLatch[i] && kx(padFn[i].load())) on &= ~(1u << i);
    return on;
}
void Processor::padSet(int i, bool on) {
    if (i < 0 || i >= kPads) return;
    if (padLatch[i]) { if (on) padUi = kickSolo(padUi ^ 1u << i, i); }   // latched: each press on, then off
    else padUi = on ? padUi | 1u << i : padUi & ~(1u << i);
    engine.liveUi.store(padMask(padUi));
}

// ---- the pattern as a MIDI clip; presets as files ----

File Processor::exportMidi(int pat, int bars) {
    const auto& P = model[jlimit(0, lbx::kPatterns - 1, pat)];
    auto notes = lbx::patternNotes(P, breakFor(jlimit(0, lbx::kPatterns - 1, pat)), bars * 16);
    const int tpq = 96, t16 = tpq / 4;
    MidiMessageSequence seq;
    double bpm = raw.tempo->load();
    seq.addEvent(MidiMessage::tempoMetaEvent((int)std::lround(60000000.0 / bpm)), 0);
    seq.addEvent(MidiMessage::timeSignatureMetaEvent(4, 4), 0);
    for (auto& nt : notes) {
        double on = nt.start * t16, off = (nt.start + nt.len) * t16;
        seq.addEvent(MidiMessage::noteOn(1, nt.note, (uint8)jlimit(1, 127, (int)std::lround(nt.vel * 127.0f))), on);
        seq.addEvent(MidiMessage::noteOff(1, nt.note), jmax(on + 1, off - 1));
    }
    seq.addEvent(MidiMessage::endOfTrack(), bars * 16 * t16);
    seq.sort();
    seq.updateMatchedPairs();
    MidiFile mf;
    mf.setTicksPerQuarterNote(tpq);
    mf.addTrack(seq);
    String name = String(P.name).trim();
    if (name.isEmpty()) name = "P" + String(pat + 1);
    File dir = File::getSpecialLocation(File::tempDirectory).getChildFile("LOAF BREAKER X");
    dir.createDirectory();
    File f = dir.getChildFile("LBX P" + String(pat + 1) + " " + File::createLegalFileName(name) + " " + String(bars) + " BARS.mid");
    f.deleteFile();
    FileOutputStream os(f);
    if (!os.openedOk() || !mf.writeTo(os)) return {};
    return f;
}

File Processor::presetFolder() {
    File d = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("LOAF BREAKER X").getChildFile("Presets");
    d.createDirectory();
    return d;
}
bool Processor::savePreset(const File& f) {
    MemoryBlock mb;
    getStateInformation(mb);
    return f.replaceWithData(mb.getData(), mb.getSize());
}
bool Processor::loadPreset(const File& f) {
    MemoryBlock mb;
    if (!f.loadFileAsData(mb) || mb.getSize() < 8) return false;
    setStateInformation(mb.getData(), (int)mb.getSize());
    return true;
}

lbx::KickParams Processor::currentKick() const {
    lbx::KickParams k;
    auto v = [this](const char* id) { return params.getRawParameterValue(id)->load(); };
    k.tune = v("k_tune"); k.drop = v("k_drop"); k.dropMs = v("k_dropms"); k.decayMs = v("k_decay"); k.click = v("k_click");
    k.punch = v("k_punch"); k.drive = v("k_drive"); k.disto = v("k_disto"); k.type = (int)v("k_type"); k.tone = v("k_tone");
    float xs = v("k_xsub"); k.xfreq = xs < 30.0f ? 0.0f : xs;
    k.eqLow = v("k_eql"); k.eqMid = v("k_eqm"); k.eqMidHz = v("k_eqmhz"); k.eqHigh = v("k_eqh"); k.level = v("k_level");
    k.body = v("k_body"); k.smpLevel = v("k_smp"); k.smpTune = v("k_smptune");
    k.eqLowHz = v("k_eqlhz"); k.eqLowQ = v("k_eqlq"); k.eqMidQ = v("k_eqmq"); k.eqHighHz = v("k_eqhhz"); k.eqHighQ = v("k_eqhq");
    k.postLow = v("k_pl"); k.postLowHz = v("k_plhz"); k.postMid = v("k_pm"); k.postMidHz = v("k_pmhz"); k.postMidQ = v("k_pmq");
    k.postHigh = v("k_ph"); k.postHighHz = v("k_phhz"); k.attackMs = v("k_attack"); k.clickHz = v("k_clickhz");
    k.tailMode = (int)v("k_tail"); k.tailAtMs = v("k_tailat"); k.denvDepth = v("k_denv"); k.denvMs = v("k_denvms");
    k.harm[0] = v("k_h2"); k.harm[1] = v("k_h3"); k.harm[2] = v("k_h4"); k.harm[3] = v("k_h5");
    k.scream = v("k_scream"); k.wreck = (int)v("k_wreck"); k.wrAmt = v("k_wramt"); k.wrTone = v("k_wrtone"); k.wrMix = v("k_wrmix");
    k.mbLow = v("k_mbl"); k.mbMid = v("k_mbm"); k.mbHigh = v("k_mbh"); k.mbSplit = v("k_mbsplit");
    k.wtTable = (int)v("k_wtab"); k.wtPos = v("k_wpos"); k.wtScan = v("k_wscan");
    k.grit = v("k_grit"); k.gritMs = v("k_gritms"); k.gritHz = v("k_grithz");
    k.synth = v("k_syn"); k.synthMs = v("k_synms"); k.synthTone = v("k_syntone"); k.synthShape = v("k_synshape"); k.synthOct = (int)v("k_synoct") - 1;
    return k;
}
lbx::DrumParams Processor::currentDrum(int d) const {
    static const char* N[3] = {"s", "h", "c"};
    String id(N[jlimit(0, 2, d)]);
    lbx::DrumParams p;
    p.level = params.getRawParameterValue(id + "_level")->load(); p.tune = params.getRawParameterValue(id + "_tune")->load();
    p.decay = params.getRawParameterValue(id + "_decay")->load(); p.tone = params.getRawParameterValue(id + "_tone")->load();
    p.snap = params.getRawParameterValue(id + "_snap")->load(); p.shape = params.getRawParameterValue(id + "_shape")->load();
    p.layer = params.getRawParameterValue(id + "_layer")->load(); p.gate = params.getRawParameterValue(id + "_gate")->load();
    return p;
}
void Processor::applyDrumPreset(int d, int i) {
    int n;
    const lbx::DrumPreset* P = lbx::drumPresets(d, n);
    if (d < 0 || d > 2 || i < 0 || i >= n) return;
    static const char* N[3] = {"s", "h", "c"};
    String id(N[d]);
    const auto& q = P[i];
    auto set = [&](const char* sfx, float x) { if (auto* pr = params.getParameter(id + sfx)) pr->setValueNotifyingHost(pr->convertTo0to1(x)); };
    set("_level", q.level); set("_tune", q.tune); set("_decay", q.decay); set("_tone", q.tone);
    set("_snap", q.snap); set("_shape", q.shape); set("_layer", q.layer); set("_gate", q.gate);
}

void Processor::applyKickPreset(int i) {
    int nk;
    const lbx::KickPreset* K = lbx::kickPresets(nk);
    if (i < 0 || i >= nk) return;
    applyKick(K[i].p);
}
void Processor::storeKickMem(int i) {
    if (i < 0 || i >= lbx::kKickMems) return;
    kmem[i] = currentKick();
    kmemSet[i] = true;
    engine.kickMems.push(i, kmem[i]);
}
bool Processor::recallKickMem(int i) {
    if (i < 0 || i >= lbx::kKickMems || !kmemSet[i]) return false;
    applyKick(kmem[i]);
    return true;
}
void Processor::applyKick(const lbx::KickParams& k) {
    auto set = [&](const char* id, float x) {
        if (auto* q = params.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(x));
    };
    set("k_tune", k.tune); set("k_drop", k.drop); set("k_dropms", k.dropMs); set("k_decay", k.decayMs);
    set("k_click", k.click); set("k_punch", k.punch); set("k_drive", k.drive); set("k_disto", k.disto);
    set("k_type", (float)k.type); set("k_tone", k.tone); set("k_xsub", k.xfreq);
    set("k_eql", k.eqLow); set("k_eqm", k.eqMid); set("k_eqmhz", k.eqMidHz); set("k_eqh", k.eqHigh); set("k_level", k.level);
    set("k_eqlhz", k.eqLowHz); set("k_eqlq", k.eqLowQ); set("k_eqmq", k.eqMidQ); set("k_eqhhz", k.eqHighHz); set("k_eqhq", k.eqHighQ);
    set("k_pl", k.postLow); set("k_plhz", k.postLowHz); set("k_pm", k.postMid); set("k_pmhz", k.postMidHz); set("k_pmq", k.postMidQ);
    set("k_ph", k.postHigh); set("k_phhz", k.postHighHz); set("k_attack", k.attackMs); set("k_clickhz", k.clickHz);
    set("k_tail", (float)k.tailMode); set("k_tailat", k.tailAtMs); set("k_denv", k.denvDepth); set("k_denvms", k.denvMs);
    set("k_h2", k.harm[0]); set("k_h3", k.harm[1]); set("k_h4", k.harm[2]); set("k_h5", k.harm[3]);
    set("k_scream", k.scream); set("k_wreck", (float)k.wreck); set("k_wramt", k.wrAmt); set("k_wrtone", k.wrTone); set("k_wrmix", k.wrMix);
    set("k_mbl", k.mbLow); set("k_mbm", k.mbMid); set("k_mbh", k.mbHigh); set("k_mbsplit", k.mbSplit);
    set("k_wtab", (float)k.wtTable); set("k_wpos", k.wtPos); set("k_wscan", k.wtScan);
    set("k_grit", k.grit); set("k_gritms", k.gritMs); set("k_grithz", k.gritHz);
    set("k_syn", k.synth); set("k_synms", k.synthMs); set("k_syntone", k.synthTone); set("k_synshape", k.synthShape); set("k_synoct", (float)(k.synthOct + 1));
}

// ---- imports ----

bool Processor::canImport(const String& path) {
    return File(path).hasFileExtension("wav;aif;aiff;flac;ogg;mp3");
}

bool Processor::readAudio(const File& f, double maxSecs, std::vector<float>& l, std::vector<float>& r, double& rate, String& err) {
    std::unique_ptr<AudioFormatReader> rd(formats.createReaderFor(f));
    if (!rd) { err = "NOT AN AUDIO FILE"; return false; }
    rate = rd->sampleRate;
    if (rate < 8000) { err = "BAD SAMPLE RATE"; return false; }
    auto n = (int)jmin<int64>(rd->lengthInSamples, (int64)(maxSecs * rate));
    if (n < 64) { err = "TOO SHORT"; return false; }
    AudioBuffer<float> b((int)jmin(2u, rd->numChannels), n);
    rd->read(&b, 0, n, 0, true, b.getNumChannels() > 1);
    l.assign(b.getReadPointer(0), b.getReadPointer(0) + n);
    const float* rp = b.getReadPointer(b.getNumChannels() > 1 ? 1 : 0);
    r.assign(rp, rp + n);
    return true;
}

String Processor::importBreak(const File& f) {
    auto b = std::make_unique<lbx::Break>();
    double rate = 44100;
    String err;
    if (!readAudio(f, 60.0, b->l, b->r, rate, err)) return err;
    b->rate = (float)rate;
    b->name = f.getFileNameWithoutExtension().toUpperCase().substring(0, 24).toStdString();
    b->user = true;
    // a tempo in the name (a number 60..300) leads the guess
    float hint = 0;
    for (auto& t : StringArray::fromTokens(f.getFileNameWithoutExtension(), " _-.()[]", ""))
        if (t.containsOnly("0123456789.") && t.getFloatValue() >= 60 && t.getFloatValue() <= 300) hint = t.getFloatValue();
    lbx::Break::guess(b->len(), b->rate, hint, b->bars, b->bpm);
    b->normalize();
    b->analyse();
    if (list.size() >= slots.size()) return "TOO MANY BREAKS";
    addBreak(std::move(b));
    publishBreaks();
    selectBreak((int)list.size() - 1);
    return {};
}

void Processor::setBreakTiming(int bars, float bpm) {
    int i = shownIndex();
    if (i < 0) return;
    auto b = std::make_unique<lbx::Break>(*list[(size_t)i]);
    bool barsChanged = bars != b->bars;
    b->bars = jlimit(1, 8, bars);
    b->bpm = jlimit(40.0f, 400.0f, bpm);
    if (barsChanged) b->analyse();
    owned.push_back(std::move(b));
    list[(size_t)i] = owned.back().get();
    publishBreaks();
}

void Processor::toggleRole(int slice, uint8_t role) {
    int i = shownIndex();
    if (i < 0 || slice < 0 || slice >= 128) return;
    list[(size_t)i]->roles[(size_t)slice] ^= role;   // (a byte: the audio thread reads it whole)
}

String Processor::importSample(int lane, const File& f) {
    auto s = std::make_unique<lbx::SampleData>();
    double rate = 44100;
    String err;
    if (!readAudio(f, 10.0, s->l, s->r, rate, err)) return err;
    s->rate = (float)rate;
    s->name = f.getFileNameWithoutExtension().toUpperCase().substring(0, 24).toStdString();
    s->normalize();
    ownedSamples.push_back(std::move(s));
    cur[lane] = ownedSamples.back().get();
    engine.wantSample[lane].store(cur[lane]);
    return {};
}

void Processor::clearSample(int lane) { cur[lane] = nullptr; engine.wantSample[lane].store(nullptr); }

// ---- the state: the parameters; the patterns (binary); the breaks and samples imported (FLAC) ----

static String flacOf(const std::vector<float>& l, const std::vector<float>& r, double rate) {
    MemoryBlock mb;
    {
        std::unique_ptr<OutputStream> os = std::make_unique<MemoryOutputStream>(mb, false);
        FlacAudioFormat flac;
        auto w = flac.createWriterFor(os, AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
        if (!w) return {};
        const float* ch[2] = {l.data(), r.data()};
        w->writeFromFloatArrays(ch, 2, (int)l.size());
    }
    return mb.toBase64Encoding();
}
static bool fromFlac(const String& b64, std::vector<float>& l, std::vector<float>& r, double& rate) {
    MemoryBlock mb;
    if (!mb.fromBase64Encoding(b64)) return false;
    FlacAudioFormat flac;
    std::unique_ptr<AudioFormatReader> rd(flac.createReaderFor(new MemoryInputStream(mb, false), true));
    if (!rd) return false;
    int n = (int)rd->lengthInSamples;
    AudioBuffer<float> b(2, n);
    rd->read(&b, 0, n, 0, true, true);
    l.assign(b.getReadPointer(0), b.getReadPointer(0) + n);
    r.assign(b.getReadPointer(1), b.getReadPointer(1) + n);
    rate = rd->sampleRate;
    return n > 0;
}

void Processor::getStateInformation(MemoryBlock& dest) {
    auto st = params.copyState();
    for (auto name : {"PATTERNS", "BREAKS", "SAMPLES"}) st.removeChild(st.getChildWithName(name), nullptr);
    // the patterns: version 1, then each one's name, pick, lengths, steps
    MemoryOutputStream pm;
    pm.writeByte(1);
    for (auto& p : model) {
        pm.write(p.name, sizeof p.name);
        pm.writeByte((char)p.pick);
        pm.write(p.len, sizeof p.len);
        for (auto& lane : p.s)
            for (auto& x : lane) { pm.writeByte((char)x.v); pm.writeByte((char)x.vel); pm.writeByte((char)x.chance); pm.writeByte((char)x.pitch); pm.writeByte((char)x.rat); pm.writeByte((char)x.flags); }
    }
    ValueTree pats("PATTERNS");
    pats.setProperty("data", pm.getMemoryBlock().toBase64Encoding(), nullptr);
    pats.setProperty("now", engine.patternNow.load(), nullptr);
    {   // each pattern's kick (0 the knobs, 1..8 a memory)
        String ks;
        for (int i = 0; i < lbx::kPatterns; ++i) ks << (int)model[i].kick << (i + 1 < lbx::kPatterns ? "," : "");
        pats.setProperty("kicks", ks, nullptr);
        StringArray bn;   // SPLIT's B by its name (a break taken out or added moves the numbers)
        for (int i = 0; i < lbx::kPatterns; ++i) { auto* bb = model[i].brkB ? breakAt(model[i].brkB - 1) : nullptr; bn.add(bb ? String(bb->name) : String()); }
        pats.setProperty("splitb", bn.joinIntoString("|"), nullptr);
        StringArray an;   // each pattern's own break, by its name too
        for (int i = 0; i < lbx::kPatterns; ++i) { auto* bb = model[i].brkA ? breakAt(model[i].brkA - 1) : nullptr; an.add(bb ? String(bb->name) : String()); }
        pats.setProperty("owna", an.joinIntoString("|"), nullptr);
    }
    st.appendChild(pats, nullptr);
    ValueTree brks("BREAKS");
    for (auto* b : list) {
        if (!b->user) continue;
        ValueTree t("B");
        t.setProperty("name", String(b->name), nullptr);
        t.setProperty("bpm", b->bpm, nullptr);
        t.setProperty("bars", b->bars, nullptr);
        t.setProperty("roles", String::toHexString(b->roles.data(), (int)b->roles.size(), 0), nullptr);
        t.setProperty("audio", flacOf(b->l, b->r, b->rate), nullptr);
        brks.appendChild(t, nullptr);
    }
    // which break is picked: by its name too (the user's come after the built-in ones, in the same order)
    if (auto* sel = breakAt(breakIndex())) brks.setProperty("selected", String(sel->name), nullptr);
    st.appendChild(brks, nullptr);
    // the kick memories, each the KickParams as bytes (it only grows at its end: an older one reads into the front, the
    // rest at their defaults)
    ValueTree kms("KICKMEMS");
    for (int i = 0; i < lbx::kKickMems; ++i) {
        if (!kmemSet[i]) continue;
        ValueTree t("K");
        t.setProperty("i", i, nullptr);
        t.setProperty("data", MemoryBlock(&kmem[i], sizeof kmem[i]).toBase64Encoding(), nullptr);
        kms.appendChild(t, nullptr);
    }
    st.removeChild(st.getChildWithName("KICKMEMS"), nullptr);
    st.appendChild(kms, nullptr);
    ValueTree pads("PADS");
    String pf, pl;
    for (int i = 0; i < kPads; ++i) { pf << (int)padFn[i].load() << (i + 1 < kPads ? "," : ""); pl << (padLatch[i] ? "1" : "0"); }
    pads.setProperty("fn", pf, nullptr);
    pads.setProperty("latch", pl, nullptr);
    st.removeChild(st.getChildWithName("PADS"), nullptr);
    st.appendChild(pads, nullptr);
    ValueTree smps("SAMPLES");
    for (int lane = 0; lane < 4; ++lane) {
        if (!cur[lane]) continue;
        ValueTree t("S");
        t.setProperty("lane", lane, nullptr);
        t.setProperty("name", String(cur[lane]->name), nullptr);
        t.setProperty("audio", flacOf(cur[lane]->l, cur[lane]->r, cur[lane]->rate), nullptr);
        smps.appendChild(t, nullptr);
    }
    st.appendChild(smps, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary(*xml, dest);
}

void Processor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (!xml) return;
    auto st = ValueTree::fromXml(*xml);
    if (!st.hasType(params.state.getType())) return;
    auto pats = st.getChildWithName("PATTERNS");
    MemoryBlock pmb;
    if (pmb.fromBase64Encoding(pats.getProperty("data").toString()) && pmb.getSize() > 1) {
        MemoryInputStream in(pmb, false);
        if (in.readByte() == 1)
            for (auto& p : model) {
                p.clear();
                in.read(p.name, sizeof p.name);
                p.name[sizeof p.name - 1] = 0;
                p.pick = (uint8_t)in.readByte() % lbx::PK_N;
                in.read(p.len, sizeof p.len);
                for (auto& ln : p.len) ln = (uint8_t)jlimit(1, lbx::kMaxSteps, (int)ln);
                for (auto& lane : p.s)
                    for (auto& x : lane) {
                        x.v = (uint8_t)in.readByte(); x.vel = (uint8_t)in.readByte(); x.chance = (uint8_t)in.readByte();
                        x.pitch = (int8_t)in.readByte(); x.rat = (uint8_t)jlimit(1, 8, (int)(uint8_t)in.readByte()); x.flags = (uint8_t)in.readByte();
                    }
            }
    }
    {
        auto ks = StringArray::fromTokens(pats.getProperty("kicks").toString(), ",", "");
        for (int i = 0; i < lbx::kPatterns; ++i) model[i].kick = (uint8_t)(i < ks.size() ? jlimit(0, lbx::kKickMems, ks[i].getIntValue()) : 0);
    }
    for (int i = 0; i < lbx::kKickMems; ++i) kmemSet[i] = false;
    for (auto t : st.getChildWithName("KICKMEMS")) {
        int i = (int)t.getProperty("i", -1);
        MemoryBlock mb;
        if (i < 0 || i >= lbx::kKickMems || !mb.fromBase64Encoding(t.getProperty("data").toString())) continue;
        kmem[i] = lbx::KickParams();
        std::memcpy(&kmem[i], mb.getData(), std::min(mb.getSize(), sizeof kmem[i]));
        kmemSet[i] = true;
        engine.kickMems.push(i, kmem[i]);
    }
    undoOn = false;
    for (int i = 0; i < lbx::kPatterns; ++i) commit(i);
    undoReset();
    undoOn = true;
    engine.nextPattern.store(jlimit(0, lbx::kPatterns - 1, (int)pats.getProperty("now", 0)));
    // the breaks: the built-in ones, then the project's
    list.erase(std::remove_if(list.begin(), list.end(), [](lbx::Break* b) { return b->user; }), list.end());
    auto brks = st.getChildWithName("BREAKS");
    for (auto t : brks) {
        auto b = std::make_unique<lbx::Break>();
        double rate = 44100;
        if (!fromFlac(t.getProperty("audio").toString(), b->l, b->r, rate)) continue;
        b->rate = (float)rate; b->user = true;
        b->name = t.getProperty("name").toString().toStdString();
        b->bpm = (float)t.getProperty("bpm", 170.0); b->bars = (int)t.getProperty("bars", 2);
        MemoryBlock rb;
        rb.loadFromHexString(t.getProperty("roles").toString());
        if (rb.getSize() == b->roles.size()) std::memcpy(b->roles.data(), rb.getData(), rb.getSize());
        else b->analyse();
        if (list.size() < slots.size()) addBreak(std::move(b));
    }
    publishBreaks();
    {   // SPLIT's B, by its name, now the breaks are there (a name not found: none)
        auto bn = StringArray::fromTokens(pats.getProperty("splitb").toString(), "|", "");
        auto an = StringArray::fromTokens(pats.getProperty("owna").toString(), "|", "");
        auto byName = [this](const StringArray& names, int i) {
            if (i < names.size() && names[i].isNotEmpty())
                for (int k = 0; k < breakCount(); ++k) if (String(breakAt(k)->name) == names[i]) return k + 1;
            return 0;
        };
        undoOn = false;
        for (int i = 0; i < lbx::kPatterns; ++i) {
            int fb = byName(bn, i), fa = byName(an, i);
            if (model[i].brkB != fb || model[i].brkA != fa) { model[i].brkB = (uint8_t)fb; model[i].brkA = (uint8_t)fa; commit(i); }
        }
        undoReset();
        undoOn = true;
    }
    for (int lane = 0; lane < 4; ++lane) clearSample(lane);
    for (auto t : st.getChildWithName("SAMPLES")) {
        auto s = std::make_unique<lbx::SampleData>();
        double rate = 44100;
        int lane = (int)t.getProperty("lane", -1);
        if (lane < 0 || lane > 3 || !fromFlac(t.getProperty("audio").toString(), s->l, s->r, rate)) continue;
        s->rate = (float)rate;
        s->name = t.getProperty("name").toString().toStdString();
        ownedSamples.push_back(std::move(s));
        cur[lane] = ownedSamples.back().get();
        engine.wantSample[lane].store(cur[lane]);
    }
    if (auto pads = st.getChildWithName("PADS"); pads.isValid()) {
        auto fns = StringArray::fromTokens(pads.getProperty("fn").toString(), ",", "");
        String lt = pads.getProperty("latch").toString();
        for (int i = 0; i < kPads && i < fns.size(); ++i) padFn[i].store((uint8_t)jlimit(0, lbx::PF_N - 1, fns[i].getIntValue()));
        for (int i = 0; i < kPads; ++i) padLatch[i] = i < lt.length() && lt[i] == '1';
        padUi = 0;
        engine.liveUi.store(0);
    }
    for (auto name : {"PATTERNS", "BREAKS", "SAMPLES", "PADS", "KICKMEMS"}) st.removeChild(st.getChildWithName(name), nullptr);
    params.replaceState(st);
}

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
