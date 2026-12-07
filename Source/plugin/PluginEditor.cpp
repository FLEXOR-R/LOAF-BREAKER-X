#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

Font th::font(float h, int weight) {
    static Typeface::Ptr tf[3] = {
        Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedMedium_ttf, BinaryData::BarlowCondensedMedium_ttfSize),
        Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize),
        Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedBold_ttf, BinaryData::BarlowCondensedBold_ttfSize)};
    return Font(FontOptions(tf[jlimit(0, 2, weight)]).withHeight(h));
}

// ---- the look ----

Look::Look() {
    setColour(TextButton::buttonColourId, th::panel2);
    setColour(TextButton::textColourOffId, th::ink);
    setColour(ComboBox::outlineColourId, th::line);
    setColour(PopupMenu::backgroundColourId, th::panel);
    setColour(PopupMenu::textColourId, th::ink);
    setColour(PopupMenu::highlightedBackgroundColourId, th::accent);
    setColour(PopupMenu::highlightedTextColourId, th::bg);
}

Font Look::getTextButtonFont(TextButton&, int) { return th::font(15, 2); }

void Look::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) {
    auto r = Rectangle<float>((float)x, (float)y, (float)w, (float)h).reduced(3);
    float sz = jmin(r.getWidth(), r.getHeight()), rad = sz / 2;
    auto c = r.getCentre();
    Colour col((uint32)(int64)s.getProperties()["col"]);
    bool bip = (bool)s.getProperties()["bip"];
    g.setColour(th::panel2);
    g.fillEllipse(c.x - rad, c.y - rad, sz, sz);
    float ar = rad - 3, ang = a0 + pos * (a1 - a0), from = bip ? (a0 + a1) / 2 : a0;
    Path track;
    track.addCentredArc(c.x, c.y, ar, ar, 0, a0, a1, true);
    g.setColour(th::line);
    g.strokePath(track, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path val;
    val.addCentredArc(c.x, c.y, ar, ar, 0, jmin(from, ang), jmax(from, ang), true);
    g.setColour(col);
    g.strokePath(val, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Point<float> tip(c.x + (ar - 6) * std::sin(ang), c.y - (ar - 6) * std::cos(ang));
    g.setColour(th::ink);
    g.drawLine(Line<float>(c.getPointOnCircumference(rad * 0.15f, ang), tip), 2.0f);
}

void Look::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s) {
    // the DJ filter: a long track, its middle open; left a lowpass, right a highpass
    auto r = Rectangle<float>((float)x, (float)y, (float)w, (float)h);
    float cy = r.getCentreY(), mid = r.getCentreX();
    g.setColour(th::panel2);
    g.fillRoundedRectangle(r.withHeight(8).withCentre({mid, cy}), 4);
    g.setColour(s.isEnabled() ? th::accent : th::dim);
    float a = jmin(pos, mid), b = jmax(pos, mid);
    if (b - a > 1) g.fillRoundedRectangle(a, cy - 4, b - a, 8, 4);
    g.setColour(th::line);
    g.fillRect(mid - 1, cy - 12, 2.0f, 24.0f);
    g.setColour(th::ink);
    g.fillRoundedRectangle(pos - 7, cy - 14, 14, 28, 3);
    g.setColour(th::bg);
    g.fillRect(pos - 1, cy - 9, 2.0f, 18.0f);
}

// ---- a knob ----

Knob::Knob(Processor& p, const char* id, const char* nm, Colour c, bool bipolar) : name(nm) {
    s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    s.getProperties().set("col", (int64)c.getARGB());
    s.getProperties().set("bip", bipolar);
    s.setMouseDragSensitivity(180);
    s.setVelocityBasedMode(false);
    s.setPopupDisplayEnabled(false, false, nullptr);
    auto* prm = p.params.getParameter(id);
    att = std::make_unique<SliderParameterAttachment>(*dynamic_cast<RangedAudioParameter*>(prm), s);
    s.setDoubleClickReturnValue(true, (double)dynamic_cast<RangedAudioParameter*>(prm)->convertFrom0to1(prm->getDefaultValue()));
    s.onValueChange = [this] { repaint(); };
    s.textFromValueFunction = [prm](double) { return prm->getCurrentValueAsText(); };
    addAndMakeVisible(s);
}
void Knob::resized() { s.setBounds(getLocalBounds().withTrimmedBottom(28)); }
void Knob::paint(Graphics& g) {
    auto r = getLocalBounds().removeFromBottom(28);
    g.setColour(th::ink);
    g.setFont(th::font(13, 1));
    g.drawText(name, r.removeFromTop(14), Justification::centred, false);
    g.setColour(s.isMouseOverOrDragging() ? th::accent : th::dim);
    g.setFont(th::font(12, 0));
    g.drawText(s.getTextFromValue(s.getValue()).trim(), r, Justification::centred, false);
}

// ---- ◀ name ▶ ----

void Selector::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::panel2);
    g.fillRoundedRectangle(r, 4);
    g.setColour(th::line);
    g.drawRoundedRectangle(r.reduced(0.5f), 4, 1);
    auto in = getLocalBounds().reduced(8, 0);
    g.setColour(th::dim);
    g.setFont(th::font(15, 1));
    g.drawText(CharPointer_UTF8("\xe2\x97\x80"), in.removeFromLeft(14), Justification::centred);
    g.drawText(CharPointer_UTF8("\xe2\x96\xb6"), in.removeFromRight(14), Justification::centred);
    if (label.isNotEmpty()) {
        g.setFont(th::font(12, 1));
        g.drawText(label, in.removeFromLeft(48), Justification::centredLeft);
    }
    g.setColour(th::ink);
    g.setFont(th::font(18, 2));
    g.drawText(text ? text() : String(), in, Justification::centred, true);
}
void Selector::mouseDown(const MouseEvent& e) {
    if (step) step(e.x < getWidth() / 2 ? -1 : 1);
    repaint();
}

// ---- the break and its slices ----

void BreakView::build() {
    const lbx::Break* b = proc.breaks.empty() ? nullptr
        : &proc.breaks[(size_t)jlimit(0, (int)proc.breaks.size() - 1, (int)proc.params.getRawParameterValue("b_index")->load())];
    if (b == shown && getWidth() == shownW) return;
    shown = b; shownW = getWidth();
    lo.assign((size_t)shownW, 0); hi.assign((size_t)shownW, 0);
    if (!b || !b->len()) return;
    for (int x = 0; x < shownW; ++x) {
        int a = (int)((int64)b->len() * x / shownW), z = (int)((int64)b->len() * (x + 1) / shownW);
        float mn = 0, mx = 0;
        for (int i = a; i < z; ++i) { float v = 0.5f * (b->l[(size_t)i] + b->r[(size_t)i]); mn = jmin(mn, v); mx = jmax(mx, v); }
        lo[(size_t)x] = mn; hi[(size_t)x] = mx;
    }
}
int BreakView::sliceAt(float x) const { return jlimit(0, lbx::kSteps - 1, (int)(x / (float)getWidth() * lbx::kSteps)); }
void BreakView::paint(Graphics& g) {
    build();
    auto r = getLocalBounds().toFloat();
    g.setColour(th::panel);
    g.fillRoundedRectangle(r, 6);
    float w = r.getWidth(), h = r.getHeight(), cy = h * 0.5f + 8, amp = (h - 26) * 0.5f;
    int sl = proc.engine.heldSlice.load(), now = proc.engine.stepNow.load();
    float sw = w / lbx::kSteps;
    // the slice playing, the one held
    if (now >= 0) { g.setColour(th::accent.withAlpha(0.07f)); g.fillRect(now * sw, 0.0f, sw, h); }
    if (sl >= 0) { g.setColour(th::accent.withAlpha(0.18f)); g.fillRect(sl * sw, 0.0f, sw, h); }
    // the wave
    g.setColour(th::ink.withAlpha(0.85f));
    float scale = 1.0f;
    for (size_t x = 0; x < hi.size(); ++x) scale = jmax(scale, hi[x] * 1.1f, -lo[x] * 1.1f);
    for (size_t x = 0; x < hi.size(); ++x)
        g.fillRect((float)x, cy - hi[x] / scale * amp, 1.0f, jmax(1.0f, (hi[x] - lo[x]) / scale * amp));
    // the slices: a line each, every beat stronger, the numbers on top
    g.setFont(th::font(11, 1));
    for (int k = 0; k < lbx::kSteps; ++k) {
        float x = k * sw;
        g.setColour(k % 4 == 0 ? th::dim : th::line);
        g.fillRect(x, 16.0f, 1.0f, h - 16);
        g.setColour(k == now ? th::accent : k % 4 == 0 ? th::ink : th::dim);
        g.drawText(String(k + 1), Rectangle<float>(x, 1, sw, 14), Justification::centred, false);
    }
    // the playhead
    float pos = proc.engine.brkPos.load();
    if (pos >= 0) { g.setColour(Colours::white); g.fillRect(pos * w - 1, 16.0f, 2.0f, h - 16); }
    if (shown) {
        g.setColour(th::dim);
        g.setFont(th::font(12, 1));
        g.drawText(String(shown->bpm, 0) + " BPM  -  " + String(shown->bars) + " BARS  -  " + String(shown->slices()) + " SLICES",
                   Rectangle<float>(6, h - 16, w - 12, 14), Justification::bottomRight, false);
    }
}
void BreakView::mouseDown(const MouseEvent& e) { proc.engine.heldSlice.store(sliceAt((float)e.x)); repaint(); }
void BreakView::mouseDrag(const MouseEvent& e) {
    int s = sliceAt((float)e.x);
    if (s != proc.engine.heldSlice.load()) proc.engine.heldSlice.store(s);
}
void BreakView::mouseUp(const MouseEvent&) { proc.engine.heldSlice.store(-1); repaint(); }

// ---- the pattern ----

static const char* const LANE[lbx::L_N] = {"BREAK", "KICK", "SNARE", "HAT", "CLAP"};

Rectangle<float> SeqGrid::cell(int lane, int step) const {
    float w = (float)(getWidth() - labelW), cw = w / lbx::kSteps, ch = (float)getHeight() / lbx::L_N;
    float gap = (step % 4 == 3) ? 4.0f : 2.0f;
    return {labelW + step * cw, lane * ch + 1, cw - gap, ch - 3};
}
bool SeqGrid::at(Point<float> p, int& lane, int& step) const {
    if (p.x < labelW) return false;
    lane = (int)(p.y / ((float)getHeight() / lbx::L_N));
    step = (int)((p.x - labelW) / ((float)(getWidth() - labelW) / lbx::kSteps));
    return lane >= 0 && lane < lbx::L_N && step >= 0 && step < lbx::kSteps;
}
void SeqGrid::paint(Graphics& g) {
    const lbx::Pattern& P = proc.engine.patterns[editing];
    int now = proc.engine.patternNow.load() == editing ? proc.engine.stepNow.load() : -1;
    float ch = (float)getHeight() / lbx::L_N;
    for (int l = 0; l < lbx::L_N; ++l) {
        auto lab = Rectangle<float>(0, l * ch + 1, labelW - 8.0f, ch - 3);
        g.setColour(th::panel2);
        g.fillRoundedRectangle(lab, 4);
        g.setColour(th::lane[l]);
        g.fillRect(lab.withWidth(4));
        g.setColour(th::ink);
        g.setFont(th::font(15, 2));
        g.drawText(LANE[l], lab.withTrimmedLeft(12), Justification::centredLeft, false);
        for (int k = 0; k < lbx::kSteps; ++k) {
            auto r = cell(l, k);
            uint8_t v = P.get(l, k);
            bool beat = k % 4 == 0;
            Colour off = beat ? Colour(0xff1f1e1c) : th::panel2;
            if (l == lbx::L_BREAK) {
                // the loop's own slice faint, another slice bright with its number, HOLD a line, REST a cross
                bool own = v == lbx::BK_LOOP, slice = v >= lbx::BK_SLICE0 && v < lbx::BK_SLICE0 + lbx::kSteps;
                g.setColour(slice ? th::accent.withAlpha(0.9f) : off);
                g.fillRoundedRectangle(r, 3);
                g.setFont(th::font(12, 2));
                if (own) { g.setColour(th::dim); g.drawText(String(k + 1), r, Justification::centred, false); }
                else if (slice) { g.setColour(th::bg); g.drawText(String(v - lbx::BK_SLICE0 + 1), r, Justification::centred, false); }
                else if (v == lbx::BK_HOLD) { g.setColour(th::ink); g.fillRect(r.getX() + 2, r.getCentreY() - 1, r.getWidth() - 2, 2.0f); }
                else if (v == lbx::BK_REST) {
                    g.setColour(th::lane[1]);
                    auto c = r.reduced(r.getWidth() * 0.3f, r.getHeight() * 0.3f);
                    g.drawLine(Line<float>(c.getTopLeft(), c.getBottomRight()), 2);
                    g.drawLine(Line<float>(c.getTopRight(), c.getBottomLeft()), 2);
                }
            } else {
                Colour c = th::lane[l];
                g.setColour(v ? (v >= 2 ? c : c.withAlpha(0.6f)) : off);
                g.fillRoundedRectangle(r, 3);
                if (l == lbx::L_HAT && v == 2) {   // open: hollow at the top
                    g.setColour(th::bg);
                    g.fillRoundedRectangle(r.reduced(4).withHeight(r.getHeight() * 0.4f), 2);
                }
                if (v >= 2 && l != lbx::L_HAT) { g.setColour(th::bg); g.fillEllipse(r.getCentreX() - 2.5f, r.getCentreY() - 2.5f, 5, 5); }
                if (l == lbx::L_HAT && v == 3) { g.setColour(th::bg); g.fillEllipse(r.getCentreX() - 2.5f, r.getCentreY() - 2.5f, 5, 5); }
            }
            if (k == now) { g.setColour(Colours::white.withAlpha(0.22f)); g.fillRoundedRectangle(r, 3); }
        }
    }
}
void SeqGrid::breakStep(int step, int d) {
    // LOOP, the slices 1..32, HOLD, REST, round
    static const int N = lbx::kSteps + 3;
    auto& P = proc.engine.patterns[editing];
    uint8_t v = P.get(lbx::L_BREAK, step);
    int i = v == lbx::BK_LOOP ? 0 : v == lbx::BK_HOLD ? N - 2 : v == lbx::BK_REST ? N - 1 : v;
    i = ((i + d) % N + N) % N;
    P.set(lbx::L_BREAK, step, (uint8_t)(i == 0 ? lbx::BK_LOOP : i == N - 2 ? lbx::BK_HOLD : i == N - 1 ? lbx::BK_REST : i));
    repaint();
}
void SeqGrid::breakMenu(int step) {
    PopupMenu m, sl;
    m.addItem(1000, "LOOP (its own slice)");
    m.addItem(1001, "HOLD (the slice before rings on)");
    m.addItem(1002, "REST (silence)");
    for (int k = 0; k < lbx::kSteps; ++k) sl.addItem(1 + k, "SLICE " + String(k + 1));
    m.addSubMenu("SLICE", sl);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [this, step](int r) {
        if (!r) return;
        uint8_t v = r == 1000 ? lbx::BK_LOOP : r == 1001 ? lbx::BK_HOLD : r == 1002 ? lbx::BK_REST : (uint8_t)r;
        proc.engine.patterns[editing].set(lbx::L_BREAK, step, v);
        repaint();
    });
}
void SeqGrid::mouseDown(const MouseEvent& e) {
    int l, k;
    if (!at(e.position, l, k)) {
        // a lane's name: hear it
        int lane = (int)(e.position.y / ((float)getHeight() / lbx::L_N));
        if (lane >= 1 && lane < lbx::L_N) proc.engine.audition.store(lane - 1);
        return;
    }
    auto& P = proc.engine.patterns[editing];
    dragLane = l; dragStep = k; dragY = e.position.y;
    if (l == lbx::L_BREAK) {
        if (e.mods.isPopupMenu()) { dragLane = -1; breakMenu(k); }
        return;
    }
    uint8_t v = P.get(l, k);
    if (e.mods.isPopupMenu() || e.mods.isShiftDown()) paintVal = v == 2 ? 1 : 2;   // accent (the HAT: open)
    else paintVal = v ? 0 : 1;
    P.set(l, k, (uint8_t)paintVal);
    repaint();
}
void SeqGrid::mouseDrag(const MouseEvent& e) {
    if (dragLane < 0) return;
    if (dragLane == lbx::L_BREAK) {
        // up and down: through LOOP, the slices, HOLD, REST
        int d = (int)((dragY - e.position.y) / 8.0f);
        if (d) { breakStep(dragStep, d); dragY -= d * 8.0f; }
        return;
    }
    int l, k;
    if (at({e.position.x, (dragLane + 0.5f) * getHeight() / lbx::L_N}, l, k) && k != dragStep) {
        proc.engine.patterns[editing].set(dragLane, k, (uint8_t)paintVal);
        dragStep = k;
        repaint();
    }
}
void SeqGrid::mouseUp(const MouseEvent&) { dragLane = -1; }
void SeqGrid::mouseDoubleClick(const MouseEvent& e) {
    int l, k;
    if (at(e.position, l, k) && l == lbx::L_BREAK) { proc.engine.patterns[editing].set(l, k, lbx::BK_LOOP); repaint(); }
}
void SeqGrid::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    int l, k;
    if (at(e.position, l, k) && l == lbx::L_BREAK && std::abs(w.deltaY) > 0.0f) breakStep(k, w.deltaY > 0 ? 1 : -1);
}

// ---- a pad ----

void Pad::paint(Graphics& g) {
    bool on = down || (lit && lit());
    auto r = getLocalBounds().toFloat().reduced(1);
    g.setColour(on ? col : th::panel2);
    g.fillRoundedRectangle(r, 5);
    g.setColour(on ? col : th::line);
    g.drawRoundedRectangle(r, 5, 1.5f);
    g.setColour(on ? th::bg : th::ink);
    g.setFont(th::font(16, 2));
    g.drawText(name, getLocalBounds(), Justification::centred, false);
}
void Pad::mouseDown(const MouseEvent&) {
    if (toggle) { if (changed) changed(!(lit && lit())); }
    else { down = true; if (changed) changed(true); }
    repaint();
}
void Pad::mouseUp(const MouseEvent&) {
    if (!toggle && down) { down = false; if (changed) changed(false); }
    repaint();
}

// ---- the window ----

Main::Main(Processor& p) : proc(p), brk(p), grid(p) {
    setLookAndFeel(&look);
    face = ImageCache::getFromMemory(BinaryData::loaflord_face_png, BinaryData::loaflord_face_pngSize);
    addAndMakeVisible(brk);
    addAndMakeVisible(grid);
    grid.editing = proc.engine.patternNow.load();

    // the break
    brkSel.label = "BREAK";
    brkSel.text = [this] {
        if (proc.breaks.empty()) return String("NO BREAK");
        int i = jlimit(0, (int)proc.breaks.size() - 1, (int)proc.params.getRawParameterValue("b_index")->load());
        return String(proc.breaks[(size_t)i].name);
    };
    brkSel.step = [this](int d) {
        int n = (int)proc.breaks.size();
        if (!n) return;
        auto* q = proc.params.getParameter("b_index");
        int i = (int)proc.params.getRawParameterValue("b_index")->load();
        i = ((i + d) % n + n) % n;
        q->setValueNotifyingHost(dynamic_cast<RangedAudioParameter*>(q)->convertTo0to1((float)i));
    };
    addAndMakeVisible(brkSel);

    // the kick
    kickSel.label = "PRESET";
    kickSel.text = [this] { int n; return String(lbx::kickPresets(n)[kickPreset].name); };
    kickSel.step = [this](int d) {
        int n; lbx::kickPresets(n);
        kickPreset = ((kickPreset + d) % n + n) % n;
        proc.applyKickPreset(kickPreset);
    };
    addAndMakeVisible(kickSel);
    typeSel.label = "DISTO";
    typeSel.text = [this] {
        static const char* T[] = {"CLIP", "TANH", "FOLD", "RECT", "TUBE", "CRUSH"};
        return String(T[jlimit(0, 5, (int)proc.params.getRawParameterValue("k_type")->load())]);
    };
    typeSel.step = [this](int d) {
        auto* q = proc.params.getParameter("k_type");
        int i = ((int)proc.params.getRawParameterValue("k_type")->load() + d + 6) % 6;
        q->setValueNotifyingHost(dynamic_cast<RangedAudioParameter*>(q)->convertTo0to1((float)i));
    };
    addAndMakeVisible(typeSel);

    Colour kc = th::lane[lbx::L_KICK];
    struct K { const char* id; const char* name; bool bip; };
    const K kick[] = {{"k_tune", "TUNE", false}, {"k_drop", "DROP", false}, {"k_dropms", "DROP TIME", false},
                      {"k_decay", "DECAY", false}, {"k_click", "CLICK", false}, {"k_punch", "PUNCH", false},
                      {"k_drive", "DRIVE", false}, {"k_disto", "DISTO", false},
                      {"k_eql", "PRE LOW", true}, {"k_eqm", "PRE MID", true}, {"k_eqmhz", "MID FREQ", false},
                      {"k_eqh", "PRE HIGH", true}, {"k_tone", "TONE", false}, {"k_xsub", "SUB SPLIT", false},
                      {"k_level", "LEVEL", false}};
    for (auto& k : kick) addAndMakeVisible(kickKnobs.add(new Knob(p, k.id, k.name, kc, k.bip)));
    const char* dn[3] = {"s", "h", "c"};
    const char* dk[4] = {"_level", "_tune", "_decay", "_tone"};
    const char* dl[4] = {"LEVEL", "TUNE", "DECAY", "TONE"};
    for (int d = 0; d < 3; ++d)
        for (int q = 0; q < 4; ++q)
            addAndMakeVisible(drumKnobs.add(new Knob(p, (String(dn[d]) + dk[q]).toRawUTF8(), dl[q], th::lane[2 + d], q == 1)));
    const K mix[] = {{"b_level", "BREAK", false}, {"b_pitch", "PITCH", true}, {"duck", "DUCK", false}, {"swing", "SWING", false},
                     {"m_kick", "KICK", false}, {"m_drums", "DRUMS", false}, {"master", "MASTER", false}};
    for (auto& k : mix) addAndMakeVisible(mixKnobs.add(new Knob(p, k.id, k.name, th::accent, k.bip)));

    // the live pads
    struct PD { const char* name; int roll; };
    const PD rolls[] = {{"ROLL 1/8", 1}, {"ROLL 1/16", 2}, {"ROLL 1/32", 3}};
    for (auto& r : rolls) {
        auto* pd = pads.add(new Pad());
        pd->name = r.name; pd->col = th::accent;
        int v = r.roll;
        pd->changed = [this, v](bool on) { if (on) proc.engine.roll.store(v); else if (proc.engine.roll.load() == v) proc.engine.roll.store(0); };
        addAndMakeVisible(pd);
    }
    auto* kk = pads.add(new Pad());
    kk->name = "KILL KICK"; kk->toggle = true; kk->col = th::lane[lbx::L_KICK];
    kk->lit = [this] { return proc.engine.killKick.load(); };
    kk->changed = [this](bool on) { proc.engine.killKick.store(on); };
    addAndMakeVisible(kk);
    auto* kb = pads.add(new Pad());
    kb->name = "KILL BREAK"; kb->toggle = true; kb->col = th::lane[lbx::L_KICK];
    kb->lit = [this] { return proc.engine.killBreak.load(); };
    kb->changed = [this](bool on) { proc.engine.killBreak.store(on); };
    addAndMakeVisible(kb);

    filter.setSliderStyle(Slider::LinearHorizontal);
    filter.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    filterAtt = std::make_unique<SliderParameterAttachment>(*dynamic_cast<RangedAudioParameter*>(p.params.getParameter("b_filter")), filter);
    filter.setDoubleClickReturnValue(true, 0.0);
    addAndMakeVisible(filter);

    // the transport
    play.name = "PLAY"; play.toggle = true; play.col = th::accent;
    play.lit = [this] { return proc.engine.internalPlay.load() || proc.hostPlaying.load(); };
    play.changed = [this](bool on) { proc.engine.internalPlay.store(on); };
    addAndMakeVisible(play);
    tempo.setSliderStyle(Slider::LinearBarVertical);
    tempo.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    tempo.setMouseDragSensitivity(600);
    tempo.setAlpha(0.0f);   // drawn by Main; only its dragging is used
    tempoAtt = std::make_unique<SliderParameterAttachment>(*dynamic_cast<RangedAudioParameter*>(p.params.getParameter("tempo")), tempo);
    tempo.setDoubleClickReturnValue(true, 170.0);
    addAndMakeVisible(tempo);

    // the pattern's tools
    clear.onClick = [this] { proc.engine.patterns[grid.editing].clear(); grid.repaint(); };
    copy.onClick = [this] { clip.copyFrom(proc.engine.patterns[grid.editing]); clipFull = true; };
    paste.onClick = [this] { if (clipFull) { proc.engine.patterns[grid.editing].copyFrom(clip); grid.repaint(); } };
    for (auto* b : {&clear, &copy, &paste}) addAndMakeVisible(b);

    startTimerHz(30);
}
Main::~Main() { setLookAndFeel(nullptr); }

void Main::resized() {
    const int X = 16, R = Editor::W - 16;
    // the header
    play.setBounds(560, 14, 84, 38);
    tempo.setBounds(654, 12, 104, 42);
    brkSel.setBounds(770, 14, 250, 38);
    meter = {1032, 12, 72, 42};
    // the break
    brk.setBounds(X, 70, R - X, 120);
    // the pattern
    for (int i = 0; i < lbx::kPatterns; ++i) tabs[i] = {X + SeqGrid::labelW + i * 96, 200, 92, 28};
    clear.setBounds(R - 3 * 74 + 4, 200, 70, 28);
    copy.setBounds(R - 2 * 74 + 4, 200, 70, 28);
    paste.setBounds(R - 74 + 4, 200, 70, 28);
    grid.setBounds(X, 236, R - X, 160);
    // the live row
    int px = X + SeqGrid::labelW;
    for (int i = 0; i < pads.size(); ++i) pads[i]->setBounds(px + i * 104, 406, 98, 40);
    filter.setBounds(px + 5 * 104 + 70, 406, R - (px + 5 * 104 + 70), 40);
    // the panels
    const int top = 458, kw = 560;
    kickSel.setBounds(X + 70, top + 6, 220, 28);
    typeSel.setBounds(X + 300, top + 6, 160, 28);
    for (int i = 0; i < kickKnobs.size(); ++i) {
        int row = i < 8 ? 0 : 1, col = i < 8 ? i : i - 8;
        kickKnobs[i]->setBounds(X + 8 + col * 68, top + 42 + row * 96, 64, 92);
    }
    kickName = {X, top, 70, 40};
    int dx = X + kw + 12;
    for (int d = 0; d < 3; ++d) {
        drumName[d] = {dx + 6, top + 42 + d * 66, 64, 58};
        for (int q = 0; q < 4; ++q) drumKnobs[d * 4 + q]->setBounds(dx + 72 + q * 52, top + 38 + d * 66, 50, 66);
    }
    int mx = dx + 288;
    for (int i = 0; i < mixKnobs.size(); ++i) {
        int row = i < 4 ? 0 : 1, col = i < 4 ? i : i - 4;
        mixKnobs[i]->setBounds(mx + 6 + col * 58, top + 42 + row * 96, 56, 92);
    }
}

void Main::paint(Graphics& g) {
    g.fillAll(th::bg);
    // the header: the LOAF LORD, the name
    g.drawImage(face, Rectangle<float>(16, 8, 50, 50), RectanglePlacement::centred);
    g.setColour(th::ink);
    g.setFont(th::font(34, 2));
    g.drawText("LOAF BREAKER", 76, 10, 260, 40, Justification::centredLeft, false);
    float tw = GlyphArrangement::getStringWidth(th::font(34, 2), "LOAF BREAKER");
    g.setColour(th::lane[lbx::L_KICK]);
    g.drawText("X", 76 + (int)tw + 8, 10, 40, 40, Justification::centredLeft, false);
    g.setColour(th::dim);
    g.setFont(th::font(13, 1));
    g.drawText("KICKS  -  BREAKS  -  DRUMS", 78, 44, 300, 16, Justification::centredLeft, false);
    // the tempo
    auto tr = tempo.getBounds().toFloat();
    g.setColour(th::panel2);
    g.fillRoundedRectangle(tr, 4);
    bool sync = proc.hostPlaying.load();
    g.setColour(th::ink);
    g.setFont(th::font(24, 2));
    g.drawText(String(proc.engine.tempoNow.load(), 1), tr.withTrimmedBottom(12), Justification::centred, false);
    g.setColour(sync ? th::lane[3] : th::dim);
    g.setFont(th::font(11, 1));
    g.drawText(sync ? "HOST SYNC" : "BPM  (DRAG)", tr.withTrimmedTop(28), Justification::centred, false);
    // the meter
    for (int c = 0; c < 2; ++c) {
        auto m = Rectangle<float>((float)meter.getX() + c * 14, (float)meter.getY(), 10, (float)meter.getHeight());
        g.setColour(th::panel2);
        g.fillRoundedRectangle(m, 2);
        float v = c ? proc.engine.peakR.load() : proc.engine.peakL.load();
        float hgt = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels(v, -60.0f) + 60.0f) / 60.0f) * m.getHeight();
        g.setColour(v > 0.97f ? th::lane[1] : th::accent);
        g.fillRect(m.withTop(m.getBottom() - hgt));
    }
    g.setColour(th::dim);
    g.setFont(th::font(11, 1));
    g.drawText("OUT", meter.getX() + 30, meter.getY(), 40, meter.getHeight(), Justification::centredLeft, false);
    // the patterns
    g.setColour(th::dim);
    g.setFont(th::font(13, 2));
    g.drawText("PATTERN", 16, 200, SeqGrid::labelW - 8, 28, Justification::centredLeft, false);
    int playing = proc.engine.patternNow.load(), asked = proc.engine.nextPattern.load();
    for (int i = 0; i < lbx::kPatterns; ++i) {
        auto r = tabs[i].toFloat();
        bool ed = i == grid.editing;
        g.setColour(ed ? th::accent : th::panel2);
        g.fillRoundedRectangle(r, 4);
        if (i == playing && (proc.engine.stepNow.load() >= 0)) { g.setColour(th::lane[3]); g.fillRect(r.getX() + 4, r.getBottom() - 4, r.getWidth() - 8, 2.0f); }
        if (i == asked && (Time::getMillisecondCounter() / 200) % 2) { g.setColour(th::lane[2]); g.drawRoundedRectangle(r, 4, 2); }
        g.setColour(ed ? th::bg : th::ink);
        g.setFont(th::font(14, 2));
        g.drawText(String(i + 1) + "  " + lbx::patternNames()[i], r, Justification::centred, false);
    }
    // the live row
    g.setColour(th::dim);
    g.setFont(th::font(13, 2));
    g.drawText("LIVE", 16, 406, SeqGrid::labelW - 8, 40, Justification::centredLeft, false);
    auto fr = filter.getBounds();
    g.drawText("BREAK FILTER", fr.getX() - 66, fr.getY(), 64, 40, Justification::centredLeft, false);
    g.setFont(th::font(11, 1));
    g.drawText("LOW PASS", fr.getX(), fr.getBottom() - 6, 80, 12, Justification::centredLeft, false);
    g.drawText("HIGH PASS", fr.getRight() - 80, fr.getBottom() - 6, 80, 12, Justification::centredRight, false);
    // the panels
    const int top = 458, X = 16, kw = 560;
    auto panelAt = [&](Rectangle<int> r, const char* t, Colour c) {
        g.setColour(th::panel);
        g.fillRoundedRectangle(r.toFloat(), 6);
        g.setColour(c);
        g.fillRect((float)r.getX(), (float)r.getY() + 10, 3.0f, 20.0f);
        g.setColour(th::ink);
        g.setFont(th::font(20, 2));
        g.drawText(t, r.getX() + 12, r.getY() + 4, 120, 32, Justification::centredLeft, false);
    };
    panelAt({X, top, kw, 248}, "KICK", th::lane[1]);
    panelAt({X + kw + 12, top, 276, 248}, "DRUMS", th::lane[2]);
    panelAt({X + kw + 300, top, Editor::W - 16 - (X + kw + 300), 248}, "MIX", th::accent);
    g.setColour(th::line);
    g.fillRect(X + 8, top + 137, kw - 16, 1);
    static const char* DN[3] = {"SNARE", "HAT", "CLAP"};
    for (int d = 0; d < 3; ++d) {
        g.setColour(th::lane[2 + d]);
        g.setFont(th::font(16, 2));
        g.drawText(DN[d], drumName[d].withTrimmedBottom(16), Justification::centredLeft, false);
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        g.drawText("CLICK: HEAR", drumName[d].withTrimmedTop(30), Justification::centredLeft, false);
    }
}

void Main::mouseDown(const MouseEvent& e) {
    for (int i = 0; i < lbx::kPatterns; ++i)
        if (tabs[i].contains(e.getPosition())) {
            grid.editing = i;
            proc.engine.nextPattern.store(i);
            grid.repaint(); repaint();
            return;
        }
    for (int d = 0; d < 3; ++d)
        if (drumName[d].contains(e.getPosition())) proc.engine.audition.store(1 + d);
    if (kickName.contains(e.getPosition())) proc.engine.audition.store(0);
}

void Main::timerCallback() {
    brk.repaint();
    grid.repaint();
    repaint(tempo.getBounds());
    repaint(meter.expanded(2));
    for (auto& t : tabs) repaint(t.expanded(2));
    for (auto* p : pads) p->repaint();
    play.repaint();
    typeSel.repaint();
    brkSel.repaint();
}

Editor::Editor(Processor& p) : AudioProcessorEditor(p), main(p) {
    addAndMakeVisible(main);
    main.setBounds(0, 0, W, H);
    setResizable(true, true);
    setResizeLimits(W * 6 / 10, H * 6 / 10, W * 2, H * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio((double)W / H);
    setSize(W, H);
}
void Editor::resized() {
    float s = (float)getWidth() / W;
    main.setTransform(AffineTransform::scale(s));
}
