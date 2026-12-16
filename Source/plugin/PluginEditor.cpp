#include "PluginEditor.h"
#include "BinaryData.h"
#include "Panels.h"

using namespace juce;

static const char* const LANE[lbx::L_N] = {"BREAK", "B.KICK", "B.SNARE", "B.HAT", "B.FX", "KICK", "SNARE", "HAT", "CLAP"};

Colour th::lane(int l) {
    switch (l) {
    case lbx::L_BREAK: return accent;
    case lbx::L_BK: case lbx::L_KICK: return kick;
    case lbx::L_BS: case lbx::L_SNARE: return snare;
    case lbx::L_BH: case lbx::L_HAT: return hat;
    case lbx::L_BFX: return fx;
    default: return clap;
    }
}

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
    setColour(TextButton::buttonOnColourId, th::accent);
    setColour(TextButton::textColourOnId, th::bg);
    setColour(ComboBox::outlineColourId, th::line);
    setColour(ComboBox::backgroundColourId, th::panel2);
    setColour(ComboBox::textColourId, th::ink);
    setColour(PopupMenu::backgroundColourId, th::panel);
    setColour(PopupMenu::textColourId, th::ink);
    setColour(PopupMenu::highlightedBackgroundColourId, th::accent);
    setColour(PopupMenu::highlightedTextColourId, th::bg);
    setColour(Label::textColourId, th::ink);
    setColour(Label::textWhenEditingColourId, th::ink);
    setColour(TextEditor::backgroundColourId, th::panel2);
    setColour(TextEditor::textColourId, th::ink);
    setColour(TextEditor::highlightColourId, th::accent.withAlpha(0.3f));
    setColour(CaretComponent::caretColourId, th::accent);
    setColour(ToggleButton::textColourId, th::ink);
    setColour(ToggleButton::tickColourId, th::accent);
    setColour(Slider::trackColourId, th::accent);
    setColour(Slider::backgroundColourId, th::panel2);
    setColour(Slider::thumbColourId, th::ink);
    setColour(Slider::textBoxTextColourId, th::ink);
    setColour(Slider::textBoxOutlineColourId, th::line);
    setColour(BubbleComponent::backgroundColourId, th::panel);
}
Font Look::getTextButtonFont(TextButton&, int) { return th::font(15, 2); }
Font Look::getPopupMenuFont() { return th::font(16, 1); }
Font Look::getLabelFont(Label& l) { return l.getProperties()["own"] ? l.getFont() : th::font(17, 1); }
Font Look::getComboBoxFont(ComboBox&) { return th::font(16, 1); }
void Look::drawToggleButton(Graphics& g, ToggleButton& b, bool over, bool) {
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft(r.getHeight()).reduced(3);
    bool on = b.getToggleState();
    g.setColour(on ? th::accent : th::panel2);
    g.fillRoundedRectangle(box, 3);
    g.setColour(on ? th::accent : over ? th::ink : th::line);
    g.drawRoundedRectangle(box, 3, 1.5f);
    if (on) {
        Path tick;
        tick.startNewSubPath(box.getX() + box.getWidth() * 0.25f, box.getCentreY());
        tick.lineTo(box.getX() + box.getWidth() * 0.43f, box.getBottom() - box.getHeight() * 0.28f);
        tick.lineTo(box.getRight() - box.getWidth() * 0.22f, box.getY() + box.getHeight() * 0.28f);
        g.setColour(th::bg);
        g.strokePath(tick, PathStrokeType(2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour(th::ink);
    g.setFont(th::font(16, 2));
    g.drawText(b.getButtonText(), r.withTrimmedLeft(8), Justification::centredLeft, false);
}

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

void Look::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle st, Slider& s) {
    auto r = Rectangle<float>((float)x, (float)y, (float)w, (float)h);
    float cy = r.getCentreY();
    if (st == Slider::LinearVertical) {   // a fader (BREAK MIX)
        Colour col((uint32)(int64)s.getProperties()["col"]);
        float cx = r.getCentreX();
        g.setColour(th::panel2);
        g.fillRoundedRectangle(Rectangle<float>(8, r.getHeight()).withCentre({cx, r.getCentreY()}), 4);
        float zero = (float)s.getPositionOfValue(0.0);   // the 0 dB mark
        g.setColour(th::dim);
        g.fillRect(cx - 14, zero - 1, 28.0f, 2.0f);
        g.setColour(col);
        g.fillRoundedRectangle(cx - 4, jmin(pos, zero), 8, std::abs(zero - pos), 3);
        g.setColour(th::ink);
        g.fillRoundedRectangle(cx - 16, pos - 6, 32, 12, 3);
        g.setColour(th::bg);
        g.fillRect(cx - 10, pos - 1, 20.0f, 2.0f);
        return;
    }
    if (!(bool)s.getProperties()["dj"]) {   // a plain bar (the step editor)
        g.setColour(th::panel2);
        g.fillRoundedRectangle(r.withHeight(6).withCentre({r.getCentreX(), cy}), 3);
        float from = (bool)s.getProperties()["bip"] ? r.getCentreX() : r.getX();
        g.setColour(th::accent);
        g.fillRoundedRectangle(jmin(from, pos), cy - 3, std::abs(pos - from), 6, 3);
        g.setColour(th::ink);
        g.fillEllipse(pos - 6, cy - 6, 12, 12);
        return;
    }
    // the DJ filter: a long track, its middle open; left a lowpass, right a highpass
    float mid = r.getCentreX();
    g.setColour(th::panel2);
    g.fillRoundedRectangle(r.withHeight(8).withCentre({mid, cy}), 4);
    g.setColour(th::accent);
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
    auto* prm = dynamic_cast<RangedAudioParameter*>(p.params.getParameter(id));
    att = std::make_unique<SliderParameterAttachment>(*prm, s);
    s.setDoubleClickReturnValue(true, (double)prm->convertFrom0to1(prm->getDefaultValue()));
    s.onValueChange = [this] { repaint(); };
    s.textFromValueFunction = [prm](double) { return prm->getCurrentValueAsText(); };
    addAndMakeVisible(s);
}
void Knob::resized() { s.setBounds(getLocalBounds().withTrimmedBottom(28)); }
void Knob::paint(Graphics& g) {
    auto r = getLocalBounds().removeFromBottom(28);
    g.setColour(th::ink);
    g.setFont(th::font(13, 1));
    g.drawText(nameFn ? nameFn() : name, r.removeFromTop(14), Justification::centred, false);
    g.setColour(s.isMouseOverOrDragging() ? th::accent : th::dim);
    g.setFont(th::font(12, 0));
    g.drawText(valueFn ? valueFn() : s.getTextFromValue(s.getValue()).trim(), r, Justification::centred, false);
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
        g.drawText(label, in.removeFromLeft(labelW), Justification::centredLeft);
    }
    g.setColour(th::ink);
    g.setFont(th::font(17, 2));
    g.drawText(text ? text() : String(), in, Justification::centred, true);
}
void Selector::mouseDown(const MouseEvent& e) {
    if (step) step(e.x < getWidth() / 2 ? -1 : 1, e.mods.isShiftDown());
    repaint();
}
void Selector::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    if (step && std::abs(w.deltaY) > 0.0f) step(w.deltaY > 0 ? 1 : -1, e.mods.isShiftDown());
    repaint();
}

// ---- the break, its slices and their roles ----

void BreakView::build() {
    const lbx::Break* b = proc.breakShown();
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
int BreakView::sliceAt(float x) const {
    int n = shown ? shown->slices() : 32;
    return jlimit(0, n - 1, (int)(x / (float)getWidth() * (float)n));
}
void BreakView::paint(Graphics& g) {
    build();
    auto r = getLocalBounds().toFloat();
    g.setColour(th::panel);
    g.fillRoundedRectangle(r, 6);
    if (!shown) return;
    int ns = shown->slices();
    float w = r.getWidth(), wh = r.getHeight() - roleH, cy = wh * 0.5f + 8, amp = (wh - 26) * 0.5f, sw = w / (float)ns;
    int held = proc.engine.heldSlice.load(), snd = -1;
    float pos = proc.engine.brkPos.load();
    if (pos >= 0) snd = jlimit(0, ns - 1, (int)(pos * (float)ns));
    if (snd >= 0) { g.setColour(th::accent.withAlpha(0.08f)); g.fillRect((float)snd * sw, 0.0f, sw, wh); }
    if (held >= 0) { g.setColour(th::accent.withAlpha(0.2f)); g.fillRect((float)held * sw, 0.0f, sw, wh); }
    // the wave
    g.setColour(th::ink.withAlpha(0.85f));
    float scale = 1.0f;
    for (size_t x = 0; x < hi.size(); ++x) scale = jmax(scale, hi[x] * 1.1f, -lo[x] * 1.1f);
    for (size_t x = 0; x < hi.size(); ++x)
        g.fillRect((float)x, cy - hi[x] / scale * amp, 1.0f, jmax(1.0f, (hi[x] - lo[x]) / scale * amp));
    // the slices: a line each, every beat stronger, the numbers on top
    g.setFont(th::font(11, 1));
    int every = ns > 64 ? 4 : ns > 32 ? 2 : 1;
    for (int k = 0; k < ns; ++k) {
        float x = (float)k * sw;
        g.setColour(k % 4 == 0 ? th::dim : th::line);
        g.fillRect(x, 16.0f, 1.0f, wh - 16);
        if (k % every == 0) {
            g.setColour(k == snd ? th::accent : k % 4 == 0 ? th::ink : th::dim);
            g.drawText(String(k + 1), Rectangle<float>(x, 1, sw * (float)every, 14), Justification::centredLeft, false);
        }
    }
    if (pos >= 0) { g.setColour(Colours::white); g.fillRect(pos * w - 1, 16.0f, 2.0f, wh - 16); }
    // the roles: K S H rows, a slice's cell lit when it has the role (a click changes it)
    static const char* RN[3] = {"K", "S", "H"};
    static const uint8_t RB[3] = {lbx::R_K, lbx::R_S, lbx::R_H};
    const Colour RC[3] = {th::kick, th::snare, th::hat};
    for (int j = 0; j < 3; ++j) {
        float y = wh + (float)j * 13.0f;
        for (int k = 0; k < ns; ++k) {
            auto c = Rectangle<float>((float)k * sw + 1, y + 1, sw - 2, 11);
            bool on = (shown->roles[(size_t)k] & RB[j]) != 0;
            g.setColour(on ? RC[j] : th::panel2);
            g.fillRoundedRectangle(c, 2);
            if (on && sw > 10) { g.setColour(th::bg); g.setFont(th::font(10, 2)); g.drawText(RN[j], c, Justification::centred, false); }
        }
    }
}
void BreakView::mouseDown(const MouseEvent& e) {
    if (!shown) return;
    float wh = (float)getHeight() - roleH;
    if (e.position.y >= wh) {   // a role toggled
        int j = jlimit(0, 2, (int)((e.position.y - wh) / 13.0f));
        static const uint8_t RB[3] = {lbx::R_K, lbx::R_S, lbx::R_H};
        proc.toggleRole(sliceAt(e.position.x), RB[j]);
        repaint();
        return;
    }
    playing = true;
    proc.engine.heldSlice.store(sliceAt(e.position.x));
    repaint();
}
void BreakView::mouseDrag(const MouseEvent& e) {
    if (!playing) return;
    int s = sliceAt(e.position.x);
    if (s != proc.engine.heldSlice.load()) proc.engine.heldSlice.store(s);
}
void BreakView::mouseUp(const MouseEvent&) {
    if (playing) proc.engine.heldSlice.store(-1);
    playing = false;
    repaint();
}

// ---- a step's settings (right click) ----

class StepEditor : public Component {
public:
    StepEditor(Processor& p, int pat, int lane, int step, std::function<void()> changed)
        : proc(p), P(pat), L(lane), S(step), onChange(std::move(changed)) {
        lbx::Step& s = st();
        title = String(LANE[L]) + "  STEP " + String(S + 1);
        const lbx::Break* b = proc.breakFor(P);
        int ns = b ? b->slices() : 32;
        if (L == lbx::L_BREAK) {
            what.addItem("LOOP (its own slice)", 1);
            what.addItem("HOLD (rings on)", 2);
            what.addItem("REST (silence)", 3);
            for (int k = 0; k < ns; ++k) what.addItem("SLICE " + String(k + 1), 10 + k);
            what.setSelectedId(s.v == lbx::BK_LOOP ? 1 : s.v == lbx::BK_HOLD ? 2 : s.v == lbx::BK_REST ? 3 : 10 + (s.v - lbx::BK_SLICE0) % ns,
                               dontSendNotification);
            what.onChange = [this] {
                int id = what.getSelectedId();
                st().v = id == 1 ? lbx::BK_LOOP : id == 2 ? lbx::BK_HOLD : id == 3 ? lbx::BK_REST : (uint8_t)(lbx::BK_SLICE0 + id - 10);
                onChange();
            };
            addAndMakeVisible(what);
        } else if (L == lbx::L_BFX) {
            for (int f = 0; f < lbx::BFX_N; ++f) what.addItem(f ? lbx::bfxName(f) : "NONE", f + 1);
            what.setSelectedId(s.v + 1, dontSendNotification);
            what.onChange = [this] { st().v = (uint8_t)(what.getSelectedId() - 1); onChange(); repaint(); };
            addAndMakeVisible(what);
        } else {
            on.setButtonText("ON");
            on.setToggleState(s.v != 0, dontSendNotification);
            on.onClick = [this] { st().v = on.getToggleState() ? 1 : 0; onChange(); };
            addAndMakeVisible(on);
        }
        auto slider = [this](Slider& sl, const char* nm, double lo, double hi, double v, bool bip, std::function<void(int)> set) {
            sl.setSliderStyle(Slider::LinearHorizontal);
            sl.setTextBoxStyle(Slider::TextBoxRight, false, 52, 20);
            sl.setRange(lo, hi, 1);
            sl.setValue(v, dontSendNotification);
            sl.getProperties().set("bip", bip);
            sl.onValueChange = [this, &sl, set] { set((int)sl.getValue()); onChange(); };
            sl.setName(nm);
            addAndMakeVisible(sl);
        };
        if (L != lbx::L_BFX) {
            slider(vel, "VELOCITY", 1, 127, s.vel, false, [this](int v) { st().vel = (uint8_t)v; });
            slider(pitch, "PITCH", -24, 24, s.pitch, true, [this](int v) { st().pitch = (int8_t)v; });
            int ri = 0;
            for (int k = 0; k < 6; ++k) if (lbx::kRatchets[k] == s.rat) ri = k;
            slider(rat, "RATCHET", 0, 5, ri, false, [this](int v) { st().rat = lbx::kRatchets[jlimit(0, 5, v)]; });
            rat.textFromValueFunction = [](double v) { return "x" + String(lbx::kRatchets[jlimit(0, 5, (int)v)]); };
            rat.updateText();
            flag.setButtonText(L == lbx::L_HAT ? "OPEN HAT" : "REVERSED");
            flag.setToggleState((s.flags & (L == lbx::L_HAT ? lbx::SF_OPEN : lbx::SF_REV)) != 0, dontSendNotification);
            flag.onClick = [this] {
                uint8_t f = L == lbx::L_HAT ? lbx::SF_OPEN : lbx::SF_REV;
                st().flags = (uint8_t)(flag.getToggleState() ? st().flags | f : st().flags & ~f);
                onChange();
            };
            if (L != lbx::L_CLAP && L != lbx::L_SNARE && L != lbx::L_KICK) addAndMakeVisible(flag);
        }
        slider(chance, "CHANCE", 0, 100, s.chance, false, [this](int v) { st().chance = (uint8_t)v; });
        chance.textFromValueFunction = [](double v) { return String((int)v) + " %"; };
        chance.updateText();
        int rows = (what.isVisible() || L == lbx::L_BFX || L == lbx::L_BREAK ? 34 : 0) + (on.isVisible() || flag.isVisible() ? 32 : 0);
        int sliders = L == lbx::L_BFX ? 1 : 4;
        setSize(300, 32 + rows + sliders * 32 + 8 + (L == lbx::L_BFX ? 84 : 0));
    }
    // B.FX: where the slice reads over its 16th with the effect (bright) and without (faint)
    void paintFx(Graphics& g, Rectangle<float> a) {
        g.setColour(th::bg);
        g.fillRoundedRectangle(a, 4);
        a = a.reduced(8, 6);
        int f = st().v;
        auto read = [f](double t) -> double {   // t 0..1 through the step: where in the slice (0..1, 2 = twice as far)
            switch (f) {
            case lbx::BFX_REV: return 1 - t;
            case lbx::BFX_TAPE: return t - 0.5 * t * t;               // the speed down to a stop
            case lbx::BFX_OCTUP: return 2 * t;
            case lbx::BFX_OCTDN: return 0.5 * t;
            case lbx::BFX_CUT: return t < 0.25 ? t : -1;             // cut a quarter in
            case lbx::BFX_RISE: return (std::exp2(t) - 1) / std::log(2.0);   // up an octave over the step
            case lbx::BFX_DIVE: return (1 - std::exp2(-t)) / std::log(2.0);  // down an octave
            default: return t;
            }
        };
        g.setColour(th::line);
        g.drawLine(a.getX(), a.getBottom(), a.getRight(), a.getBottom() - a.getHeight() * 0.5f, 1);
        Path p;
        bool started = false;
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            double v = read(x / (double)a.getWidth());
            if (v < 0) { started = false; continue; }
            float y = a.getBottom() - a.getHeight() * 0.5f * (float)jlimit(0.0, 2.0, v);
            if (!started) { p.startNewSubPath(a.getX() + (float)x, y); started = true; } else p.lineTo(a.getX() + (float)x, y);
        }
        g.setColour(th::fx);
        g.strokePath(p, PathStrokeType(2));
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        g.drawText("WHERE THE SLICE READS OVER ITS 16TH", a.toNearestInt(), Justification::topLeft, false);
    }
    void paint(Graphics& g) override {
        g.fillAll(th::panel);
        g.setColour(th::lane(L));
        g.setFont(th::font(17, 2));
        g.drawText(title, 12, 6, getWidth() - 24, 22, Justification::centredLeft);
        g.setColour(th::dim);
        g.setFont(th::font(13, 1));
        for (auto* c : {&vel, &pitch, &rat, &chance})
            if (c->isVisible()) g.drawText(c->getName(), 12, c->getY(), 70, c->getHeight(), Justification::centredLeft);
        if (L == lbx::L_BFX) paintFx(g, Rectangle<float>(12.0f, (float)getHeight() - 86, (float)getWidth() - 24, 78));
    }
    void resized() override {
        int y = 32;
        if (what.isVisible()) { what.setBounds(12, y, getWidth() - 24, 26); y += 34; }
        if (on.isVisible()) { on.setBounds(12, y, 90, 24); if (flag.isVisible()) flag.setBounds(120, y, 140, 24); y += 32; }
        else if (flag.isVisible()) { flag.setBounds(12, y, 140, 24); y += 32; }
        for (auto* c : {&vel, &pitch, &rat, &chance})
            if (c->isVisible()) { c->setBounds(84, y, getWidth() - 96, 26); y += 32; }
    }
private:
    lbx::Step& st() { return proc.model[P].s[L][S]; }
    Processor& proc;
    int P, L, S;
    std::function<void()> onChange;
    String title;
    ComboBox what;
    ToggleButton on, flag;
    Slider vel, pitch, rat, chance;
};

std::unique_ptr<Component> makeStepEditor(Processor& p, int pattern, int lane, int step, std::function<void()> changed) {
    return std::make_unique<StepEditor>(p, pattern, lane, step, std::move(changed));
}

// ---- the pattern ----

Rectangle<float> SeqGrid::laneRect(int l) const {
    float y = (float)(l * laneH + (l >= lbx::L_KICK ? gap : 0));
    return {0, y, (float)getWidth(), (float)laneH - 3};
}
Rectangle<float> SeqGrid::cell(int lane, int col) const {
    float cw = (float)(getWidth() - labelW) / 32.0f, gp = (col % 4 == 3) ? 4.0f : 2.0f;
    auto r = laneRect(lane);
    return {labelW + (float)col * cw, r.getY(), cw - gp, r.getHeight()};
}
Rectangle<float> SeqGrid::lenBox(int lane) const {
    auto r = laneRect(lane);
    return {labelW - 58.0f, r.getY() + 2, 48.0f, r.getHeight() - 4};
}
int SeqGrid::laneAt(float y) const {
    for (int l = 0; l < lbx::L_N; ++l) {
        auto r = laneRect(l);
        if (y >= r.getY() - 1 && y < r.getY() + laneH) return l;
    }
    return -1;
}
bool SeqGrid::at(Point<float> p, int& lane, int& step) const {
    if (p.x < labelW) return false;
    lane = laneAt(p.y);
    int col = (int)((p.x - labelW) / ((float)(getWidth() - labelW) / 32.0f));
    if (lane < 0 || col < 0 || col >= 32) return false;
    step = (view + col) % proc.model[editing].len[lane];
    return true;
}

void SeqGrid::paint(Graphics& g) {
    const lbx::Pattern& P = proc.model[editing];
    bool playingThis = proc.engine.patternNow.load() == editing;
    int ps = playingThis ? proc.engine.patStep.load() : -1;
    const lbx::Break* b = proc.breakFor(editing);
    int ns = b ? b->slices() : 32;
    for (int l = 0; l < lbx::L_N; ++l) {
        auto lr = laneRect(l);
        Colour lc = th::lane(l);
        int len = P.len[l];
        // the name, the length, a sample's mark
        auto lab = lr.withWidth((float)labelW - 6);
        g.setColour(th::panel2);
        g.fillRoundedRectangle(lab, 3);
        g.setColour(lc);
        g.fillRect(lab.withWidth(4));
        g.setColour(lbx::breakLane(l) ? th::ink : lc);
        g.setFont(th::font(14, 2));
        g.drawText(LANE[l], lab.withTrimmedLeft(10), Justification::centredLeft, false);
        if (l == lbx::L_BREAK && (P.brkB || P.brkA)) {   // SPLIT: A + B; the pattern's own break: OWN
            g.setColour(th::accent);
            g.fillRoundedRectangle(lab.withTrimmedLeft(52).withWidth(30).reduced(0, 5), 3);
            g.setColour(th::bg);
            g.setFont(th::font(11, 2));
            g.drawText(P.brkB ? "A+B" : "OWN", lab.withTrimmedLeft(52).withWidth(30), Justification::centred, false);
        }
        if (l == lbx::L_KICK && P.kick) {   // the pattern plays a kick memory
            g.setColour(th::kick);
            g.fillRoundedRectangle(lab.withTrimmedLeft(44).withWidth(26).reduced(0, 5), 3);
            g.setColour(th::bg);
            g.setFont(th::font(11, 2));
            g.drawText("M" + String(P.kick), lab.withTrimmedLeft(44).withWidth(26), Justification::centred, false);
        }
        if (l >= lbx::L_KICK && proc.sampleAt(l - lbx::L_KICK)) {
            g.setColour(th::accent);
            g.setFont(th::font(10, 2));
            g.drawText("SMP", lab.withTrimmedLeft(62).withWidth(26), Justification::centredLeft, false);
        }
        auto lb = lenBox(l);
        g.setColour(th::bg);
        g.fillRoundedRectangle(lb, 3);
        g.setColour(len != 32 ? th::accent : th::dim);
        g.setFont(th::font(13, 2));
        g.drawText(String(len), lb, Justification::centred, false);
        g.setColour(th::line);
        g.setFont(th::font(10, 1));
        g.drawText(CharPointer_UTF8("\xe2\x97\x80"), lb.withWidth(12), Justification::centred, false);
        g.drawText(CharPointer_UTF8("\xe2\x96\xb6"), lb.withTrimmedLeft(36), Justification::centred, false);
        for (int col = 0; col < 32; ++col) {
            int idx = view + col, k = idx % len;
            bool ghost = idx >= len;   // past the lane's length: its steps again, as they will sound
            const lbx::Step& s = P.s[l][k];
            auto r = cell(l, col);
            float a = ghost ? 0.3f : 1.0f;
            Colour off = idx % 4 == 0 ? Colour(0xff1f1e1c) : th::panel2;
            g.setColour(off.withMultipliedAlpha(ghost ? 0.5f : 1.0f));
            g.fillRoundedRectangle(r, 3);
            g.setFont(th::font(11, 2));
            if (l == lbx::L_BREAK) {
                bool slice = s.v >= lbx::BK_SLICE0 && s.v < lbx::BK_HOLD;
                if (s.v == lbx::BK_LOOP) {
                    g.setColour(th::dim.withMultipliedAlpha(a));
                    g.drawText(String(k % ns + 1), r, Justification::centred, false);
                } else if (slice) {
                    g.setColour(th::accent.withAlpha(0.9f * a));
                    g.fillRoundedRectangle(r, 3);
                    g.setColour(th::bg);
                    g.drawText(String((s.v - lbx::BK_SLICE0) % ns + 1), r, Justification::centred, false);
                } else if (s.v == lbx::BK_HOLD) {
                    g.setColour(th::ink.withMultipliedAlpha(a));
                    g.fillRect(r.getX() + 2, r.getCentreY() - 1, r.getWidth() - 2, 2.0f);
                } else {
                    g.setColour(th::kick.withMultipliedAlpha(a));
                    auto c = r.reduced(r.getWidth() * 0.32f, r.getHeight() * 0.28f);
                    g.drawLine(Line<float>(c.getTopLeft(), c.getBottomRight()), 2);
                    g.drawLine(Line<float>(c.getTopRight(), c.getBottomLeft()), 2);
                }
            } else if (l == lbx::L_BFX) {
                if (s.v) {
                    g.setColour(lc.withAlpha(0.85f * a));
                    g.fillRoundedRectangle(r, 3);
                    g.setColour(th::bg);
                    g.drawText(lbx::bfxName(s.v), r, Justification::centred, false);
                }
            } else if (s.v) {
                g.setColour(lc.withAlpha((0.35f + 0.65f * (float)s.vel / 127.0f) * a));
                g.fillRoundedRectangle(r, 3);
                if (s.vel >= 120) { g.setColour(th::bg.withAlpha(a)); g.fillEllipse(r.getCentreX() - 2.5f, r.getY() + 3, 5, 5); }
                if (l == lbx::L_HAT && (s.flags & lbx::SF_OPEN)) {
                    g.setColour(th::bg);
                    g.drawRoundedRectangle(r.reduced(4, 4), 2, 2);
                }
            }
            // the step's settings: a ratchet, a chance, a pitch, reversed
            if (s.v && l != lbx::L_BFX) {
                g.setFont(th::font(10, 2));
                g.setColour(th::bg.withAlpha(a));
                bool lit = l != lbx::L_BREAK || (s.v >= lbx::BK_SLICE0 && s.v < lbx::BK_HOLD);
                if (!lit) g.setColour(th::ink.withAlpha(a));
                if (s.rat > 1) g.drawText("x" + String(s.rat), r.reduced(2, 0), Justification::bottomLeft, false);
                if (s.chance < 100) g.drawText("?", r.reduced(2, 0), Justification::topRight, false);
                if (s.pitch) g.drawText((s.pitch > 0 ? "+" : "") + String(s.pitch), r.reduced(2, 0), Justification::bottomRight, false);
                if (s.flags & lbx::SF_REV && l != lbx::L_HAT) g.drawText("R", r.reduced(2, 0), Justification::topLeft, false);
            } else if (l == lbx::L_BREAK && s.v == lbx::BK_LOOP && (s.rat > 1 || s.pitch || (s.flags & lbx::SF_REV))) {
                g.setFont(th::font(10, 2));
                g.setColour(th::ink);
                if (s.rat > 1) g.drawText("x" + String(s.rat), r.reduced(2, 0), Justification::bottomLeft, false);
            }
            if (ps >= 0 && ps % len == k && !ghost) { g.setColour(Colours::white.withAlpha(0.25f)); g.fillRoundedRectangle(r, 3); }
        }
    }
}

void SeqGrid::breakStep(int step, int d) {
    // LOOP, the slices, HOLD, REST, round
    const lbx::Break* b = proc.breakFor(editing);
    int ns = b ? b->slices() : 32, N = ns + 3;
    lbx::Step& s = pat().s[lbx::L_BREAK][step];
    int i = s.v == lbx::BK_LOOP ? 0 : s.v == lbx::BK_HOLD ? N - 2 : s.v == lbx::BK_REST ? N - 1 : 1 + (s.v - lbx::BK_SLICE0) % ns;
    i = ((i + d) % N + N) % N;
    s.v = (uint8_t)(i == 0 ? lbx::BK_LOOP : i == N - 2 ? lbx::BK_HOLD : i == N - 1 ? lbx::BK_REST : lbx::BK_SLICE0 + i - 1);
    changed();
}

void SeqGrid::editStep(int lane, int step) {
    auto ed = std::make_unique<StepEditor>(proc, editing, lane, step, [this] { changed(); });
    int col = ((step - view) % 32 + 32) % 32;
    auto area = getScreenBounds().getTopLeft() + cell(lane, col).getCentre().toInt();
    CallOutBox::launchAsynchronously(std::move(ed), Rectangle<int>(area.x - 2, area.y - 2, 4, 4), nullptr);
}

void SeqGrid::mouseDown(const MouseEvent& e) {
    if (auto* m = findParentComponentOfClass<Main>()) m->grabKeyboardFocus();   // (Ctrl / Cmd + Z there)
    int l = laneAt(e.position.y);
    if (l < 0) return;
    if (inLabel(e.position.x)) {
        auto lb = lenBox(l);
        if (lb.contains(e.position)) {   // the length: ◀ shorter, ▶ longer (with SHIFT: halved, doubled)
            int& dummy = dragStep; ignoreUnused(dummy);
            uint8_t& len = pat().len[l];
            bool left = e.position.x < lb.getCentreX();
            int nl = e.mods.isShiftDown() ? (left ? len / 2 : len * 2) : len + (left ? -1 : 1);
            len = (uint8_t)jlimit(1, lbx::kMaxSteps, nl);
            changed();
            return;
        }
        if (e.mods.isPopupMenu()) { if (laneMenu) laneMenu(l); return; }
        if (l >= lbx::L_KICK) proc.engine.audition.store(l - lbx::L_KICK);
        return;
    }
    int k;
    if (!at(e.position, l, k)) return;
    lbx::Step& s = pat().s[l][k];
    dragLane = l; dragStep = k; dragY = e.position.y;
    if (e.mods.isPopupMenu() || e.mods.isCommandDown()) { dragLane = -1; editStep(l, k); return; }
    if (l == lbx::L_BREAK) return;   // (dragged up and down)
    if (l == lbx::L_BFX) {           // a click: the next effect (SHIFT: the one before)
        s.v = (uint8_t)((s.v + (e.mods.isShiftDown() ? lbx::BFX_N - 1 : 1)) % lbx::BFX_N);
        dragLane = -1;
        changed();
        return;
    }
    if (e.mods.isShiftDown()) {      // SHIFT: an accent (the HAT: open)
        if (!s.v) s.v = 1;
        if (l == lbx::L_HAT) s.flags ^= lbx::SF_OPEN;
        else s.vel = s.vel >= 120 ? 100 : 127;
        dragLane = -1;
        changed();
        return;
    }
    paintVal = s.v ? 0 : 1;
    s.v = paintVal;
    changed();
}
void SeqGrid::mouseDrag(const MouseEvent& e) {
    if (dragLane < 0) return;
    if (dragLane == lbx::L_BREAK) {
        int d = (int)((dragY - e.position.y) / 8.0f);
        if (d) { breakStep(dragStep, d); dragY -= (float)d * 8.0f; }
        return;
    }
    int l, k;
    auto lr = laneRect(dragLane);
    if (at({e.position.x, lr.getCentreY()}, l, k) && k != dragStep) {
        pat().s[dragLane][k].v = paintVal;
        dragStep = k;
        changed();
    }
}
void SeqGrid::mouseUp(const MouseEvent&) { dragLane = -1; }
void SeqGrid::mouseDoubleClick(const MouseEvent& e) {
    int l, k;
    if (at(e.position, l, k) && l == lbx::L_BREAK) { pat().s[l][k].v = lbx::BK_LOOP; changed(); }
}
void SeqGrid::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    if (std::abs(w.deltaY) <= 0.0f) return;
    int d = w.deltaY > 0 ? 1 : -1, l = laneAt(e.position.y), k;
    if (l >= 0 && inLabel(e.position.x) && lenBox(l).contains(e.position)) {
        pat().len[l] = (uint8_t)jlimit(1, lbx::kMaxSteps, pat().len[l] + d);
        changed();
    } else if (at(e.position, l, k) && l == lbx::L_BREAK) breakStep(k, d);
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
    g.setFont(th::font((float)small, 2));
    g.drawText(name, getLocalBounds(), Justification::centred, false);
    if (latched && latched()) {   // a small triangle: the key latches
        Path t;
        t.addTriangle(r.getRight() - 9, r.getY() + 2, r.getRight() - 2, r.getY() + 2, r.getRight() - 2, r.getY() + 9);
        g.setColour(on ? th::bg : col);
        g.fillPath(t);
    }
}
void Pad::mouseDown(const MouseEvent& e) {
    if (e.mods.isPopupMenu()) { if (menu) menu(); return; }
    if (toggle) { if (changed) changed(!(lit && lit())); }
    else { down = true; if (changed) changed(true); }
    repaint();
}
void Pad::mouseUp(const MouseEvent&) {
    if (!toggle && down) { down = false; if (changed) changed(false); }
    repaint();
}

// ---- a chip ----

void Chip::paint(Graphics& g) {
    bool on = lit && lit(), over = isMouseOver();
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(on ? col : th::panel2);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    g.setColour(on ? col : over ? th::ink : th::line);
    g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.3f);
    g.setColour(on ? th::bg : th::ink);
    g.setFont(th::font(14, 2));
    g.drawText(text, getLocalBounds(), Justification::centred, false);
}

Chip* Main::chip(const String& id, const String& text, Colour c) {
    auto* ch = chips.add(new Chip());
    ch->text = text; ch->col = c;
    String pid = id == "filter2" ? String("filter") : id;
    ch->onClick = [this, pid] { openPanel(pid); };
    ch->lit = [this, pid] { return panelOpen(pid); };
    addAndMakeVisible(ch);
    return ch;
}

void Main::openPanel(const String& id) {
    if (auto it = floats.find(id); it != floats.end()) { floats.erase(it); repaint(); return; }   // open: closed
    String title;
    Colour col;
    auto body = makePanel(proc, id, title, col);
    if (!body) return;
    auto fp = std::make_unique<FloatPanel>(title, col, std::move(body));
    fp->onClose = [this, id] { MessageManager::callAsync([this, id] { floats.erase(id); repaint(); }); };
    // centred over the window, each a little lower than the one before
    int n = (int)floats.size();
    fp->setTopLeftPosition(jmax(0, (getWidth() - fp->getWidth()) / 2 + n * 24), jmax(0, jmin(getHeight() - fp->getHeight(), 120 + n * 24)));
    if (id == "kick") fp->setTopLeftPosition((getWidth() - fp->getWidth()) / 2, jmax(0, (getHeight() - fp->getHeight()) / 2));
    addAndMakeVisible(*fp);
    fp->toFront(true);
    floats[id] = std::move(fp);
    repaint();
}

// ---- the pattern as a MIDI clip ----

void MidiChip::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(th::panel2);
    g.fillRoundedRectangle(r, 4);
    g.setColour(isMouseOver() ? th::accent : th::line);
    g.drawRoundedRectangle(r, 4, 1.2f);
    g.setColour(th::ink);
    g.setFont(th::font(14, 2));
    g.drawText("MIDI", getLocalBounds().withTrimmedBottom(10), Justification::centred, false);
    g.setColour(th::dim);
    g.setFont(th::font(10, 1));
    g.drawText(String(bars) + " BARS", getLocalBounds().withTrimmedTop(15), Justification::centred, false);
}
void MidiChip::mouseDrag(const MouseEvent& e) {
    if (dragged || e.getDistanceFromDragStart() < 5) return;
    dragged = true;
    File f = proc.exportMidi(pattern ? pattern() : 0, bars);
    if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this);
}
void MidiChip::mouseUp(const MouseEvent&) {
    if (dragged) return;
    PopupMenu m;
    m.addSectionHeader("DRAG ME INTO THE DAW: THE PATTERN AS A CLIP");
    for (int b : {1, 2, 4, 8}) m.addItem(b, String(b) + (b > 1 ? " BARS" : " BAR"), true, bars == b);
    m.addSeparator();
    m.addItem(100, "SAVE THE .MID AS...");
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [this](int r) {
        if (r >= 1 && r <= 8) { bars = r; repaint(); }
        if (r == 100) {
            File f = proc.exportMidi(pattern ? pattern() : 0, bars);
            chooser = std::make_unique<FileChooser>("SAVE THE PATTERN", File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(f.getFileName()), "*.mid");
            chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [f](const FileChooser& fc) {
                if (fc.getResult() != File()) f.copyFileTo(fc.getResult().withFileExtension("mid"));
            });
        }
    });
}

// ---- the window ----

Main::Main(Processor& p) : proc(p), brk(p), grid(p), midiChip(p) {
    setLookAndFeel(&look);
    face = ImageCache::getFromMemory(BinaryData::loaflord_face_png, BinaryData::loaflord_face_pngSize);
    addAndMakeVisible(brk);
    addAndMakeVisible(grid);
    grid.editing = proc.engine.patternNow.load();
    proc.uiPattern.store(grid.editing);
    grid.laneMenu = [this](int l) { laneMenu(l); };

    // the break: which, its bars, its tempo, IMPORT
    brkSel.label = "BREAK";
    // the edited pattern's break: its own when it has one (then the selector changes that), else the main one
    brkSel.text = [this] {
        auto* b = proc.breakShown();
        bool own = proc.model[grid.editing].brkA != 0;
        return b ? String(b->name) + (own ? "  (P" + String(grid.editing + 1) + ")" : String()) : String("NO BREAK");
    };
    brkSel.step = [this](int d, bool) {
        int n = proc.breakCount();
        if (!n) return;
        auto& P = proc.model[grid.editing];
        if (P.brkA) { P.brkA = (uint8_t)(((P.brkA - 1 + d) % n + n) % n + 1); proc.commit(grid.editing); grid.repaint(); }
        else proc.selectBreak(((proc.breakIndex() + d) % n + n) % n);
    };
    addAndMakeVisible(brkSel);
    barsSel.label = "BARS"; barsSel.labelW = 34;
    barsSel.text = [this] { auto* b = proc.breakShown(); return b ? String(b->bars) : String(); };
    barsSel.step = [this](int d, bool) {
        auto* b = proc.breakShown();
        if (!b) return;
        static const int B[] = {1, 2, 4, 8};
        int i = 0;
        for (int k = 0; k < 4; ++k) if (B[k] == b->bars) i = k;
        int nb = B[jlimit(0, 3, i + d)];
        if (nb != b->bars) proc.setBreakTiming(nb, b->bpm * (float)nb / (float)b->bars);   // the same audio: its tempo follows
    };
    addAndMakeVisible(barsSel);
    bpmSel.label = "BPM"; bpmSel.labelW = 30;
    bpmSel.text = [this] { auto* b = proc.breakShown(); return b ? String(b->bpm, 1) : String(); };
    bpmSel.step = [this](int d, bool shift) {
        auto* b = proc.breakShown();
        if (b) proc.setBreakTiming(b->bars, b->bpm + (float)d * (shift ? 0.1f : 1.0f));
    };
    addAndMakeVisible(bpmSel);
    timeSel.label = "TIME"; timeSel.labelW = 34;   // BREAK TIME: the break at half the tempo (HALF), or its lane at it (HALF FAST)
    timeSel.text = [this] { static const char* N[4] = {"NORMAL", "HALF", "HALF FAST", "DOUBLE"}; return String(N[jlimit(0, 3, (int)proc.params.getRawParameterValue("b_time")->load())]); };
    timeSel.step = [this](int d, bool) {
        auto* q = dynamic_cast<RangedAudioParameter*>(proc.params.getParameter("b_time"));
        int v = ((int)proc.params.getRawParameterValue("b_time")->load() + d + 4) % 4;
        q->setValueNotifyingHost(q->convertTo0to1((float)v));
    };
    addAndMakeVisible(timeSel);
    import.onClick = [this] {
        chooseFile([this](const File& f) {
            String err = proc.importBreak(f);
            say(err.isEmpty() ? "BREAK IMPORTED: " + f.getFileName() : err);
        });
    };
    addAndMakeVisible(import);
    keep.name = "KEEP PITCH"; keep.toggle = true; keep.col = th::accent;
    keep.lit = [this] { return proc.params.getRawParameterValue("b_keep")->load() > 0.5f; };
    keep.changed = [this](bool on) { proc.params.getParameter("b_keep")->setValueNotifyingHost(on ? 1.0f : 0.0f); };
    addAndMakeVisible(keep);

    // the kick
    kickSel.label = "PRESET";
    kickSel.text = [this] { int n; return String(lbx::kickPresets(n)[kickPreset].name); };
    kickSel.step = [this](int d, bool) {
        int n; lbx::kickPresets(n);
        kickPreset = ((kickPreset + d) % n + n) % n;
        proc.applyKickPreset(kickPreset);
    };
    addAndMakeVisible(kickSel);
    typeSel.label = "DISTO";
    // the six types, then the WAVETABLE's four tables (in TYPE's place)
    typeSel.text = [this] {
        static const char* T[] = {"CLIP", "TANH", "FOLD", "RECT", "TUBE", "CRUSH"};
        int wt = (int)proc.params.getRawParameterValue("k_wtab")->load();
        if (wt > 0) return String("WT ") + lbx::wtTableName(wt - 1);
        return String(T[jlimit(0, 5, (int)proc.params.getRawParameterValue("k_type")->load())]);
    };
    typeSel.step = [this](int d, bool) {
        auto put = [this](const char* id, float x) {
            auto* q = proc.params.getParameter(id);
            q->setValueNotifyingHost(dynamic_cast<RangedAudioParameter*>(q)->convertTo0to1(x));
        };
        int wt = (int)proc.params.getRawParameterValue("k_wtab")->load();
        int at = wt > 0 ? 5 + wt : (int)proc.params.getRawParameterValue("k_type")->load();
        int i = (at + d + 10) % 10;
        if (i < 6) { put("k_type", (float)i); put("k_wtab", 0.0f); }
        else put("k_wtab", (float)(i - 5));
    };
    addAndMakeVisible(typeSel);

    struct K { const char* id; const char* name; bool bip; };
    const K kick[] = {{"k_tune", "TUNE", false}, {"k_drop", "DROP", false}, {"k_dropms", "DROP TIME", false},
                      {"k_decay", "DECAY", false}, {"k_click", "CLICK", false}, {"k_punch", "PUNCH", false},
                      {"k_drive", "DRIVE", false}, {"k_disto", "DISTO", false}, {"k_tone", "TONE", false},
                      {"k_level", "LEVEL", false}};
    for (auto& k : kick) addAndMakeVisible(kickKnobs.add(new Knob(p, k.id, k.name, th::kick, k.bip)));
    kickMini = std::make_unique<KickPreview>(p, true);
    addAndMakeVisible(*kickMini);
    chip("kick", "EDIT KICK", th::kick);
    chip("preeq", "PRE EQ", th::kick);
    chip("disto", "DISTO", th::kick);
    chip("sub", "SUB", th::hat);
    chip("kickeq", "KICK EQ", th::kick);
    chip("duck", "DUCK", th::accent);
    chip("cross", "CROSS", th::kick);
    chip("filter", "FILTER", th::accent);
    chip("filter2", "CURVE", th::accent);
    chip("master", "MASTER", th::accent);
    chip("brkmix", "BREAK MIX", th::snare);
    chip("chaos", "CHAOS", th::snare);
    chip("sculpt", "SCULPT", th::kick);
    chip("fx", "FX", th::fx);
    chip("build", "BUILD", th::kick);
    chip("keys", "SEE THEM", th::snare);   // (16: the KEYS window, under the BLACK KEYS label)
    {   // FM-1: the machine as VST-X's controller (its CONTROLLER mode); lit while it answers
        auto* c = chips.add(new Chip());
        c->text = "FM-1"; c->col = th::hat;
        c->onClick = [this] {
            auto* q = proc.params.getParameter("fm1");
            bool on = q->getValue() < 0.5f;
            q->setValueNotifyingHost(on ? 1.0f : 0.0f);
            say(on ? "FM-1: ROUTE ITS MIDI TO VST-X AND VST-X'S MIDI OUT TO IT, CHANNEL 16" : "FM-1: ITSELF AGAIN");
        };
        c->lit = [this] { return proc.params.getRawParameterValue("fm1")->load() > 0.5f; };
        addAndMakeVisible(c);
    }
    const char* dn[3] = {"s", "h", "c"};
    const char* dk[4] = {"_level", "_tune", "_decay", "_tone"};
    const char* dl[4] = {"LEVEL", "TUNE", "DECAY", "TONE"};
    const Colour dc[3] = {th::snare, th::hat, th::clap};
    for (int d = 0; d < 3; ++d)
        for (int q = 0; q < 4; ++q)
            addAndMakeVisible(drumKnobs.add(new Knob(p, (String(dn[d]) + dk[q]).toRawUTF8(), dl[q], dc[d], q == 1)));
    const K mix[] = {{"b_level", "BREAK", false}, {"b_pitch", "PITCH", true}, {"duck", "DUCK", false}, {"swing", "SWING", false},
                     {"m_kick", "KICK", false}, {"m_drums", "DRUMS", false}, {"master", "MASTER", false}, {"d_filter", "DRUM FLT", true}};
    for (auto& k : mix) addAndMakeVisible(mixKnobs.add(new Knob(p, k.id, k.name, th::accent, k.bip)));

    // the black keys: each a function (right click), held or latched; MIDI notes 16-27 play them too
    for (int i = 0; i < Processor::kPads; ++i) {
        auto* pd = pads.add(new Pad());
        pd->small = 15;
        pd->changed = [this, i](bool on) { proc.padSet(i, on); };
        pd->lit = [this, i] {
            int f = proc.padFn[i].load();
            if (f == lbx::PF_BLD) return proc.engine.buildNow.load() > 0;   // lit from armed to the drop
            if (f == lbx::PF_SHR) return proc.engine.shredNow.load() || proc.padIsOn(i);
            return f != lbx::PF_NONE && (proc.padIsOn(i) || (proc.engine.liveNow.load() & lbx::pfBit(f)) != 0);
        };
        pd->latched = [this, i] { return proc.padLatch[i]; };
        pd->menu = [this, i] { padMenu(i); };
        addAndMakeVisible(pd);
    }
    padLook();

    filter.setSliderStyle(Slider::LinearHorizontal);
    filter.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    filter.getProperties().set("dj", true);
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
    pickSel.label = "PICK"; pickSel.labelW = 30;
    pickSel.text = [this] { return String(lbx::pickName(proc.model[grid.editing].pick)); };
    pickSel.step = [this](int d, bool) {
        auto& pk = proc.model[grid.editing].pick;
        pk = (uint8_t)((pk + d + lbx::PK_N) % lbx::PK_N);
        proc.commit(grid.editing);
    };
    addAndMakeVisible(pickSel);
    patName.setEditable(false, true);
    patName.setFont(th::font(17, 2));
    patName.getProperties().set("own", true);
    patName.setJustificationType(Justification::centredLeft);
    patName.setColour(Label::backgroundColourId, th::panel2);
    patName.onTextChange = [this] {
        auto& p2 = proc.model[grid.editing];
        String t = patName.getText().toUpperCase().substring(0, 15);
        std::memset(p2.name, 0, sizeof p2.name);
        t.copyToUTF8(p2.name, sizeof p2.name - 1);
        proc.commit(grid.editing);
    };
    patName.setTooltip("DOUBLE CLICK: RENAME");
    patName.setText(proc.model[grid.editing].name, dontSendNotification);
    addAndMakeVisible(patName);
    view.onClick = [this] { grid.view = grid.view ? 0 : 32; grid.repaint(); };
    clear.onClick = [this] {
        auto& p2 = proc.model[grid.editing];
        char nm[16]; std::memcpy(nm, p2.name, 16);
        p2.clear();
        std::memcpy(p2.name, nm, 16);
        proc.commit(grid.editing);
        grid.repaint();
    };
    copy.onClick = [this] { clip = proc.model[grid.editing]; clipFull = true; say("PATTERN COPIED"); };
    paste.onClick = [this] {
        if (!clipFull) return;
        auto& p2 = proc.model[grid.editing];
        char nm[16]; std::memcpy(nm, p2.name, 16);
        p2 = clip;
        std::memcpy(p2.name, nm, 16);
        proc.commit(grid.editing);
        grid.repaint();
    };
    for (auto* b : {&clear, &copy, &paste, &view}) addAndMakeVisible(b);
    undoB.onClick = [this] { undoRedo(false); };
    redoB.onClick = [this] { undoRedo(true); };
    undoB.setTooltip("UNDO (CTRL / CMD + Z)");
    redoB.setTooltip("REDO (CTRL / CMD + SHIFT + Z)");
    for (auto* b : {&undoB, &redoB}) addAndMakeVisible(b);
    setWantsKeyboardFocus(true);
    midiChip.pattern = [this] { return grid.editing; };
    addAndMakeVisible(midiChip);

    // the DAW: OFF, CLIP GATE (heard while a clip sends notes), MIDI ONLY (the notes play, the pattern is quiet)
    dawSel.label = "DAW"; dawSel.labelW = 30;
    dawSel.text = [this] {
        static const char* N[3] = {"OFF", "CLIP GATE", "MIDI ONLY"};
        int m = jlimit(0, 2, (int)proc.params.getRawParameterValue("daw")->load());
        if (m == 1 && proc.hostPlaying.load()) return String(proc.dawHeard.load() ? "CLIP: HEARD" : "CLIP: WAITING");
        return String(N[m]);
    };
    dawSel.step = [this](int d, bool) {
        auto* q = proc.params.getParameter("daw");
        int i = ((int)proc.params.getRawParameterValue("daw")->load() + d + 4) % 4;
        q->setValueNotifyingHost(dynamic_cast<RangedAudioParameter*>(q)->convertTo0to1((float)i));
    };
    addAndMakeVisible(dawSel);
    presets.onClick = [this] { presetMenu(); };
    addAndMakeVisible(presets);

    startTimerHz(30);
}
Main::~Main() { setLookAndFeel(nullptr); }

void Main::chooseFile(std::function<void(const File&)> then) {
    chooser = std::make_unique<FileChooser>("LOAF BREAKER X", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                         [then](const FileChooser& fc) { if (fc.getResult().existsAsFile()) then(fc.getResult()); });
}

void Main::presetMenu() {
    PopupMenu m;
    m.addItem(1, "SAVE AS...");
    m.addSeparator();
    Array<File> files = Processor::presetFolder().findChildFiles(File::findFiles, true, "*.lbxpreset");
    files.sort();
    int id = 100;
    for (auto& f : files) m.addItem(id++, f.getFileNameWithoutExtension());
    if (files.isEmpty()) m.addItem(0, "NO PRESET YET (Documents / LOAF BREAKER X / Presets)", false);
    m.addSeparator();
    m.addItem(2, "SHOW THE FOLDER");
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&presets), [this, files](int r) {
        if (r == 1) {
            chooser = std::make_unique<FileChooser>("SAVE A PRESET", Processor::presetFolder().getChildFile("MY PRESET.lbxpreset"), "*.lbxpreset");
            chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this](const FileChooser& fc) {
                File f = fc.getResult();
                if (f == File()) return;
                f = f.withFileExtension("lbxpreset");
                say(proc.savePreset(f) ? "PRESET SAVED: " + f.getFileNameWithoutExtension() : String("COULD NOT SAVE THE PRESET"));
            });
        } else if (r == 2) Processor::presetFolder().revealToUser();
        else if (r >= 100 && r - 100 < files.size()) {
            File f = files[r - 100];
            say(proc.loadPreset(f) ? "PRESET: " + f.getFileNameWithoutExtension() : String("COULD NOT READ THE PRESET"));
            editPattern(proc.engine.nextPattern.load() >= 0 ? proc.engine.nextPattern.load() : proc.engine.patternNow.load());
        }
    });
}

static Colour padCol(int f) {
    switch (f) {
        case lbx::PF_R8: case lbx::PF_R16: case lbx::PF_R32: return th::accent;
        case lbx::PF_KIL: case lbx::PF_X2: case lbx::PF_X4: case lbx::PF_TRI: case lbx::PF_BLD: return th::kick;
        case lbx::PF_SHR: return th::snare;
        case lbx::PF_BMX: case lbx::PF_CHS: return th::snare;
        case lbx::PF_RISE: case lbx::PF_DIVE: case lbx::PF_RADIO: case lbx::PF_JET: case lbx::PF_PAN: case lbx::PF_BOOM:
        case lbx::PF_CRUSH: case lbx::PF_LOFI: case lbx::PF_DIST: case lbx::PF_RING: case lbx::PF_CHOP: case lbx::PF_PUMP: return th::fx;
        case lbx::PF_NONE: return th::dim;
        default: return th::hat;
    }
}

void Main::padLook() {
    for (int i = 0; i < pads.size(); ++i) {
        int f = proc.padFn[i].load();
        pads[i]->name = lbx::padShort(f);
        pads[i]->col = padCol(f);
        pads[i]->repaint();
    }
}

void Main::padMenu(int i) {
    PopupMenu m;
    int fn = proc.padFn[i].load();
    m.addSectionHeader("KEY " + String(i + 1) + " (MIDI NOTE " + String(16 + i) + ")");
    auto group = [&](const char* name, std::initializer_list<int> fs) {
        m.addSectionHeader(name);
        for (int f : fs) m.addItem(1 + f, String(lbx::padShort(f)) + "   " + lbx::padLong(f), true, f == fn);
    };
    group("ROLLS", {lbx::PF_R8, lbx::PF_R16, lbx::PF_R32});
    group("THE BREAK", {lbx::PF_REV, lbx::PF_HLF, lbx::PF_FRZ, lbx::PF_GAT, lbx::PF_VNL, lbx::PF_DUB, lbx::PF_RND, lbx::PF_CHS, lbx::PF_KBR, lbx::PF_BMX});
    group("THE ARP'S EFFECTS (ON THE BREAK)", {lbx::PF_RISE, lbx::PF_DIVE, lbx::PF_RADIO, lbx::PF_JET, lbx::PF_PAN, lbx::PF_BOOM,
                                               lbx::PF_CRUSH, lbx::PF_LOFI, lbx::PF_DIST, lbx::PF_RING, lbx::PF_CHOP, lbx::PF_PUMP});
    group("THE KICK", {lbx::PF_KIL, lbx::PF_X2, lbx::PF_X4, lbx::PF_TRI});
    group("THE TRACK", {lbx::PF_BLD, lbx::PF_SHR});
    m.addSeparator();
    m.addItem(1 + lbx::PF_NONE, "NOTHING", true, fn == lbx::PF_NONE);
    m.addItem(1000, "LATCH (a press on, a press off)", true, proc.padLatch[i]);
    // the function's own settings (the FM-1's held key's knobs), for every key that has it
    auto choice = [&](const char* title, const char* id, int base, std::initializer_list<const char*> names) {
        PopupMenu sm;
        int cur = (int)proc.params.getRawParameterValue(id)->load(), k = 0;
        for (auto* nm : names) { sm.addItem(base + k, nm, true, cur == k); ++k; }
        m.addSubMenu(title, sm);
    };
    if (fn == lbx::PF_R8 || fn == lbx::PF_R16 || fn == lbx::PF_R32) choice("THE ROLLS START", "r_start", 1100, {"ON THE NEXT 16TH", "AT ONCE", "ON THE NEXT 8TH", "ON THE NEXT BEAT"});
    if (fn == lbx::PF_KBR) choice("KILL BREAK", "kbr_mode", 1200, {"CUT", "FADE (A QUARTER BAR)"});
    if (fn == lbx::PF_KIL) {
        choice("IT MUTES", "kil_what", 1500, {"THE KICKS", "THE DRUMS (SNARE, HAT, CLAP)", "ALL (KICKS AND DRUMS)"});
        choice("LINK TO AN FX SLOT", "kil_link", 1300, {"OFF", "FX 1", "FX 2", "FX 3", "FX 4"});
        choice("THE LINKED SLOT", "kil_lmode", 1400, {"OFF WHILE THE KICKS ARE KILLED", "ON ONLY WHILE THEY ARE"});
    }
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(pads[i]), [this, i](int r) {
        auto setP = [this](const char* id, int v) { if (auto* q = proc.params.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1((float)v)); };
        if (r >= 1100 && r < 1600) {
            static const char* IDS[5] = {"r_start", "kbr_mode", "kil_link", "kil_lmode", "kil_what"};
            setP(IDS[r / 100 - 11], r % 100);
            return;
        }
        if (r == 1000) proc.setPadLatch(i, !proc.padLatch[i]);
        else if (r >= 1 && r <= lbx::PF_N) { proc.setPadFn(i, r - 1); say("KEY " + String(i + 1) + ": " + lbx::padLong(r - 1)); }
        else return;
        pads[i]->repaint();
    });
}

void Main::undoRedo(bool redo) {
    int i = redo ? proc.redo() : proc.undo();
    if (i < 0) { say(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO"); return; }
    editPattern(i);
    say(String(redo ? "REDO" : "UNDO") + ": PATTERN " + String(i + 1));
}
bool Main::keyPressed(const KeyPress& k) {
    bool cmd = k.getModifiers().isCommandDown();
    if (cmd && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { undoRedo(k.getModifiers().isShiftDown()); return true; }
    if (cmd && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { undoRedo(true); return true; }
    return false;
}

void Main::laneMenu(int l) {
    PopupMenu m, len;
    bool drum = l >= lbx::L_KICK;
    if (drum) {
        int d = l - lbx::L_KICK;
        m.addSectionHeader(LANE[l]);
        m.addItem(1, "LOAD A SAMPLE...");
        m.addItem(2, "THE SYNTHESIS (no sample)", true, proc.sampleAt(d) == nullptr);
        if (auto* s = proc.sampleAt(d)) m.addItem(0, "SAMPLE: " + String(s->name), false);
        m.addSeparator();
    }
    if (l != lbx::L_BREAK && l != lbx::L_BFX) {
        m.addItem(10, "FILL: EVERY STEP");
        m.addItem(11, "FILL: EVERY 2");
        m.addItem(12, "FILL: EVERY 4");
    }
    m.addItem(13, "SHIFT LEFT");
    m.addItem(14, "SHIFT RIGHT");
    m.addItem(15, "CLEAR THE LANE");
    for (int n : {1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32, 48, 64}) len.addItem(100 + n, String(n) + " STEPS", true, proc.model[grid.editing].len[l] == n);
    m.addSubMenu("LENGTH", len);
    if (l == lbx::L_BREAK) {   // the pattern's own break; SPLIT: the lane's even bars (2, 4) from another break
        PopupMenu ob;
        int own = proc.model[grid.editing].brkA;
        ob.addItem(500, "THE BREAK SELECTOR'S", true, own == 0);
        for (int k = 0; k < proc.breakCount() && k < 128; ++k) ob.addItem(501 + k, String(proc.breakAt(k)->name), true, own == k + 1);
        m.addSeparator();
        m.addSubMenu("THIS PATTERN'S BREAK", ob);
        PopupMenu sb;
        int cur = proc.model[grid.editing].brkB;
        sb.addItem(400, "NONE: THIS BREAK ALL ALONG", true, cur == 0);
        for (int k = 0; k < proc.breakCount() && k < 128; ++k) sb.addItem(401 + k, String(proc.breakAt(k)->name), true, cur == k + 1);
        m.addSeparator();
        m.addSubMenu("SPLIT: BARS 2 AND 4 FROM", sb);
    }
    if (l == lbx::L_KICK) {   // the pattern's kick: the knobs, or a memory (M1-M8, stored from the KICK editor)
        PopupMenu km, st;
        int cur = proc.model[grid.editing].kick;
        km.addItem(200, "THE KICK KNOBS", true, cur == 0);
        for (int i = 0; i < lbx::kKickMems; ++i) km.addItem(201 + i, "M" + String(i + 1) + (proc.kmemSet[i] ? "" : "  (EMPTY)"), proc.kmemSet[i], cur == i + 1);
        for (int i = 0; i < lbx::kKickMems; ++i) st.addItem(300 + i, "M" + String(i + 1) + (proc.kmemSet[i] ? "  (REPLACE)" : ""));
        m.addSeparator();
        m.addSubMenu("THIS PATTERN'S KICK", km);
        m.addSubMenu("STORE THE KNOBS IN", st);
    }
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&grid), [this, l](int r) {
        auto& P = proc.model[grid.editing];
        int len2 = P.len[l];
        if (r >= 300 && r < 300 + lbx::kKickMems) { proc.storeKickMem(r - 300); say("THE KICK KNOBS STORED IN M" + String(r - 299)); grid.repaint(); return; }
        if (r >= 500 && r < 500 + 129) {
            P.brkA = (uint8_t)(r - 500);
            proc.commit(grid.editing);
            say(P.brkA ? "PATTERN " + String(grid.editing + 1) + "'S BREAK: " + String(proc.breakAt(P.brkA - 1)->name) : String("THE BREAK SELECTOR'S"));
            grid.repaint(); repaint();
            return;
        }
        if (r >= 400 && r < 400 + 129) {
            P.brkB = (uint8_t)(r - 400);
            proc.commit(grid.editing);
            say(P.brkB ? "SPLIT: BARS 2 AND 4 FROM " + String(proc.breakAt(P.brkB - 1)->name) : String("SPLIT OFF"));
            grid.repaint();
            return;
        }
        if (r >= 200 && r <= 200 + lbx::kKickMems) {
            P.kick = (uint8_t)(r - 200);
            proc.commit(grid.editing);
            say(String("PATTERN ") + String(grid.editing + 1) + ": " + (P.kick ? "KICK M" + String(P.kick) : String("THE KICK KNOBS")));
            grid.repaint();
            return;
        }
        if (r == 1) chooseFile([this, l](const File& f) {
            String err = proc.importSample(l - lbx::L_KICK, f);
            say(err.isEmpty() ? String(LANE[l]) + ": " + f.getFileName() : err);
            grid.repaint();
        });
        else if (r == 2) proc.clearSample(l - lbx::L_KICK);
        else if (r >= 10 && r <= 12) {
            int every = r == 10 ? 1 : r == 11 ? 2 : 4;
            for (int k = 0; k < len2; ++k) P.s[l][k].v = k % every == 0 ? 1 : 0;
        } else if (r == 13 || r == 14) {
            lbx::Step t[lbx::kMaxSteps];
            for (int k = 0; k < len2; ++k) t[k] = P.s[l][k];
            for (int k = 0; k < len2; ++k) P.s[l][k] = t[(k + (r == 13 ? 1 : len2 - 1)) % len2];
        } else if (r == 15) for (auto& s : P.s[l]) s = lbx::Step();
        else if (r > 100) P.len[l] = (uint8_t)(r - 100);
        else return;
        proc.commit(grid.editing);
        grid.repaint();
    });
}

void Main::resized() {
    const int X = 16, R = Editor::W - 16;
    // the header
    presets.setBounds(636, 14, 96, 38);
    chips[16]->setBounds(556, 18, 72, 30);   // FM-1
    play.setBounds(740, 14, 84, 38);
    tempo.setBounds(832, 12, 104, 42);
    dawSel.setBounds(944, 14, 160, 38);
    loudBox = {1110, 10, 92, 46};
    meter = {R - 56, 12, 56, 42};
    // the break
    brkSel.setBounds(X, 68, 250, 30);
    barsSel.setBounds(X + 256, 68, 96, 30);
    bpmSel.setBounds(X + 358, 68, 128, 30);
    timeSel.setBounds(X + 492, 68, 136, 30);
    import.setBounds(X + 634, 68, 76, 30);
    keep.setBounds(X + 716, 68, 106, 30);
    chips[10]->setBounds(X + 830, 69, 96, 28);    // BREAK MIX
    chips[11]->setBounds(X + 932, 69, 72, 28);    // CHAOS
    chips[14]->setBounds(X + 1010, 69, 72, 28);   // BUILD
    chips[13]->setBounds(X + 1088, 69, 50, 28);   // FX
    brk.setBounds(X, 104, R - X, 140);
    // the pattern
    for (int i = 0; i < lbx::kPatterns; ++i) tabs[i] = {X + 80 + i * 36, 252, 33, 28};
    const int pb = X + 80 + 16 * 36;
    patName.setBounds(pb + 4, 252, 90, 28);
    pickSel.setBounds(pb + 98, 252, 118, 28);
    midiChip.setBounds(pb + 220, 252, 46, 28);
    undoB.setBounds(pb + 270, 252, 28, 28);
    redoB.setBounds(pb + 300, 252, 28, 28);
    view.setBounds(pb + 332, 252, R - 3 * 66 + 4 - (pb + 332) - 4, 28);
    clear.setBounds(R - 3 * 66 + 4, 252, 62, 28);
    copy.setBounds(R - 2 * 66 + 4, 252, 62, 28);
    paste.setBounds(R - 66 + 4, 252, 62, 28);
    grid.setBounds(X, 288, R - X, lbx::L_N * SeqGrid::laneH + SeqGrid::gap);
    // the live row
    int py = 288 + lbx::L_N * SeqGrid::laneH + SeqGrid::gap + 8, px = X + SeqGrid::labelW;
    for (int i = 0; i < pads.size(); ++i) pads[i]->setBounds(px + i * 62, py, 58, 40);
    chips[15]->setBounds(16, py + 19, 100, 21);   // SEE THEM: the KEYS window
    int fx0 = px + pads.size() * 62 + 90;
    filter.setBounds(fx0, py, R - fx0 - 76, 40);
    chips[8]->setBounds(R - 68, py + 6, 68, 28);
    // the panels
    const int top = 566, kw = 640;
    kickName = {X, top, 70, 40};
    kickSel.setBounds(X + 70, top + 6, 230, 28);
    typeSel.setBounds(X + 308, top + 6, 150, 28);
    chips[12]->setBounds(X + kw - 176, top + 6, 80, 28);   // SCULPT
    chips[0]->setBounds(X + kw - 92, top + 6, 84, 28);     // EDIT KICK
    for (int i = 0; i < 9; ++i) kickKnobs[i]->setBounds(X + 8 + i * 69, top + 40, 66, 96);
    kickMini->setBounds(X + 10, top + 146, 400, 94);
    kickKnobs[9]->setBounds(X + 416, top + 144, 66, 96);   // LEVEL
    for (int i = 0; i < 4; ++i) chips[1 + i]->setBounds(X + 490 + (i % 2) * 72, top + 154 + (i / 2) * 40, 68, 32);
    int dx = X + kw + 12;
    for (int d = 0; d < 3; ++d) {
        drumName[d] = {dx + 6, top + 44 + d * 70, 70, 58};
        for (int q = 0; q < 4; ++q) drumKnobs[d * 4 + q]->setBounds(dx + 78 + q * 54, top + 38 + d * 70, 52, 70);
    }
    int mx = dx + 312;
    for (int i = 0; i < 3; ++i) chips[5 + i]->setBounds(mx + 58 + i * 52, top + 8, 50, 26);
    chips[9]->setBounds(mx + 58 + 3 * 52, top + 8, 60, 26);   // MASTER
    for (int i = 0; i < mixKnobs.size(); ++i) {
        int row = i < 4 ? 0 : 1, col = i < 4 ? i : i - 4;
        mixKnobs[i]->setBounds(mx + 6 + col * 66, top + 42 + row * 100, 62, 96);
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
    g.setColour(th::kick);
    g.drawText("X", 76 + (int)tw + 8, 10, 40, 40, Justification::centredLeft, false);
    g.setColour(th::dim);
    g.setFont(th::font(13, 1));
    g.drawText("KICKS  -  BREAKS  -  DRUMS", 78, 44, 300, 16, Justification::centredLeft, false);
    // what just happened (an import), or the hint
    bool fresh = status.isNotEmpty() && Time::getMillisecondCounter() - statusT < 5000;
    g.setColour(fresh ? th::accent : th::dim);
    g.setFont(th::font(14, 1));
    g.drawText(fresh ? status : String("DROP A BREAK OR A SAMPLE ANYWHERE"), 360, 10, 190, 46,
               Justification::centredLeft, true);
    // the tempo
    auto tr = tempo.getBounds().toFloat();
    g.setColour(th::panel2);
    g.fillRoundedRectangle(tr, 4);
    bool sync = proc.hostPlaying.load();
    g.setColour(th::ink);
    g.setFont(th::font(24, 2));
    g.drawText(String(proc.engine.tempoNow.load(), 1), tr.withTrimmedBottom(12), Justification::centred, false);
    g.setColour(sync ? th::hat : th::dim);
    g.setFont(th::font(11, 1));
    g.drawText(sync ? "HOST SYNC" : "BPM  (DRAG)", tr.withTrimmedTop(28), Justification::centred, false);
    // the loudness (shown only): short-term, integrated since the host started, the true peak; a click: again
    {
        auto lb = loudBox.toFloat();
        g.setColour(th::panel2);
        g.fillRoundedRectangle(lb, 4);
        auto fmt = [](float x) { return x > -98 ? String(x, 1) : String("-"); };
        float tp = proc.lufsTP.load();
        g.setFont(th::font(11, 1));
        g.setColour(th::dim);
        g.drawText("LUFS S", lb.getX() + 6, lb.getY() + 3, 44, 13, Justification::centredLeft, false);
        g.drawText("INT", lb.getX() + 6, lb.getY() + 17, 44, 13, Justification::centredLeft, false);
        g.drawText("TP", lb.getX() + 6, lb.getY() + 31, 44, 13, Justification::centredLeft, false);
        g.setFont(th::font(13, 2));
        g.setColour(th::ink);
        g.drawText(fmt(proc.lufsS.load()), lb.getX() + 40, lb.getY() + 2, 46, 14, Justification::centredRight, false);
        g.drawText(fmt(proc.lufsI.load()), lb.getX() + 40, lb.getY() + 16, 46, 14, Justification::centredRight, false);
        g.setColour(tp > -0.1f ? th::kick : th::ink);
        g.drawText(fmt(tp), lb.getX() + 40, lb.getY() + 30, 46, 14, Justification::centredRight, false);
    }
    // the meter
    for (int c = 0; c < 2; ++c) {
        auto m = Rectangle<float>((float)meter.getX() + (float)c * 14, (float)meter.getY(), 10, (float)meter.getHeight());
        g.setColour(th::panel2);
        g.fillRoundedRectangle(m, 2);
        float v = c ? proc.engine.peakR.load() : proc.engine.peakL.load();
        float hgt = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels(v, -60.0f) + 60.0f) / 60.0f) * m.getHeight();
        g.setColour(v > 0.97f ? th::kick : th::accent);
        g.fillRect(m.withTop(m.getBottom() - hgt));
    }
    g.setColour(th::dim);
    g.setFont(th::font(11, 1));
    g.drawText("OUT", meter.getX() + 30, meter.getY(), 40, 16, Justification::centredLeft, false);
    float lg = proc.engine.limitGain.load();   // what the limiter takes off
    g.setColour(lg < 0.97f ? th::snare : th::line);
    g.drawText(lg < 0.97f ? String(Decibels::gainToDecibels(lg), 1) : String("LIM"), meter.getX() + 30, meter.getY() + 16, 42, 26,
               Justification::centredLeft, false);
    // the break's line
    if (auto* b = proc.breakShown()) {
        g.setColour(th::dim);
        g.setFont(th::font(13, 1));
        g.drawText(String(b->slices()) + " SLICES  -  " + (b->user ? "IMPORTED, KEPT IN THE PROJECT" : "BUILT IN") +
                       "  -  CLICK A SLICE: HEAR IT  -  K S H: ITS ROLES",
                   chips[13]->getRight() + 10, 68, Editor::W - 16 - chips[13]->getRight() - 10, 30, Justification::centredLeft, true);
    }
    // the patterns
    g.setColour(th::dim);
    g.setFont(th::font(13, 2));
    g.drawText("PATTERN", 16, 252, 70, 28, Justification::centredLeft, false);
    int playing = proc.engine.patternNow.load(), asked = proc.engine.nextPattern.load();
    bool running = proc.engine.patStep.load() >= 0;
    for (int i = 0; i < lbx::kPatterns; ++i) {
        auto r = tabs[i].toFloat();
        bool ed = i == grid.editing;
        g.setColour(ed ? th::accent : th::panel2);
        g.fillRoundedRectangle(r, 4);
        if (i == playing && running) { g.setColour(th::hat); g.fillRect(r.getX() + 4, r.getBottom() - 4, r.getWidth() - 8, 2.0f); }
        if (i == asked && (Time::getMillisecondCounter() / 200) % 2) { g.setColour(th::snare); g.drawRoundedRectangle(r, 4, 2); }
        g.setColour(ed ? th::bg : th::ink);
        g.setFont(th::font(15, 2));
        g.drawText(String(i + 1), r, Justification::centred, false);
    }
    // the live row
    int py = pads[0]->getY();
    g.setColour(th::dim);
    g.setFont(th::font(13, 2));
    g.drawText("BLACK KEYS", 16, py - 2, 140, 20, Justification::bottomLeft, false);
    g.setFont(th::font(13, 2));
    auto fr = filter.getBounds();
    g.drawText("BREAK FILTER", fr.getX() - 84, fr.getY(), 82, 40, Justification::centredLeft, false);
    g.setFont(th::font(11, 1));
    g.drawText("LOW PASS", fr.getX(), fr.getBottom() - 6, 80, 12, Justification::centredLeft, false);
    g.drawText("HIGH PASS", fr.getRight() - 80, fr.getBottom() - 6, 80, 12, Justification::centredRight, false);
    // the panels
    const int top = 566, X = 16, kw = 640;
    auto panelAt = [&](Rectangle<int> r, const char* t, Colour c) {
        g.setColour(th::panel);
        g.fillRoundedRectangle(r.toFloat(), 6);
        g.setColour(c);
        g.fillRect((float)r.getX(), (float)r.getY() + 10, 3.0f, 20.0f);
        g.setColour(th::ink);
        g.setFont(th::font(20, 2));
        g.drawText(t, r.getX() + 12, r.getY() + 4, 120, 32, Justification::centredLeft, false);
    };
    panelAt({X, top, kw, 250}, "KICK", th::kick);
    panelAt({X + kw + 12, top, 300, 250}, "DRUMS", th::snare);
    panelAt({X + kw + 324, top, Editor::W - 16 - (X + kw + 324), 250}, "MIX", th::accent);
    g.setColour(th::line);
    g.fillRect(X + 8, top + 140, kw - 16, 1);
    static const char* DN[3] = {"SNARE", "HAT", "CLAP"};
    const Colour dc[3] = {th::snare, th::hat, th::clap};
    for (int d = 0; d < 3; ++d) {
        g.setColour(dc[d]);
        g.setFont(th::font(16, 2));
        g.drawText(String(DN[d]) + (panelOpen(String(DN[d]).toLowerCase()) ? "  <" : "  >"), drumName[d].withTrimmedBottom(20), Justification::centredLeft, false);
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        auto* s = proc.sampleAt(d + 1);
        g.drawText(s ? "SMP " + String(s->name) : String("SYNTH"), drumName[d].withTrimmedTop(24).withHeight(14), Justification::centredLeft, true);
    }
}

void Main::paintOverChildren(Graphics& g) {
    if (!dragging) return;
    // a file over the window: where it goes
    g.setColour(th::bg.withAlpha(0.72f));
    g.fillRect(getLocalBounds());
    for (int l = lbx::L_KICK; l < lbx::L_N; ++l) {   // the drums' names: a sample there
        auto r = Rectangle<float>((float)grid.getX(), (float)(grid.getY() + l * SeqGrid::laneH + SeqGrid::gap), (float)SeqGrid::labelW - 6, (float)SeqGrid::laneH - 3);
        g.setColour(th::lane(l));
        g.fillRoundedRectangle(r, 3);
        g.setColour(th::bg);
        g.setFont(th::font(14, 2));
        g.drawText(String(LANE[l]) + ": ITS SAMPLE", r.withTrimmedLeft(10), Justification::centredLeft, false);
    }
    auto c = Rectangle<float>(0, 0, 620, 150).withCentre(brk.getBounds().getCentre().toFloat());
    g.setColour(th::panel);
    g.fillRoundedRectangle(c, 10);
    g.setColour(th::accent);
    g.drawRoundedRectangle(c.reduced(1), 10, 2.5f);
    g.setFont(th::font(40, 2));
    g.drawText("DROP A BREAK", c.withTrimmedBottom(52), Justification::centred, false);
    g.setColour(th::dim);
    g.setFont(th::font(17, 1));
    g.drawText("WAV  AIFF  FLAC  OGG  MP3   -   1 TO 8 BARS, ITS TEMPO GUESSED, ITS SLICES' ROLES FOUND",
               c.withTrimmedTop(78).withTrimmedBottom(36), Justification::centred, false);
    g.drawText("OR ON KICK, SNARE, HAT, CLAP (LEFT): A SAMPLE INSTEAD OF THE SYNTHESIS",
               c.withTrimmedTop(108).withTrimmedBottom(10), Justification::centred, false);
    g.setColour(th::accent);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(3), 8, 3);
}

void Main::mouseDown(const MouseEvent& e) {
    for (int i = 0; i < lbx::kPatterns; ++i)
        if (tabs[i].contains(e.getPosition())) {
            grid.editing = i;
            proc.uiPattern.store(i);
            proc.engine.nextPattern.store(i);
            patName.setText(proc.model[i].name, dontSendNotification);
            grid.repaint(); repaint();
            return;
        }
    static const char* DN[3] = {"snare", "hat", "clap"};
    for (int d = 0; d < 3; ++d)
        if (drumName[d].contains(e.getPosition())) { proc.engine.audition.store(1 + d); openPanel(DN[d]); repaint(); }
    if (kickName.contains(e.getPosition())) proc.engine.audition.store(0);
    if (loudBox.contains(e.getPosition())) { proc.loudReset.store(true); say("LOUDNESS MEASURED AGAIN FROM NOW"); }
}

void Main::editPattern(int i) {
    grid.editing = i;
    proc.uiPattern.store(i);
    patName.setText(proc.model[i].name, dontSendNotification);
    grid.repaint(); repaint();
}

bool Main::isInterestedInFileDrag(const StringArray& files) {
    for (auto& f : files) if (Processor::canImport(f)) return true;
    return false;
}

void Main::filesDropped(const StringArray& files, int x, int y) {
    dragging = false;
    // on a drum's name (the pattern's or the panel's): its sample; anywhere else: breaks
    int lane = -1;
    auto gp = Point<int>(x, y) - grid.getPosition();
    if (grid.getLocalBounds().contains(gp) && grid.inLabel((float)gp.x)) {
        int l = grid.laneAt((float)gp.y);
        if (l >= lbx::L_KICK) lane = l - lbx::L_KICK;
    }
    for (int d = 0; d < 3; ++d) if (drumName[d].expanded(4).contains(x, y)) lane = d + 1;
    if (kickName.expanded(4).contains(x, y)) lane = 0;
    for (auto& path : files) {
        if (!Processor::canImport(path)) continue;
        File f(path);
        String err = lane >= 0 ? proc.importSample(lane, f) : proc.importBreak(f);
        say(err.isNotEmpty() ? err + ": " + f.getFileName()
            : lane >= 0 ? String(LANE[lbx::L_KICK + lane]) + ": " + f.getFileName() : "BREAK IMPORTED: " + f.getFileName());
        if (lane >= 0) break;
    }
    repaint();
}

void Main::timerCallback() {
    {   // FM-1: off, waiting for the machine (its MIDI not routed yet, or not plugged), or there
        bool on = proc.params.getRawParameterValue("fm1")->load() > 0.5f, there = proc.fm1Linked.load();
        chips[16]->text = !on ? "FM-1" : there ? "FM-1 ON" : "FM-1 ...";
        chips[16]->col = there ? th::hat : th::dim;
    }
    undoB.setEnabled(proc.canUndo());
    redoB.setEnabled(proc.canRedo());
    brk.repaint();
    grid.repaint();
    repaint(tempo.getBounds());
    repaint(meter.expanded(2));
    repaint(loudBox.expanded(2));
    repaint(Rectangle<int>(16, 250, 80 + 16 * 36, 32));
    repaint(Rectangle<int>(360, 10, 270, 46));
    padLook();
    for (auto* c : chips) c->repaint();
    play.repaint();
    keep.repaint();
    for (auto* s : {&typeSel, &brkSel, &barsSel, &bpmSel, &timeSel, &pickSel, &dawSel}) s->repaint();
    view.setButtonText(grid.view ? "STEPS 33-64" : "STEPS 1-32");
    String nm(proc.model[grid.editing].name);
    if (!patName.isBeingEdited() && patName.getText() != nm) patName.setText(nm, dontSendNotification);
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
