// LOAF BREAKER X: the floating windows. A small button opens one (PRE EQ, KICK EQ, DISTO, SUB, CROSS, DUCK, FILTER, a
// drum, the KICK editor): dragged by its title, closed by its cross. Each shows what it changes as a curve, drawn
// from the same filters and formulas the sound uses, and its handles can be taken by the mouse.
#pragma once
#include "PluginEditor.h"

namespace pnl {
float get(Processor&, const char* id);
void set(Processor&, const char* id, float v);   // the real value, the host told (a gesture)
}

// a window over the plugin's: a title bar to drag it by, a cross to close it
class FloatPanel : public juce::Component {
public:
    FloatPanel(const juce::String& title, juce::Colour col, std::unique_ptr<juce::Component> body);
    std::function<void()> onClose;
    static constexpr int headH = 34;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    juce::Component* body() { return content.get(); }
private:
    juce::Rectangle<int> closeBox() const { return {getWidth() - 38, 3, 32, 28}; }
    juce::String title;
    juce::Colour col;
    std::unique_ptr<juce::Component> content;
    juce::ComponentDragger dragger;
    juce::ComponentBoundsConstrainer keepIn;
    bool dragging = false;
};

// a picture that redraws when what it shows changed (polled: the host may move a parameter too)
class Curve : public juce::Component, private juce::Timer {
public:
    explicit Curve(Processor& p) : proc(p) { startTimerHz(24); }
protected:
    virtual juce::int64 signature() = 0;
    // a log frequency axis (20 Hz - 20 kHz) and a dB axis, over the area r
    static float fx(juce::Rectangle<float> r, double f) { return r.getX() + r.getWidth() * (float)(std::log(f / 20.0) / std::log(1000.0)); }
    static double xf(juce::Rectangle<float> r, float x) { return 20.0 * std::pow(1000.0, (double)((x - r.getX()) / r.getWidth())); }
    static void freqGrid(juce::Graphics&, juce::Rectangle<float> r, float dbRange);
    Processor& proc;
private:
    void timerCallback() override { auto s = signature(); if (s != last) { last = s; repaint(); } }
    juce::int64 last = 0;
};

// an EQ's curve: its bands summed, each band's handle dragged (sideways its frequency, up and down its gain), the wheel
// its Q, a double click its gain back to 0
class EqCurve : public Curve {
public:
    enum Kind { PEAK, LOW_SHELF, HIGH_SHELF };
    struct Band { Kind kind; const char *gain, *freq, *q; juce::Colour col; const char* name; };
    EqCurve(Processor& p, std::vector<Band> b, double rate, float range, std::function<void(juce::Graphics&, juce::Rectangle<float>)> extra = {})
        : Curve(p), bands(std::move(b)), fs(rate), dbRange(range), overlay(std::move(extra)) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::int64 signature() override;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(22); }
    double bandDb(const Band&, double f) const;
    juce::Point<float> handle(const Band&) const;
    float dbY(float db) const { auto r = area(); return r.getCentreY() - db / dbRange * r.getHeight() * 0.5f; }
    std::vector<Band> bands;
    double fs;
    float dbRange;
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> overlay;
    int held = -1;
};

// the kick drawn: its wave, its pitch falling (Hz on the right) and its level's curve; a click hears it
class KickPreview : public Curve {
public:
    KickPreview(Processor& p, bool compact) : Curve(p), small(compact) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
    void render();
    bool small;
    std::vector<float> lo, hi;
    double secs = 1.0;
    juce::int64 rendered = -1;
};

// the distortion's curve: what comes out for what goes in (DRIVE before it), and one cycle of a sine through it
class ShaperCurve : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
private:
    juce::int64 signature() override;
};

// the WAVETABLE: the table's nine curves as a 3 x 3 grid (the two blended lit, a click a place), the curve now big, the
// curve at the hit (SCAN) dimmed under it
class WaveTableView : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
    juce::Rectangle<float> cell(int i) const;
};

// the SUB SPLIT: what goes round the distortion (the lows) and what goes through it; its frequency dragged
class SubCurve : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
};

// CROSS, DUCK: a gain over time after a kick; FILTER: the break's DJ filter's response
class GainCurve : public Curve {
public:
    enum What { CROSS, DUCK, FILTER };
    GainCurve(Processor& p, What w) : Curve(p), what(w) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
    What what;
    int lastHits = 0;
};

// the kick over time: its level, the drive's factor (DRIVE ENV, DIRTY), the tail's treatment from TAIL AT (dragged)
class TimeCurve : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
    double span() const;
};

// the body's harmonics: the fundamental and the 2nd to 5th, each a bar dragged up or down
class HarmBars : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
};

// the master over the last 30 seconds: the loudness (short-term) and what the limiter takes off, its true peak
class MasterView : public juce::Component, private juce::Timer {
public:
    explicit MasterView(Processor& p) : proc(p) { startTimerHz(10); }
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override;
    Processor& proc;
    std::vector<float> lufs, gr;   // a point every 100 ms
};

// BREAK MIX: the break drawn, each slice in its role's colour at the level BREAK MIX gives it
class BreakMixView : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
private:
    juce::int64 signature() override;
    const lbx::Break* shown = nullptr;
    std::vector<float> lo, hi;
    int shownW = 0;
};

// SCULPT: the kick's first 80 ms with SCREAM, WRECK and MB DRIVE (in colour) over it without them (grey), and MB
// DRIVE's three bands along a frequency axis, each as high as it is driven (SPLIT dragged)
class SculptView : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
    juce::Rectangle<float> bandsArea() const { return getLocalBounds().toFloat().reduced(8, 6).removeFromRight(260.0f).withTrimmedTop(16); }
    std::vector<float> with, without;
    juce::int64 rendered = -1;
};

// an FX slot's picture, from its settings: REVERB its decay, DELAY its echoes left and right, FILTER its response and
// how far MOVE swings it, PHASER its sweep, CHORUS its two delays over time, COMP its curve
class FxPic : public Curve {
public:
    FxPic(Processor& p, int slot) : Curve(p), s(slot) {}
    void paint(juce::Graphics&) override;
private:
    juce::int64 signature() override;
    int s;
};
// an FX slot's knob values as the effect reads them (1.4 s, 1/8, 1.2 kHz ...)
juce::String fxValueText(int type, int knob, float v);

// the BLACK KEYS: twelve cards, each its key's function drawn (a roll's rhythm, a filter where it is now, an envelope,
// echoes, the kicks it adds, a shape's curve), lit while on; a click plays the key, a right click its menu
class KeysView : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
    juce::Rectangle<float> card(int i) const;
    int at(juce::Point<float>) const;
    int down = -1;
};
// one function's picture in r (KeysView's cards)
void drawPadFn(juce::Graphics&, juce::Rectangle<float> r, int fn, Processor&, bool on);

// BUILD and DROP over time: its bars, the rolls' parts (1/8 1/16 1/32), RISE climbing, the GAP, the DROP; where it is
class BuildView : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
private:
    juce::int64 signature() override;
};

// CHAOS: the break lane of the pattern playing, step by step, what CHAOS makes of each (another slice of its role, turned
// round, rolled), drawn from the same hash the sound uses: what you see is what plays this loop
class ChaosView : public Curve {
public:
    using Curve::Curve;
    void paint(juce::Graphics&) override;
private:
    juce::int64 signature() override;
};

// PRINT: CHAOS's variation of this loop written into pattern pi's break lane (the steps it changed: their slice, reversal,
// rolls; the B. lanes there cleared), then CHAOS off; the steps changed
int chaosPrint(Processor&, int pi);

// a drum drawn (the synthesis or its sample)
class DrumPreview : public Curve {
public:
    DrumPreview(Processor& p, int drum) : Curve(p), d(drum) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    juce::int64 signature() override;
    int d;
    std::vector<float> lo, hi;
    juce::int64 rendered = -1;
};

// a titled group of knobs and pictures (the KICK editor's cards)
class Card : public juce::Component {
public:
    Card(const juce::String& t, juce::Colour c) : title(t), col(c) {}
    void paint(juce::Graphics&) override;
    juce::String title;
    juce::Colour col;
};

// what each button opens; Main keeps them, one of each at most
std::unique_ptr<juce::Component> makePanel(Processor&, const juce::String& id, juce::String& title, juce::Colour& col);
