// LOAF BREAKER X: one window, everything in sight. Top: the break (drop one in, or IMPORT), its slices and their roles
// K S H. Middle: the pattern, the break and the drums together (BREAK, B.KICK, B.SNARE, B.HAT, B.FX, KICK, SNARE, HAT,
// CLAP), sixteen of them; the live pads and the break's DJ filter. Bottom: KICK, DRUMS, MIX. Drop a sample on a drum's
// name to play it instead of the synthesis. The LOAF LORD's colours (black, bone), the FM-1's drum colours. Drawn at
// 1280 x 830 and scaled as the window is.
#pragma once
#include "PluginProcessor.h"
#include <map>

namespace th {
const juce::Colour bg{0xff090909}, panel{0xff111111}, panel2{0xff191919}, line{0xff2c2b29}, ink{0xffe8e3d8},
    dim{0xff8a857b}, accent{0xfff4efe4};
const juce::Colour kick(255, 88, 72), snare(255, 180, 56), hat(80, 204, 236), clap(184, 124, 255), fx(150, 220, 120);
juce::Colour lane(int l);
juce::Font font(float h, int weight = 1);   // 0 medium, 1 semibold, 2 bold
}

class Look : public juce::LookAndFeel_V4 {
public:
    Look();
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont(juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle,
                          juce::Slider&) override;
};

// a knob, its name under it, its value
class Knob : public juce::Component {
public:
    Knob(Processor& p, const char* id, const char* name, juce::Colour c, bool bipolar = false);
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Slider s;
    std::function<juce::String()> nameFn, valueFn;   // a name and a value of their own (the FX slots: they follow the effect)
private:
    juce::String name;
    std::unique_ptr<juce::SliderParameterAttachment> att;
};

// ◀ name ▶
class Selector : public juce::Component {
public:
    std::function<juce::String()> text;
    std::function<void(int, bool)> step;   // the way, shift held
    juce::String label;
    int labelW = 48;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
};

class BreakView : public juce::Component {
public:
    explicit BreakView(Processor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    static constexpr int roleH = 39;   // the K S H rows at the foot
private:
    int sliceAt(float x) const;
    void build();
    Processor& proc;
    const lbx::Break* shown = nullptr;
    int shownW = 0;
    bool playing = false;
    std::vector<float> lo, hi;
};

class SeqGrid : public juce::Component {
public:
    explicit SeqGrid(Processor& p) : proc(p) {}
    int editing = 0;    // the pattern edited
    int view = 0;       // the first step shown (0 or 32)
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    int laneAt(float y) const;
    bool inLabel(float x) const { return x < labelW; }
    std::function<void(int lane)> laneMenu;   // a lane's name right-clicked
    static constexpr int labelW = 150, laneH = 23, gap = 10;
private:
    juce::Rectangle<float> laneRect(int lane) const;
    juce::Rectangle<float> cell(int lane, int col) const;
    bool at(juce::Point<float> p, int& lane, int& step) const;
    juce::Rectangle<float> lenBox(int lane) const;
    lbx::Pattern& pat() { return proc.model[editing]; }
    void changed() { proc.commit(editing); repaint(); }
    void breakStep(int step, int d);
    void editStep(int lane, int step);
    Processor& proc;
    int dragLane = -1, dragStep = -1;
    uint8_t paintVal = 0;
    float dragY = 0;
};

class Pad : public juce::Component {
public:
    juce::String name;
    juce::Colour col = th::ink;
    bool toggle = false;
    std::function<void(bool)> changed;
    std::function<bool()> lit;
    std::function<bool()> latched;   // a black key latched: a mark in its corner
    std::function<void()> menu;      // a right click (a black key: its function, LATCH)
    int small = 16;                  // the name's size
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    bool down = false;
};

// a small button that opens a window (PRE EQ, CROSS ...): lit while it is open
class Chip : public juce::Component {
public:
    juce::String text;
    juce::Colour col = th::ink;
    std::function<void()> onClick;
    std::function<bool()> lit;
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent& e) override { if (getLocalBounds().contains(e.getPosition()) && onClick) onClick(); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
};

// MIDI >: the pattern as a clip, dragged out into the DAW; a click: its length, or SAVE AS
class MidiChip : public juce::Component {
public:
    explicit MidiChip(Processor& p) : proc(p) {}
    std::function<int()> pattern;
    int bars = 2;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override { dragged = false; }
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    Processor& proc;
    bool dragged = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

class Main : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit Main(Processor& p);
    ~Main() override;
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int x, int y) override;
    void fileDragEnter(const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { dragging = false; repaint(); }
    void editPattern(int i);   // (the pictures: tests/shots.cpp)
    bool keyPressed(const juce::KeyPress&) override;   // Ctrl / Cmd + Z: UNDO; + Shift, or Y: REDO
    void undoRedo(bool redo);
    void openPanel(const juce::String& id);   // a floating window: opened, or closed if it was
    bool panelOpen(const juce::String& id) const { return floats.count(id) > 0; }
    juce::Component* panel(const juce::String& id) { auto it = floats.find(id); return it == floats.end() ? nullptr : it->second.get(); }
private:
    void timerCallback() override;
    void say(const juce::String& s) { status = s; statusT = juce::Time::getMillisecondCounter(); repaint(); }
    void chooseFile(std::function<void(const juce::File&)> then);
    void presetMenu();
    void laneMenu(int lane);
public:
    void padMenu(int i);   // a black key's menu (also the KEYS window's cards)
private:
    void padLook();   // each black key's name and colour, from its function
    Processor& proc;
    Look look;
    juce::Image face;
    BreakView brk;
    SeqGrid grid;
    Selector brkSel, barsSel, bpmSel, timeSel, kickSel, typeSel, pickSel, dawSel;
    MidiChip midiChip;
    juce::TextButton presets{"PRESETS"};
    juce::OwnedArray<Knob> kickKnobs, drumKnobs, mixKnobs;
    juce::OwnedArray<Pad> pads;
    juce::Slider filter, tempo;
    std::unique_ptr<juce::SliderParameterAttachment> filterAtt, tempoAtt;
    Pad play, keep;
    juce::TextButton import{"IMPORT"}, clear{"CLEAR"}, copy{"COPY"}, paste{"PASTE"}, view{"STEPS 1-32"};
    juce::TextButton undoB{juce::CharPointer_UTF8("\xe2\x86\xb6")}, redoB{juce::CharPointer_UTF8("\xe2\x86\xb7")};
    juce::Label patName;
    std::unique_ptr<juce::FileChooser> chooser;
    lbx::Pattern clip;
    bool clipFull = false, dragging = false;
    int kickPreset = 0;
    juce::String status;
    juce::uint32 statusT = 0;
    juce::Rectangle<int> tabs[lbx::kPatterns], drumName[3], kickName, meter, loudBox;
    juce::OwnedArray<Chip> chips;
    std::map<juce::String, std::unique_ptr<juce::Component>> floats;
    std::unique_ptr<juce::Component> kickMini;   // the kick drawn small (Panels.h's KickPreview)
    Chip* chip(const juce::String& id, const juce::String& text, juce::Colour c);
};

// a step's settings, as a right click opens them (also for the pictures)
std::unique_ptr<juce::Component> makeStepEditor(Processor& p, int pattern, int lane, int step, std::function<void()> changed);

class Editor : public juce::AudioProcessorEditor {
public:
    explicit Editor(Processor& p);
    Main& content() { return main; }
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(th::bg); }
    static constexpr int W = 1280, H = 830;
private:
    Main main;
};
