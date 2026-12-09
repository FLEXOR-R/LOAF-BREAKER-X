// LOAF BREAKER X: the pictures of the plugin (its presentation, the README). The plugin as a DAW drives it, a break and
// a snare imported, then the window in a few states, each saved whole and in parts.
// lbx_shots OUTDIR BREAK.wav SNARE.wav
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

static File outDir;
static void save(const Image& img, const String& name) {
    File f = outDir.getChildFile(name);
    f.deleteFile();
    FileOutputStream os(f);
    PNGImageFormat().writeImageToStream(img, os);
    std::printf("%s %dx%d\n", name.toRawUTF8(), img.getWidth(), img.getHeight());
}
static void shoot(Component& c, const String& name, const std::vector<std::pair<String, Rectangle<int>>>& parts = {}) {
    const float sc = 2.0f;
    Image img = c.createComponentSnapshot(c.getLocalBounds(), true, sc);
    save(img, name + ".png");
    for (auto& p : parts) save(img.getClippedImage((p.second.toFloat() * sc).toNearestInt()), name + "_" + p.first + ".png");
}
static void play(Processor& p, Head& h, double secs) {
    const int blk = 512;
    AudioBuffer<float> buf(2, blk);
    MidiBuffer midi;
    for (int b = 0; b < (int)(secs * 48000 / blk); ++b) {
        midi.clear();
        p.processBlock(buf, midi);
        h.ppq += blk * h.bpm / 60.0 / 48000.0;
    }
}
static void setParam(Processor& p, const char* id, float v) {
    auto* q = dynamic_cast<RangedAudioParameter*>(p.params.getParameter(id));
    q->setValueNotifyingHost(q->convertTo0to1(v));
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;
    if (argc < 4) { std::printf("lbx_shots OUTDIR BREAK.wav SNARE.wav\n"); return 1; }
    outDir = File::getCurrentWorkingDirectory().getChildFile(argv[1]);
    outDir.createDirectory();
    std::unique_ptr<Processor> p(dynamic_cast<Processor*>(createPluginFilter()));
    p->setPlayConfigDetails(0, 2, 48000, 512);
    p->prepareToPlay(48000, 512);
    Head head;
    p->setPlayHead(&head);
    String e1 = p->importBreak(File::getCurrentWorkingDirectory().getChildFile(argv[2]));
    String e2 = p->importSample(1, File::getCurrentWorkingDirectory().getChildFile(argv[3]));
    if (e1.isNotEmpty() || e2.isNotEmpty()) { std::printf("imports: %s %s\n", e1.toRawUTF8(), e2.toRawUTF8()); return 1; }
    const int W = Editor::W;
    std::vector<std::pair<String, Rectangle<int>>> parts = {
        {"top", {0, 0, W, 248}}, {"seq", {0, 244, W, 318}}, {"bottom", {0, 556, W, 274}}};

    // 1 BREAKCORE over the break imported, the snare imported, playing
    p->engine.nextPattern.store(9);
    play(*p, head, 4.4);
    auto ed = std::unique_ptr<Editor>(dynamic_cast<Editor*>(p->createEditor()));
    ed->setSize(W, Editor::H);
    ed->content().editPattern(9);
    shoot(*ed, "01_breakcore", parts);

    // 2 AMEN SEQ over AMEN10: the break's own kicks, snares and hats by their roles
    p->selectBreak(0);
    p->engine.nextPattern.store(7);
    play(*p, head, 3.1);
    ed->content().editPattern(7);
    shoot(*ed, "02_amenseq", parts);

    // 3 a step's settings (a right click): B.SNARE's x4, a HAT open, a BREAK slice
    for (auto [lane, step, pat, nm] : {std::tuple{lbx::L_BS, 24, 9, "03_step_bsnare"}, std::tuple{lbx::L_BREAK, 2, 9, "03_step_break"},
                                       std::tuple{lbx::L_HAT, 31, 5, "03_step_hat"}, std::tuple{lbx::L_BFX, 6, 15, "03_step_bfx"}}) {
        if (lane == lbx::L_BFX) p->model[pat].s[lbx::L_BFX][step].v = lbx::BFX_TAPE;   // (a TAPE to draw)
        auto se = makeStepEditor(*p, pat, lane, step, [] {});
        se->setLookAndFeel(&ed->content().getLookAndFeel());
        shoot(*se, nm);
        se->setLookAndFeel(nullptr);
    }

    // 4 JUNGLE, KEEP PITCH on at 230 BPM, the master pushed: the limiter at work
    setParam(*p, "b_keep", 1.0f);
    setParam(*p, "master", 1.0f);
    head.bpm = 230;
    p->selectBreak(3);
    p->engine.nextPattern.store(8);
    p->padSet(7, true);   // X2, latched
    play(*p, head, 2.6);
    p->padSet(1, true);   // R16 held
    play(*p, head, 0.4);
    ed->content().editPattern(8);
    shoot(*ed, "04_jungle_keep", parts);
    p->padSet(1, false);
    p->padSet(7, true);

    // 5 a file dragged over the window
    ed->content().fileDragEnter({"x.wav"}, 400, 300);
    shoot(*ed, "05_drop");
    ed->content().fileDragExit({});

    // 6 POLY: lanes of their own lengths; the second page of steps
    p->engine.nextPattern.store(11);
    play(*p, head, 2.0);
    ed->content().editPattern(11);
    shoot(*ed, "06_poly", {{"seq", {0, 244, W, 318}}});
    // 7 the DAW: CLIP GATE waiting for a clip's note, the loudness, the MIDI chip
    setParam(*p, "daw", 1.0f);
    p->engine.nextPattern.store(1);
    play(*p, head, 2.0);
    ed->content().editPattern(1);
    shoot(*ed, "07_daw", {{"header", {0, 0, W, 62}}, {"patbar", {0, 246, W, 38}}});
    // 8 the floating windows, one at a time, and the KICK editor
    setParam(*p, "daw", 0.0f);
    setParam(*p, "x_amt", 0.75f);
    setParam(*p, "b_filter", -0.35f);
    setParam(*p, "b_reso", 0.5f);
    setParam(*p, "bm_snare", 6.0f);
    setParam(*p, "bm_hat", -8.0f);
    setParam(*p, "bm_active", 3.0f);
    setParam(*p, "c_amt", 0.45f);
    setParam(*p, "k_scream", 0.4f);
    setParam(*p, "k_wreck", 6.0f);
    setParam(*p, "k_wramt", 0.6f);
    setParam(*p, "k_wrmix", 0.7f);
    setParam(*p, "k_mbm", 0.5f);
    setParam(*p, "k_mbh", 0.3f);
    setParam(*p, "k_syn", 0.35f); setParam(*p, "k_synoct", 2.0f);
    setParam(*p, "fx1_type", 1.0f); setParam(*p, "fx1_tgt", 0.0f); setParam(*p, "fx1_a", 0.5f); setParam(*p, "fx1_mix", 0.25f);
    setParam(*p, "fx2_type", 2.0f); setParam(*p, "fx2_tgt", 1.0f); setParam(*p, "fx2_a", 0.33f); setParam(*p, "fx2_b", 0.6f);
    setParam(*p, "fx3_type", 3.0f); setParam(*p, "fx3_tgt", 0.0f); setParam(*p, "fx3_a", 0.7f); setParam(*p, "fx3_b", 0.4f); setParam(*p, "fx3_c", 0.3f); setParam(*p, "fx3_mix", 1.0f);
    setParam(*p, "fx4_type", 6.0f); setParam(*p, "fx4_tgt", 3.0f); setParam(*p, "fx4_a", 0.3f); setParam(*p, "fx4_b", 0.4f); setParam(*p, "fx4_mix", 0.6f);
    setParam(*p, "c_seed", 7.0f);
    setParam(*p, "c_evolve", 2.0f);
    setParam(*p, "shr_move", 1.0f); setParam(*p, "shr_every", 2.0f);
    head.bpm = 172;
    p->selectBreak(0);
    p->storeKickMem(0); p->storeKickMem(2);
    p->model[7].kick = 3; p->model[7].brkB = 3; p->commit(7);
    p->engine.nextPattern.store(7);
    play(*p, head, 6.0);   // (the pattern before, 4 bars, plays out first)
    ed->content().editPattern(7);
    for (auto id : {"kick", "preeq", "kickeq", "disto", "sub", "cross", "duck", "filter", "snare", "hat", "master", "brkmix", "chaos", "sculpt", "wavetable", "fx", "build", "keys"}) {
        ed->content().openPanel(id);
        if (auto* c = ed->content().panel(id)) {
            shoot(*ed, String("08_panel_") + id, {{"win", c->getBounds()}});
        }
        ed->content().openPanel(id);   // (closed again)
    }
    // the WAVETABLE with a table on: FOLD, between two curves, scanned
    setParam(*p, "k_wtab", 3.0f); setParam(*p, "k_wpos", 4.4f); setParam(*p, "k_wscan", 2.0f);
    setParam(*p, "k_drive", 0.6f); setParam(*p, "k_disto", 0.8f);
    play(*p, head, 0.5);
    ed->content().openPanel("wavetable");
    if (auto* c = ed->content().panel("wavetable")) shoot(*ed, "08_panel_wavetable_on", {{"win", c->getBounds()}});
    ed->content().openPanel("wavetable");
    ed->content().openPanel("disto");
    if (auto* c = ed->content().panel("disto")) shoot(*ed, "08_panel_disto_wt", {{"win", c->getBounds()}});
    ed->content().openPanel("disto");
    ed.reset();
    return 0;
}
