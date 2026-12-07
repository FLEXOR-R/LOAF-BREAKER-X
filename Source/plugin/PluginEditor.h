// LOAF BREAKER X: one window, everything in sight. Top: the break, its 32 slices (click one to hear it). Middle: the
// pattern (BREAK, KICK, SNARE, HAT, CLAP over 32 steps), the live pads and the break's DJ filter. Bottom: KICK, DRUMS,
// MIX. The LOAF LORD's colours (black, bone), the FM-1's drum colours. Drawn at 1120 x 720 and scaled as the window is.
#pragma once
#include "PluginProcessor.h"

namespace th {
const juce::Colour bg{0xff090909}, panel{0xff111111}, panel2{0xff191919}, line{0xff2c2b29}, ink{0xffe8e3d8},
    dim{0xff8a857b}, accent{0xfff4efe4};
const juce::Colour lane[lbx::L_N] = {juce::Colour(0xfff4efe4), juce::Colour(255, 88, 72), juce::Colour(255, 180, 56),
                                     juce::Colour(80, 204, 236), juce::Colour(184, 124, 255)};
juce::Font font(float h, int weight = 1);   // 0 medium, 1 semibold, 2 bold
}

class Look : public juce::LookAndFeel_V4 {
public:
    Look();
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle,
                          juce::Slider&) override;
};

// a knob, its name under it, its value while touched
class Knob : public juce::Component {
public:
    Knob(Processor& p, const char* id, const char* name, juce::Colour c, bool bipolar = false);
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Slider s;
private:
    juce::String name;
    std::unique_ptr<juce::SliderParameterAttachment> att;
};

// ◀ name ▶
class Selector : public juce::Component {
public:
    std::function<juce::String()> text;
    std::function<void(int)> step;
    juce::String label;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
};

class BreakView : public juce::Component {
public:
    explicit BreakView(Processor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    int sliceAt(float x) const;
    void build();
    Processor& proc;
    const lbx::Break* shown = nullptr;
    int shownW = 0;
    std::vector<float> lo, hi;
};

class SeqGrid : public juce::Component {
public:
    explicit SeqGrid(Processor& p) : proc(p) {}
    int editing = 0;   // the pattern edited
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    static constexpr int labelW = 92;
private:
    juce::Rectangle<float> cell(int lane, int step) const;
    bool at(juce::Point<float> p, int& lane, int& step) const;
    void breakStep(int step, int d);
    void breakMenu(int step);
    Processor& proc;
    int dragLane = -1, dragStep = -1, paintVal = 0;
    float dragY = 0;
};

class Pad : public juce::Component {
public:
    juce::String name;
    juce::Colour col = th::ink;
    bool toggle = false;
    std::function<void(bool)> changed;
    std::function<bool()> lit;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    bool down = false;
};

class Main : public juce::Component, private juce::Timer {
public:
    explicit Main(Processor& p);
    ~Main() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    Processor& proc;
    Look look;
    juce::Image face;
    BreakView brk;
    SeqGrid grid;
    Selector brkSel, kickSel, typeSel;
    juce::OwnedArray<Knob> kickKnobs, drumKnobs, mixKnobs;
    juce::OwnedArray<Pad> pads;
    juce::Slider filter, tempo;
    std::unique_ptr<juce::SliderParameterAttachment> filterAtt, tempoAtt;
    Pad play;
    juce::TextButton clear{"CLEAR"}, copy{"COPY"}, paste{"PASTE"};
    lbx::Pattern clip;
    bool clipFull = false;
    int kickPreset = 0;
    juce::Rectangle<int> tabs[lbx::kPatterns], drumName[3], kickName, meter;
};

class Editor : public juce::AudioProcessorEditor {
public:
    explicit Editor(Processor& p);
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(th::bg); }
    static constexpr int W = 1120, H = 720;
private:
    Main main;
};
