#include "Panels.h"

using namespace juce;

namespace pnl {
float get(Processor& p, const char* id) { return p.params.getRawParameterValue(id)->load(); }
void set(Processor& p, const char* id, float v) {
    auto* q = dynamic_cast<RangedAudioParameter*>(p.params.getParameter(id));
    if (!q) return;
    q->setValueNotifyingHost(q->convertTo0to1(q->getNormalisableRange().snapToLegalValue(v)));
}
static void gesture(Processor& p, const char* id, bool begin) {
    if (auto* q = p.params.getParameter(id)) { if (begin) q->beginChangeGesture(); else q->endChangeGesture(); }
}
}  // namespace pnl

static String hz(double f) { return f >= 1000 ? String(f / 1000.0, f >= 10000 ? 0 : 1) + "k" : String((int)std::lround(f)); }

// ---- the floating window ----

FloatPanel::FloatPanel(const String& t, Colour c, std::unique_ptr<Component> b) : title(t), col(c), content(std::move(b)) {
    addAndMakeVisible(*content);
    setSize(content->getWidth() + 16, content->getHeight() + headH + 10);
    keepIn.setMinimumOnscreenAmounts(60, 120, 60, 120);
}
void FloatPanel::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    for (int i = 6; i > 0; --i) {   // a shadow round it
        g.setColour(Colours::black.withAlpha(0.06f * (float)i));
        g.drawRoundedRectangle(r.reduced((float)(6 - i) * 0.5f), 10, (float)i);
    }
    g.setColour(th::panel);
    g.fillRoundedRectangle(r.reduced(1), 9);
    g.setColour(th::line);
    g.drawRoundedRectangle(r.reduced(1), 9, 1.5f);
    auto head = Rectangle<float>(1, 1, r.getWidth() - 2, (float)headH);
    g.setColour(th::panel2);
    g.fillRoundedRectangle(head, 9);
    g.fillRect(head.withTrimmedTop(12));
    g.setColour(col);
    g.fillRect(12.0f, 9.0f, 4.0f, 17.0f);
    g.setColour(th::ink);
    g.setFont(th::font(19, 2));
    g.drawText(title, 24, 1, getWidth() - 80, headH, Justification::centredLeft, false);
    auto cb = closeBox().toFloat();
    g.setColour(th::dim);
    g.drawLine(cb.getCentreX() - 6, cb.getCentreY() - 6, cb.getCentreX() + 6, cb.getCentreY() + 6, 2.0f);
    g.drawLine(cb.getCentreX() + 6, cb.getCentreY() - 6, cb.getCentreX() - 6, cb.getCentreY() + 6, 2.0f);
}
void FloatPanel::resized() { content->setTopLeftPosition(8, headH + 2); }
void FloatPanel::mouseDown(const MouseEvent& e) {
    toFront(true);
    dragging = e.y < headH && !closeBox().contains(e.getPosition());
    if (dragging) dragger.startDraggingComponent(this, e);
}
void FloatPanel::mouseDrag(const MouseEvent& e) { if (dragging) dragger.dragComponent(this, e, &keepIn); }
void FloatPanel::mouseUp(const MouseEvent& e) {
    if (!dragging && closeBox().contains(e.getPosition()) && onClose) onClose();
    dragging = false;
}

// ---- curves ----

void Curve::freqGrid(Graphics& g, Rectangle<float> r, float dbRange) {
    g.setColour(th::bg);
    g.fillRoundedRectangle(r.expanded(4, 4), 5);
    g.setFont(th::font(11, 1));
    bool narrow = r.getWidth() < 320;   // a small curve: its labels a decade apart
    int k = 0;
    for (double f : {20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0}) {
        float x = fx(r, f);
        g.setColour(th::line);
        g.fillRect(x, r.getY(), 1.0f, r.getHeight());
        bool decade = k++ % 3 == 0;   // 20, 200, 2k, 20k
        if (narrow && !decade) continue;
        g.setColour(th::dim);
        g.drawText(hz(f), (int)x - 20, (int)r.getBottom() + 1, 40, 12, Justification::centred, false);
    }
    if (dbRange > 0)
        for (float db = -dbRange; db <= dbRange + 0.1f; db += dbRange / 2) {
            float y = r.getCentreY() - db / dbRange * r.getHeight() * 0.5f;
            g.setColour(std::abs(db) < 0.01f ? th::dim.withAlpha(0.6f) : th::line);
            g.fillRect(r.getX(), y, r.getWidth(), 1.0f);
            g.setColour(th::dim);
            g.drawText((db > 0 ? "+" : "") + String((int)db), (int)r.getX() - 24, (int)y - 6, 20, 12, Justification::centredRight, false);
        }
}

static int64 sig(Processor& p, std::initializer_list<const char*> ids) {
    int64 h = 1469598103934665603LL;
    for (auto id : ids) { float v = pnl::get(p, id); uint32 b; std::memcpy(&b, &v, 4); h = (h ^ b) * 1099511628211LL; }
    return h;
}

// ---- EQ ----

double EqCurve::bandDb(const Band& b, double f) const {
    lbx::BiquadD q;
    double g = pnl::get(proc, b.gain), fr = pnl::get(proc, b.freq), qq = b.q ? pnl::get(proc, b.q) : 0.707;
    if (b.kind == PEAK) q.peak(fs, fr, qq, g);
    else if (b.kind == LOW_SHELF) q.lowShelf(fs, fr, g);
    else q.highShelf(fs, fr, g);
    return q.magDb(f, fs);
}
Point<float> EqCurve::handle(const Band& b) const {
    return {fx(area(), pnl::get(proc, b.freq)), dbY(jlimit(-dbRange, dbRange, pnl::get(proc, b.gain)))};
}
int64 EqCurve::signature() {
    int64 h = 7;
    for (auto& b : bands) h = h * 31 + sig(proc, {b.gain, b.freq, b.q ? b.q : b.gain});
    return h + (overlay ? sig(proc, {"k_xsub", "k_tone"}) : 0) + held;
}
void EqCurve::paint(Graphics& g) {
    auto r = area();
    freqGrid(g, r, dbRange);
    if (overlay) overlay(g, r);
    // each band faint, the sum bright and filled to 0 dB
    Path sum;
    int N = (int)r.getWidth();
    for (size_t bi = 0; bi < bands.size(); ++bi) {
        Path p;
        for (int i = 0; i <= N; i += 2) {
            double f = xf(r, r.getX() + (float)i);
            float y = dbY(jlimit(-dbRange * 1.2f, dbRange * 1.2f, (float)bandDb(bands[bi], f)));
            if (i == 0) p.startNewSubPath(r.getX() + (float)i, y); else p.lineTo(r.getX() + (float)i, y);
        }
        g.setColour(bands[bi].col.withAlpha(0.45f));
        g.strokePath(p, PathStrokeType(1.3f));
    }
    for (int i = 0; i <= N; ++i) {
        double f = xf(r, r.getX() + (float)i), db = 0;
        for (auto& b : bands) db += bandDb(b, f);
        float y = dbY(jlimit(-dbRange * 1.2f, dbRange * 1.2f, (float)db));
        if (i == 0) sum.startNewSubPath(r.getX(), y); else sum.lineTo(r.getX() + (float)i, y);
    }
    Path fill = sum;
    fill.lineTo(r.getRight(), dbY(0)); fill.lineTo(r.getX(), dbY(0)); fill.closeSubPath();
    g.setColour(th::accent.withAlpha(0.08f));
    g.fillPath(fill);
    g.setColour(th::accent);
    g.strokePath(sum, PathStrokeType(2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    // the handles, their names and values
    g.setFont(th::font(12, 2));
    for (size_t bi = 0; bi < bands.size(); ++bi) {
        auto& b = bands[bi];
        auto h = handle(b);
        bool on = (int)bi == held;
        g.setColour(b.col);
        g.fillEllipse(h.x - (on ? 9.0f : 7.0f), h.y - (on ? 9.0f : 7.0f), on ? 18.0f : 14.0f, on ? 18.0f : 14.0f);
        g.setColour(th::bg);
        g.drawEllipse(h.x - 7, h.y - 7, 14, 14, 1.5f);
        String t = String(b.name) + "  " + String(pnl::get(proc, b.gain), 1) + " dB  " + hz(pnl::get(proc, b.freq)) + " Hz";
        if (b.q) t << "  Q " << String(pnl::get(proc, b.q), 2);
        g.setColour(on ? th::ink : b.col);
        float ty = h.y < r.getCentreY() ? h.y + 10 : h.y - 24;
        g.drawText(t, (int)jlimit(r.getX(), r.getRight() - 170, h.x - 85), (int)ty, 170, 14, Justification::centred, false);
    }
    g.setColour(th::dim);
    g.setFont(th::font(11, 1));
    g.drawText("DRAG A POINT  -  WHEEL: Q  -  DOUBLE CLICK: 0 dB", r.withTrimmedLeft(4).withHeight(14), Justification::topLeft, false);
}
void EqCurve::mouseDown(const MouseEvent& e) {
    held = -1;
    float best = 22;
    for (size_t i = 0; i < bands.size(); ++i) {
        float d = handle(bands[i]).getDistanceFrom(e.position);
        if (d < best) { best = d; held = (int)i; }
    }
    if (held >= 0) { pnl::gesture(proc, bands[(size_t)held].gain, true); pnl::gesture(proc, bands[(size_t)held].freq, true); }
    repaint();
}
void EqCurve::mouseDrag(const MouseEvent& e) {
    if (held < 0) return;
    auto& b = bands[(size_t)held];
    auto r = area();
    pnl::set(proc, b.freq, (float)xf(r, jlimit(r.getX(), r.getRight(), e.position.x)));
    pnl::set(proc, b.gain, (r.getCentreY() - e.position.y) / (r.getHeight() * 0.5f) * dbRange);
    repaint();
}
void EqCurve::mouseUp(const MouseEvent&) {
    if (held >= 0) { pnl::gesture(proc, bands[(size_t)held].gain, false); pnl::gesture(proc, bands[(size_t)held].freq, false); }
    held = -1;
    repaint();
}
void EqCurve::mouseDoubleClick(const MouseEvent& e) {
    mouseDown(e);
    if (held >= 0) pnl::set(proc, bands[(size_t)held].gain, 0.0f);
    mouseUp(e);
}
void EqCurve::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    int best = -1;
    float bd = 40;
    for (size_t i = 0; i < bands.size(); ++i) {
        float d = handle(bands[i]).getDistanceFrom(e.position);
        if (d < bd && bands[i].q) { bd = d; best = (int)i; }
    }
    if (best < 0 || std::abs(w.deltaY) <= 0.0f) return;
    const char* q = bands[(size_t)best].q;
    pnl::set(proc, q, pnl::get(proc, q) * (w.deltaY > 0 ? 1.12f : 1.0f / 1.12f));
    repaint();
}

// ---- the kick drawn ----

int64 KickPreview::signature() {
    auto k = proc.currentKick();
    int64 h = 1469598103934665603LL;
    auto* b = reinterpret_cast<const uint8*>(&k);
    for (size_t i = 0; i < sizeof k; ++i) h = (h ^ b[i]) * 1099511628211LL;
    return h ^ (int64)(pointer_sized_int)proc.sampleAt(0);
}
void KickPreview::render() {
    auto k = proc.currentKick();
    secs = jlimit(0.25, 2.5, k.decayMs * 0.0016 + 0.08);
    lbx::Kick kick;
    kick.prepare(48000);
    kick.setParams(k);
    kick.setSample(proc.sampleAt(0));
    kick.trigger(0.9f);
    std::vector<float> x((size_t)(secs * 48000), 0.0f);
    kick.render(x.data(), (int)x.size());
    int W = jmax(1, getWidth());
    lo.assign((size_t)W, 0); hi.assign((size_t)W, 0);
    for (int i = 0; i < W; ++i) {
        size_t a = x.size() * (size_t)i / (size_t)W, z = x.size() * (size_t)(i + 1) / (size_t)W;
        float mn = 0, mx = 0;
        for (size_t j = a; j < z; ++j) { mn = jmin(mn, x[j]); mx = jmax(mx, x[j]); }
        lo[(size_t)i] = mn; hi[(size_t)i] = mx;
    }
}
void KickPreview::paint(Graphics& g) {
    int64 s = signature() + getWidth();
    if (s != rendered) { render(); rendered = s; }
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto k = proc.currentKick();
    auto pr = r.reduced(small ? 4.0f : 8.0f, small ? 4.0f : 6.0f).withTrimmedBottom(small ? 0.0f : 14.0f).withTrimmedRight(small ? 0.0f : 34.0f);
    float cy = pr.getCentreY(), amp = pr.getHeight() * 0.48f;
    // time grid
    g.setFont(th::font(11, 1));
    double stepMs = secs > 1.2 ? 250 : secs > 0.5 ? 100 : 50;
    for (double ms = 0; ms <= secs * 1000; ms += stepMs) {
        float x = pr.getX() + pr.getWidth() * (float)(ms / (secs * 1000));
        g.setColour(th::line);
        g.fillRect(x, pr.getY(), 1.0f, pr.getHeight());
        if (!small) { g.setColour(th::dim); g.drawText(String((int)ms) + " ms", (int)x - 25, (int)pr.getBottom() + 1, 50, 12, Justification::centred, false); }
    }
    g.setColour(th::line);
    g.fillRect(pr.getX(), cy, pr.getWidth(), 1.0f);
    // the wave
    g.setColour(th::kick.withAlpha(0.85f));
    for (size_t i = 0; i < hi.size(); ++i) {
        float x = pr.getX() + (float)i * pr.getWidth() / (float)hi.size();
        g.fillRect(x, cy - hi[i] * amp, jmax(1.0f, pr.getWidth() / (float)hi.size()), jmax(1.0f, (hi[i] - lo[i]) * amp));
    }
    // the level's curve and the pitch (log Hz: 20 at the foot, 2000 at the top)
    Path ap, pp;
    for (int i = 0; i <= (int)pr.getWidth(); i += 2) {
        double t = secs * i / pr.getWidth();
        float x = pr.getX() + (float)i;
        float ya = cy - (float)lbx::Kick::ampAt(k, t) * amp * k.level * 1.1f;
        double f = jlimit(20.0, 2000.0, lbx::Kick::pitchAt(k, t));
        float yp = pr.getBottom() - pr.getHeight() * (float)(std::log(f / 20.0) / std::log(100.0));
        if (i == 0) { ap.startNewSubPath(x, ya); pp.startNewSubPath(x, yp); } else { ap.lineTo(x, ya); pp.lineTo(x, yp); }
    }
    g.setColour(th::ink.withAlpha(0.7f));
    g.strokePath(ap, PathStrokeType(1.4f), AffineTransform());
    g.setColour(th::snare);
    g.strokePath(pp, PathStrokeType(2.0f));
    if (!small) {
        g.setFont(th::font(11, 1));
        for (double f : {20.0, 50.0, 100.0, 200.0, 500.0, 2000.0}) {
            float y = pr.getBottom() - pr.getHeight() * (float)(std::log(f / 20.0) / std::log(100.0));
            g.setColour(th::snare.withAlpha(0.7f));
            g.drawText(hz(f), (int)pr.getRight() + 3, (int)y - 6, 30, 12, Justification::centredLeft, false);
        }
        g.setFont(th::font(12, 2));
        g.setColour(th::snare);
        g.drawText("PITCH  " + hz(lbx::Kick::pitchAt(k, 0)) + " Hz > " + hz(k.tune) + " Hz", pr.reduced(6, 4), Justification::topRight, false);
        g.setColour(th::ink.withAlpha(0.8f));
        g.drawText("LEVEL", pr.reduced(6, 18), Justification::topRight, false);
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        g.drawText("CLICK: HEAR IT", pr.reduced(6, 4), Justification::bottomRight, false);
    }
}
void KickPreview::mouseDown(const MouseEvent&) { proc.engine.audition.store(0); }

// ---- the distortion ----

int64 ShaperCurve::signature() {
    int64 h = sig(proc, {"k_drive", "k_disto", "k_type", "k_tone", "k_wtab", "k_wpos", "k_wscan"});
    if (auto* p = getParentComponent()) p->repaint();   // (the type buttons beside it)
    return h;
}
void ShaperCurve::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto k = proc.currentKick();
    lbx::Kick kk;
    kk.prepare(48000);
    kk.setParams(k);
    auto a = r.reduced(10);
    float half = jmin(a.getWidth() * 0.24f, a.getHeight() * 0.5f) - 2;   // a square curve, the sine beside it
    // left: the curve, out against in (-1..1 each way)
    auto c = Rectangle<float>(a.getX(), a.getY(), half * 2, half * 2).withCentre({a.getX() + half + 2, a.getCentreY()});
    g.setColour(th::line);
    g.fillRect(c.getCentreX(), c.getY(), 1.0f, c.getHeight());
    g.fillRect(c.getX(), c.getCentreY(), c.getWidth(), 1.0f);
    g.drawLine(c.getX(), c.getBottom(), c.getRight(), c.getY(), 1.0f);
    Path p;
    for (int i = 0; i <= 200; ++i) {
        double x = -1.0 + 2.0 * i / 200.0;
        float y = (float)jlimit(-1.1, 1.1, kk.transfer(x));
        float px = c.getX() + c.getWidth() * (float)i / 200.0f, py = c.getCentreY() - y * c.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
    }
    g.setColour(th::kick);
    g.strokePath(p, PathStrokeType(2.2f));
    g.setColour(th::dim);
    g.setFont(th::font(11, 1));
    g.drawText("IN", c.withTrimmedTop(c.getHeight() - 14), Justification::bottomRight, false);
    g.drawText("OUT", c.withHeight(14), Justification::topLeft, false);
    // right: a sine through it, in grey, out in red
    auto w = Rectangle<float>(c.getRight() + 14, a.getY(), a.getRight() - c.getRight() - 14, a.getHeight());
    if (w.getWidth() < 30) return;
    g.setColour(th::line);
    g.fillRect(w.getX(), w.getCentreY(), w.getWidth(), 1.0f);
    Path in, out;
    for (int i = 0; i <= 160; ++i) {
        double ph = i / 160.0, x = 0.9 * std::sin(2 * 3.14159265358979 * ph);
        float px = w.getX() + w.getWidth() * (float)ph;
        float yi = w.getCentreY() - (float)x * w.getHeight() * 0.45f, yo = w.getCentreY() - (float)jlimit(-1.1, 1.1, kk.transfer(x)) * w.getHeight() * 0.45f;
        if (i == 0) { in.startNewSubPath(px, yi); out.startNewSubPath(px, yo); } else { in.lineTo(px, yi); out.lineTo(px, yo); }
    }
    g.setColour(th::dim);
    g.strokePath(in, PathStrokeType(1.2f));
    g.setColour(th::kick);
    g.strokePath(out, PathStrokeType(2.0f));
    g.setColour(th::dim);
    g.drawText("A SINE THROUGH IT", w.withHeight(14), Justification::topLeft, false);
    if (k.wtTable > 0) {   // the wavetable in TYPE's place: its table and curve
        int i = jlimit(0, lbx::WT_CURVES - 1, (int)std::lround(k.wtPos));
        g.setColour(th::kick);
        g.drawText(String("WT ") + lbx::wtTableName(k.wtTable - 1) + " " + lbx::wtCurveName((k.wtTable - 1) * lbx::WT_CURVES + i),
                   w.withTrimmedTop(w.getHeight() - 14), Justification::bottomLeft, false);
    }
}

// ---- the WAVETABLE ----

int64 WaveTableView::signature() { return sig(proc, {"k_drive", "k_disto", "k_wtab", "k_wpos", "k_wscan", "k_dropms"}); }
Rectangle<float> WaveTableView::cell(int i) const {
    auto r = getLocalBounds().toFloat().reduced(8);
    float s = jmin(r.getHeight(), r.getWidth() * 0.5f) / 3.0f;
    return {r.getX() + (float)(i % 3) * s, r.getY() + (float)(i / 3) * s, s - 4, s - 4};
}
void WaveTableView::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto k = proc.currentKick();
    bool off = k.wtTable <= 0;
    int t = off ? 0 : k.wtTable - 1;
    lbx::KickParams q = k;
    q.wtTable = t + 1;
    lbx::Kick kk;
    kk.prepare(48000);
    kk.setParams(q);
    double pos = jlimit(0.0, 8.0, (double)k.wtPos), hit = lbx::Kick::wtPlace(q, 0.0);
    auto curve = [&](Rectangle<float> c, double pl, Colour col, float th0) {
        Path p;
        for (int i = 0; i <= 120; ++i) {
            double x = -1.0 + 2.0 * i / 120.0;
            float y = (float)jlimit(-1.1, 1.1, kk.transferAt(x, pl));
            float px = c.getX() + c.getWidth() * (float)i / 120.0f, py = c.getCentreY() - y * c.getHeight() * 0.45f;
            if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
        }
        g.setColour(col);
        g.strokePath(p, PathStrokeType(th0));
    };
    // left: the nine, the two blended lit as much as each is heard
    int i0 = jmin((int)pos, 7);
    double w = pos - i0;
    for (int i = 0; i < 9; ++i) {
        auto c = cell(i);
        float lit = i == i0 ? (float)(1.0 - w) : i == i0 + 1 ? (float)w : 0.0f;
        g.setColour(th::panel2);
        g.fillRoundedRectangle(c, 4);
        g.setColour(lit > 0.02f ? th::kick.withAlpha(0.35f + 0.65f * lit) : th::line);
        g.drawRoundedRectangle(c, 4, lit > 0.02f ? 2.0f : 1.0f);
        g.setColour(th::line);
        g.fillRect(c.getX() + 3, c.getCentreY(), c.getWidth() - 6, 1.0f);
        curve(c.reduced(4, 10), i, off ? th::dim : lit > 0.02f ? th::kick : th::ink.withAlpha(0.6f), 1.4f);
        g.setColour(th::dim);
        g.setFont(th::font(10, 1));
        g.drawText(lbx::wtCurveName(t * lbx::WT_CURVES + i), c.reduced(3, 1), Justification::bottomLeft, false);
    }
    // right: the curve now, big; the curve at the hit dimmed (SCAN)
    auto c0 = cell(2);
    auto b = Rectangle<float>(c0.getRight() + 14, r.getY() + 8, r.getRight() - c0.getRight() - 22, r.getHeight() - 16);
    g.setColour(th::line);
    g.fillRect(b.getCentreX(), b.getY() + 16, 1.0f, b.getHeight() - 32);
    g.fillRect(b.getX(), b.getCentreY(), b.getWidth(), 1.0f);
    auto bc = b.reduced(4, 18);
    if (std::fabs(hit - pos) > 0.01) curve(bc, hit, th::kick.withAlpha(0.35f), 1.6f);
    curve(bc, pos, off ? th::dim : th::kick, 2.6f);
    g.setFont(th::font(13, 2));
    g.setColour(off ? th::dim : th::kick);
    String name = lbx::wtCurveName(t * lbx::WT_CURVES + i0);
    if (w > 0.05) name += String(" > ") + lbx::wtCurveName(t * lbx::WT_CURVES + i0 + 1);
    g.drawText(off ? String("OFF: DISTO'S TYPE PLAYS") : String(lbx::wtTableName(t)) + "  " + name, b.withHeight(16), Justification::topLeft, false);
    g.setColour(th::dim);
    g.setFont(th::font(11, 1));
    g.drawText(std::fabs(hit - pos) > 0.01 ? "FAINT: THE CURVE AT THE HIT (SCAN)" : "AT DISTO'S DRIVE", b.withTrimmedTop(b.getHeight() - 14),
               Justification::bottomLeft, false);
}
void WaveTableView::mouseDown(const MouseEvent& e) {
    for (int i = 0; i < 9; ++i)
        if (cell(i).contains(e.position)) {
            if (pnl::get(proc, "k_wtab") < 0.5f) pnl::set(proc, "k_wtab", 1.0f);
            pnl::set(proc, "k_wpos", (float)i);
            return;
        }
}

// ---- the SUB SPLIT ----

int64 SubCurve::signature() { return sig(proc, {"k_xsub"}); }
void SubCurve::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(22);
    freqGrid(g, r, 24);
    float x0 = pnl::get(proc, "k_xsub");
    bool off = x0 < 30;
    Path lo, hi;
    for (int i = 0; i <= (int)r.getWidth(); ++i) {
        double f = xf(r, r.getX() + (float)i);
        lbx::BiquadD l1; l1.lowpass(48000, off ? 30 : x0, 0.707);
        double dl = 2 * l1.magDb(f, 48000);
        double lin = std::pow(10.0, dl / 20.0), dh = 20 * std::log10(std::max(1e-6, std::abs(1.0 - lin)));
        float yl = r.getCentreY() - (float)jlimit(-24.0, 24.0, dl) / 24.0f * r.getHeight() * 0.5f;
        float yh = r.getCentreY() - (float)jlimit(-24.0, 24.0, dh) / 24.0f * r.getHeight() * 0.5f;
        if (i == 0) { lo.startNewSubPath(r.getX(), yl); hi.startNewSubPath(r.getX(), yh); } else { lo.lineTo(r.getX() + (float)i, yl); hi.lineTo(r.getX() + (float)i, yh); }
    }
    if (!off) {
        g.setColour(th::hat);
        g.strokePath(lo, PathStrokeType(2.0f));
        g.setColour(th::kick);
        g.strokePath(hi, PathStrokeType(2.0f));
        float x = fx(r, x0);
        g.setColour(th::ink);
        g.fillRect(x - 1, r.getY(), 2.0f, r.getHeight());
    }
    g.setFont(th::font(12, 2));
    g.setColour(off ? th::dim : th::ink);
    g.drawText(off ? String(r.getWidth() < 320 ? "OFF" : "OFF: ALL OF THE KICK THROUGH THE DISTORTION") : "SPLIT AT " + String((int)x0) + " Hz",
               r.reduced(6, 4), Justification::topLeft, false);
    if (!off) {
        bool narrow = r.getWidth() < 320;
        g.setColour(th::hat); g.drawText(narrow ? "LOWS: CLEAN" : "LOWS: ROUND IT, CLEAN", r.reduced(6, 4), Justification::bottomLeft, false);
        if (!narrow) { g.setColour(th::kick); g.drawText("THE REST: THROUGH IT", r.reduced(6, 4), Justification::bottomRight, false); }
    }
}
void SubCurve::mouseDrag(const MouseEvent& e) {
    auto r = getLocalBounds().toFloat().reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(22);
    double f = xf(r, e.position.x);
    pnl::set(proc, "k_xsub", f < 32 ? 0.0f : (float)jmin(200.0, f));
    repaint();
}

// ---- CROSS, DUCK, FILTER ----

int64 GainCurve::signature() {
    if (what == CROSS) return sig(proc, {"x_amt", "x_len", "x_ret", "x_on"}) + proc.engine.crossHits.load();
    if (what == DUCK) return sig(proc, {"duck", "duck_rel"});
    return sig(proc, {"b_filter", "b_reso", "d_filter"});
}
void GainCurve::paint(Graphics& g) {
    auto full = getLocalBounds().toFloat();
    if (what == FILTER) {
        auto r = full.reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(22);
        freqGrid(g, r, 24);
        float f = pnl::get(proc, "b_filter"), reso = pnl::get(proc, "b_reso"), a = std::abs(f);
        double hzc = f < 0 ? 20000.0 * std::pow(0.005, a) : 20.0 * std::pow(150.0, a), q = 0.6 + 5.0 * reso * reso;
        lbx::BiquadD bq;
        if (f < 0) bq.lowpass(48000, hzc, q); else bq.highpass(48000, hzc, q);
        Path p;
        for (int i = 0; i <= (int)r.getWidth(); ++i) {
            double fr = xf(r, r.getX() + (float)i), db = std::abs(f) < 0.02f ? 0.0 : bq.magDb(fr, 48000);
            float y = r.getCentreY() - (float)jlimit(-24.0, 24.0, db) / 24.0f * r.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath(r.getX(), y); else p.lineTo(r.getX() + (float)i, y);
        }
        g.setColour(th::accent);
        g.strokePath(p, PathStrokeType(2.2f));
        {   // DRUM FLT, the drums' (Q 0.8), in the hats' colour
            float df = pnl::get(proc, "d_filter"), da = std::abs(df);
            double dhz = df < 0 ? 20000.0 * std::pow(0.005, da) : 20.0 * std::pow(150.0, da);
            lbx::BiquadD dq;
            if (df < 0) dq.lowpass(48000, dhz, 0.8); else dq.highpass(48000, dhz, 0.8);
            Path d2;
            for (int i = 0; i <= (int)r.getWidth(); ++i) {
                double fr = xf(r, r.getX() + (float)i), db = da < 0.02f ? 0.0 : dq.magDb(fr, 48000);
                float y = r.getCentreY() - (float)jlimit(-24.0, 24.0, db) / 24.0f * r.getHeight() * 0.5f;
                if (i == 0) d2.startNewSubPath(r.getX(), y); else d2.lineTo(r.getX() + (float)i, y);
            }
            g.setColour(th::hat.withAlpha(0.85f));
            g.strokePath(d2, PathStrokeType(1.6f, PathStrokeType::curved), AffineTransform());
            g.setFont(th::font(12, 2));
            g.drawText("DRUMS: " + (da < 0.02f ? String("OPEN") : String(df < 0 ? "LOW PASS " : "HIGH PASS ") + hz(dhz) + " Hz"),
                       r.reduced(6, 20), Justification::topLeft, false);
            g.setColour(th::accent);
        }
        g.setFont(th::font(13, 2));
        g.drawText(String("BREAK: ") + (std::abs(f) < 0.02f ? String("OPEN") : String(f < 0 ? "LOW PASS " : "HIGH PASS ") + hz(hzc) + " Hz"), r.reduced(6, 4), Justification::topLeft, false);
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        g.drawText("DRAG: LEFT LOW PASS, RIGHT HIGH PASS", r.reduced(6, 4), Justification::topRight, false);
        return;
    }
    auto r = full.reduced(10, 8).withTrimmedBottom(14);
    g.setColour(th::bg);
    g.fillRoundedRectangle(r.expanded(4), 5);
    double span = what == CROSS ? 0.3 : 0.6;   // seconds shown
    g.setFont(th::font(11, 1));
    for (double ms = 0; ms <= span * 1000; ms += what == CROSS ? 50 : 100) {
        float x = r.getX() + r.getWidth() * (float)(ms / (span * 1000));
        g.setColour(th::line);
        g.fillRect(x, r.getY(), 1.0f, r.getHeight());
        g.setColour(th::dim);
        g.drawText(String((int)ms) + " ms", (int)x - 25, (int)r.getBottom() + 1, 50, 12, Justification::centred, false);
    }
    auto gainAt = [&](double t) -> double {
        if (what == DUCK) {
            double d = pnl::get(proc, "duck"), rel = pnl::get(proc, "duck_rel") * 0.001;
            return 1.0 - 0.9 * d * std::exp(-t / rel);
        }
        double amt = pnl::get(proc, "x_amt"), len = pnl::get(proc, "x_len"), ret = pnl::get(proc, "x_ret"), ms = t * 1000, lo = 1 - amt;
        if (ms < 1) return 1 - (1 - lo) * ms;
        if (ms < 1 + len) return lo;
        double q = (ms - 1 - len) / std::max(1.0, ret);
        if (q >= 1) return 1;
        return lo + (1 - lo) * q * q * (3 - 2 * q);
    };
    // what it acts on, under its curve: the kick (CROSS) or the break (DUCK), as it comes out
    if (what == CROSS) {
        auto k = proc.currentKick();
        Path w;
        for (int i = 0; i <= (int)r.getWidth(); ++i) {
            double t = span * i / r.getWidth();
            float a = (float)(lbx::Kick::ampAt(k, t) * gainAt(t));
            float y = r.getBottom() - a * r.getHeight() * 0.92f;
            if (i == 0) w.startNewSubPath(r.getX(), y); else w.lineTo(r.getX() + (float)i, y);
        }
        Path f = w; f.lineTo(r.getRight(), r.getBottom()); f.lineTo(r.getX(), r.getBottom()); f.closeSubPath();
        g.setColour(th::kick.withAlpha(0.25f));
        g.fillPath(f);
        g.setColour(th::snare);
        g.fillRect(r.getX(), r.getY(), 3.0f, r.getHeight());
        g.setFont(th::font(12, 2));
        g.drawText("THE SNARE", (int)r.getX() + 6, (int)r.getY() + 20, 90, 14, Justification::centredLeft, false);
    }
    Path p;
    for (int i = 0; i <= (int)r.getWidth(); ++i) {
        double t = span * i / r.getWidth();
        float y = r.getBottom() - (float)gainAt(t) * r.getHeight() * 0.92f;
        if (i == 0) p.startNewSubPath(r.getX(), y); else p.lineTo(r.getX() + (float)i, y);
    }
    g.setColour(what == CROSS ? th::kick : th::accent);
    g.strokePath(p, PathStrokeType(2.4f));
    g.setFont(th::font(13, 2));
    g.setColour(th::ink);
    if (what == CROSS) {
        int hits = proc.engine.crossHits.load();
        bool flash = hits != lastHits;
        lastHits = hits;
        g.drawText(pnl::get(proc, "x_amt") < 0.001f ? String("OFF: TURN AMOUNT UP") : "THE KICK UNDER A SNARE (" + String(lbx::crossOnName((int)pnl::get(proc, "x_on"))) + ")",
                   r.reduced(6, 4), Justification::topLeft, false);
        g.setColour(flash ? th::snare : th::dim);
        g.drawText("CROSSED " + String(hits), r.reduced(6, 4), Justification::topRight, false);
    } else {
        g.drawText("THE BREAK UNDER EACH KICK", r.reduced(6, 4), Justification::topLeft, false);
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        g.drawText("DRAG: DEPTH UP AND DOWN, RELEASE SIDEWAYS", r.reduced(6, 4), Justification::topRight, false);
    }
}
void GainCurve::mouseDrag(const MouseEvent& e) {
    auto r = getLocalBounds().toFloat().reduced(10, 8).withTrimmedBottom(14).withTrimmedLeft(what == FILTER ? 22.0f : 0.0f);
    float fx01 = jlimit(0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth()), fy01 = jlimit(0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
    if (what == FILTER) pnl::set(proc, "b_filter", fx01 * 2 - 1);
    else if (what == DUCK) { pnl::set(proc, "duck", (1 - fy01) / 0.9f); pnl::set(proc, "duck_rel", 10 + fx01 * 490); }
    else { pnl::set(proc, "x_amt", 1 - fy01); pnl::set(proc, "x_len", jmax(2.0f, fx01 * 300 - 1)); }
    repaint();
}

// ---- the kick over time; its harmonics ----

int64 TimeCurve::signature() { return sig(proc, {"k_tail", "k_tailat", "k_denv", "k_denvms", "k_decay", "k_attack", "k_drive"}); }
double TimeCurve::span() const { return jlimit(0.2, 2.5, (double)pnl::get(proc, "k_decay") * 0.0016 + 0.08); }
void TimeCurve::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto a = r.reduced(6, 5).withTrimmedBottom(12);
    auto k = proc.currentKick();
    double T = span(), at = k.tailAtMs * 0.001;
    float xa = a.getX() + a.getWidth() * (float)jlimit(0.0, 1.0, at / T);
    // the tail's region, coloured by its mode
    static const char* TN[4] = {"CLASSIC", "CLEAN", "DIRTY", "CHOP"};
    Colour tc = k.tailMode == lbx::TM_CLEAN ? th::hat : k.tailMode == lbx::TM_DIRTY ? th::kick : k.tailMode == lbx::TM_CHOP ? th::snare : th::line;
    if (k.tailMode != lbx::TM_CLASSIC) { g.setColour(tc.withAlpha(0.12f)); g.fillRect(xa, a.getY(), a.getRight() - xa, a.getHeight()); }
    g.setColour(tc);
    g.fillRect(xa - 1, a.getY(), 2.0f, a.getHeight());
    // the level as heard (CHOP's cut on it), the drive's factor (up to 3x at the top)
    Path lv, dr;
    double dmax = 1;
    for (int i = 0; i <= 64; ++i) dmax = jmax(dmax, lbx::Kick::driveAt(k, T * i / 64));
    for (int i = 0; i <= (int)a.getWidth(); i += 2) {
        double t = T * i / a.getWidth();
        float x = a.getX() + (float)i;
        float yl = a.getBottom() - (float)(lbx::Kick::ampAt(k, t) * lbx::Kick::chopAt(k, t)) * a.getHeight() * 0.92f;
        float yd = a.getBottom() - (float)(lbx::Kick::driveAt(k, t) / dmax) * a.getHeight() * 0.92f;
        if (i == 0) { lv.startNewSubPath(x, yl); dr.startNewSubPath(x, yd); } else { lv.lineTo(x, yl); dr.lineTo(x, yd); }
    }
    g.setColour(th::ink.withAlpha(0.85f));
    g.strokePath(lv, PathStrokeType(1.8f));
    bool driveMoves = std::abs(k.denvDepth) > 0.001f || k.tailMode == lbx::TM_DIRTY;
    if (driveMoves) { g.setColour(th::kick); g.strokePath(dr, PathStrokeType(1.8f)); }
    g.setFont(th::font(11, 2));
    g.setColour(tc == th::line ? th::dim : tc);
    g.drawText(String(TN[k.tailMode & 3]) + " FROM " + String((int)k.tailAtMs) + " ms", (int)xa + 4, (int)a.getY() + 2, 160, 12, Justification::centredLeft, false);
    g.setColour(th::ink.withAlpha(0.8f));
    g.drawText("LEVEL", a.reduced(4, 2), Justification::topRight, false);
    if (driveMoves) { g.setColour(th::kick); g.drawText("DRIVE x" + String(dmax, 1), a.reduced(4, 14), Justification::topRight, false); }
    g.setColour(th::dim);
    g.setFont(th::font(10, 1));
    g.drawText("0", (int)a.getX(), (int)a.getBottom() + 1, 20, 10, Justification::centredLeft, false);
    g.drawText(String((int)(T * 1000)) + " ms", (int)a.getRight() - 50, (int)a.getBottom() + 1, 50, 10, Justification::centredRight, false);
}
void TimeCurve::mouseDrag(const MouseEvent& e) {
    auto a = getLocalBounds().toFloat().reduced(6, 5).withTrimmedBottom(12);
    pnl::set(proc, "k_tailat", (float)(span() * 1000 * jlimit(0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth())));
    repaint();
}

int64 HarmBars::signature() { return sig(proc, {"k_h2", "k_h3", "k_h4", "k_h5"}); }
void HarmBars::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto a = r.reduced(6, 6).withTrimmedBottom(12);
    float cy = a.getCentreY(), bw = a.getWidth() / 5;
    g.setColour(th::line);
    g.fillRect(a.getX(), cy, a.getWidth(), 1.0f);
    g.setFont(th::font(10, 2));
    for (int n = 1; n <= 5; ++n) {
        float v = n == 1 ? 1.0f : pnl::get(proc, ("k_h" + String(n)).toRawUTF8());
        auto b = Rectangle<float>(a.getX() + (float)(n - 1) * bw + bw * 0.2f, 0, bw * 0.6f, 0);
        float h = std::abs(v) * a.getHeight() * 0.5f;
        b = v >= 0 ? b.withY(cy - h).withHeight(h) : b.withY(cy).withHeight(h);
        g.setColour(n == 1 ? th::ink.withAlpha(0.5f) : v >= 0 ? th::kick : th::hat);
        g.fillRoundedRectangle(b, 2);
        g.setColour(th::dim);
        g.drawText(n == 1 ? String("1") : String(n), (int)(a.getX() + (float)(n - 1) * bw), (int)a.getBottom() + 1, (int)bw, 10, Justification::centred, false);
    }
}
void HarmBars::mouseDrag(const MouseEvent& e) {
    auto a = getLocalBounds().toFloat().reduced(6, 6).withTrimmedBottom(12);
    int n = 1 + (int)((e.position.x - a.getX()) / (a.getWidth() / 5));
    if (n < 2 || n > 5) return;
    pnl::set(proc, ("k_h" + String(n)).toRawUTF8(), jlimit(-1.0f, 1.0f, (a.getCentreY() - e.position.y) / (a.getHeight() * 0.5f)));
    repaint();
}

// ---- the master ----

void MasterView::timerCallback() {
    lufs.push_back(proc.lufsS.load());
    gr.push_back(Decibels::gainToDecibels(jmax(1e-3f, proc.engine.limitGain.load())));
    if (lufs.size() > 300) { lufs.erase(lufs.begin()); gr.erase(gr.begin()); }
    repaint();
}
void MasterView::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto a = r.reduced(10, 8).withTrimmedLeft(26).withTrimmedBottom(14).withTrimmedRight(110);
    auto yL = [&](float l) { return a.getBottom() - jlimit(0.0f, 1.0f, (l + 36.0f) / 36.0f) * a.getHeight(); };   // -36 .. 0 LUFS
    g.setFont(th::font(11, 1));
    for (int l = -36; l <= 0; l += 6) {
        g.setColour(th::line); g.fillRect(a.getX(), yL((float)l), a.getWidth(), 1.0f);
        g.setColour(th::dim); g.drawText(String(l), (int)a.getX() - 26, (int)yL((float)l) - 6, 22, 12, Justification::centredRight, false);
    }
    for (int s = 0; s <= 30; s += 5) {
        float x = a.getRight() - a.getWidth() * (float)s / 30.0f;
        g.setColour(th::dim);
        g.drawText(s ? "-" + String(s) + " s" : String("NOW"), (int)x - 20, (int)a.getBottom() + 1, 40, 12, Justification::centred, false);
    }
    float dx = a.getWidth() / 300.0f;
    float x0 = a.getRight() - dx * (float)lufs.size();
    // what the limiter took off: red from the top, 1 dB a tenth of the height
    for (size_t i = 0; i < gr.size(); ++i)
        if (gr[i] < -0.05f) {
            g.setColour(th::kick.withAlpha(0.8f));
            g.fillRect(x0 + dx * (float)i, a.getY(), dx + 0.5f, jmin(a.getHeight(), -gr[i] * a.getHeight() * 0.1f));
        }
    Path p;
    bool started = false;
    for (size_t i = 0; i < lufs.size(); ++i) {
        if (lufs[i] < -60) { started = false; continue; }
        float x = x0 + dx * (float)i, y = yL(lufs[i]);
        if (!started) { p.startNewSubPath(x, y); started = true; } else p.lineTo(x, y);
    }
    g.setColour(th::accent);
    g.strokePath(p, PathStrokeType(2.0f));
    // the figures, large, at the right
    auto fig = getLocalBounds().toFloat().removeFromRight(104).reduced(4, 10);
    auto row = [&](const char* name, float v, const char* unit, Colour c) {
        g.setColour(th::dim); g.setFont(th::font(11, 1));
        g.drawText(name, fig.removeFromTop(13), Justification::centredLeft, false);
        g.setColour(c); g.setFont(th::font(22, 2));
        g.drawText(v > -98 ? String(v, 1) + " " + unit : String("-"), fig.removeFromTop(26), Justification::centredLeft, false);
        fig.removeFromTop(4);
    };
    float tp = proc.lufsTP.load(), lg = Decibels::gainToDecibels(jmax(1e-3f, proc.engine.limitGain.load()));
    row("SHORT-TERM", proc.lufsS.load(), "LUFS", th::accent);
    row("INTEGRATED", proc.lufsI.load(), "LUFS", th::ink);
    row("TRUE PEAK", tp, "dBTP", tp > -0.1f ? th::kick : th::ink);
    row("LIMITER", lg, "dB", lg < -0.05f ? th::kick : th::dim);
}

// ---- SCULPT ----

int64 SculptView::signature() {
    auto k = proc.currentKick();
    int64 h = 1469598103934665603LL;
    auto* b = reinterpret_cast<const uint8*>(&k);
    for (size_t i = 0; i < sizeof k; ++i) h = (h ^ b[i]) * 1099511628211LL;
    return h ^ (int64)(pointer_sized_int)proc.sampleAt(0);
}
void SculptView::mouseDrag(const MouseEvent& e) {
    auto a = bandsArea();
    if (!a.contains(e.position) && !e.mouseWasDraggedSinceMouseDown()) return;
    pnl::set(proc, "k_mbsplit", (float)jlimit(40.0, 800.0, xf(a, jlimit(a.getX(), a.getRight(), e.position.x))));
}
void SculptView::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    int64 sg = signature() + getWidth();
    auto ba = bandsArea();
    auto wa = r.reduced(8, 6).withTrimmedRight(ba.getWidth() + 14).withTrimmedTop(16);
    const double secs = 0.08;
    if (sg != rendered) {   // the kick rendered twice: as set, and without the three stages
        rendered = sg;
        auto k = proc.currentKick();
        auto plain = k;
        plain.scream = 0; plain.wreck = lbx::WR_OFF; plain.mbLow = plain.mbMid = plain.mbHigh = 0; plain.grit = plain.synth = 0;
        int W = jmax(1, (int)wa.getWidth());
        for (int pass = 0; pass < 2; ++pass) {
            lbx::Kick kick;
            kick.prepare(48000);
            kick.setParams(pass ? k : plain);
            kick.setSample(proc.sampleAt(0));
            kick.trigger(0.9f);
            std::vector<float> x((size_t)(secs * 48000), 0.0f);
            kick.render(x.data(), (int)x.size());
            auto& out = pass ? with : without;
            out.assign((size_t)W * 2, 0.0f);
            for (int i = 0; i < W; ++i) {
                size_t a = x.size() * (size_t)i / (size_t)W, z = jmax(a + 1, x.size() * (size_t)(i + 1) / (size_t)W);
                float mn = 0, mx = 0;
                for (size_t j = a; j < z && j < x.size(); ++j) { mn = jmin(mn, x[j]); mx = jmax(mx, x[j]); }
                out[(size_t)i * 2] = mn; out[(size_t)i * 2 + 1] = mx;
            }
        }
    }
    g.setFont(th::font(11, 1));
    g.setColour(th::dim);
    g.drawText("THE FIRST 80 MS  -  GREY: WITHOUT THIS WINDOW", (int)wa.getX(), (int)r.getY() + 3, (int)wa.getWidth(), 14, Justification::centredLeft, false);
    float cy = wa.getCentreY(), amp = wa.getHeight() * 0.48f;
    g.setColour(th::line);
    g.drawHorizontalLine((int)cy, wa.getX(), wa.getRight());
    for (int pass = 0; pass < 2; ++pass) {
        const auto& v = pass ? with : without;
        g.setColour(pass ? th::kick.withAlpha(0.85f) : th::dim.withAlpha(0.45f));
        for (int i = 0; i < (int)v.size() / 2; ++i) {
            float mn = jlimit(-1.2f, 1.2f, v[(size_t)i * 2]), mx = jlimit(-1.2f, 1.2f, v[(size_t)i * 2 + 1]);
            g.fillRect(wa.getX() + (float)i, cy - mx * amp, 1.0f, jmax(1.0f, (mx - mn) * amp));
        }
    }
    // MB DRIVE's bands
    g.setColour(th::panel2);
    g.fillRoundedRectangle(ba, 4);
    float sp = pnl::get(proc, "k_mbsplit"), d[3] = {pnl::get(proc, "k_mbl"), pnl::get(proc, "k_mbm"), pnl::get(proc, "k_mbh")};
    float xs[4] = {ba.getX(), fx(ba, sp), fx(ba, jmin(20000.0f, sp * 5.0f)), ba.getRight()};
    static const char* BN[3] = {"LOW", "MID", "HIGH"};
    const Colour bc[3] = {th::hat, th::snare, th::clap};
    for (int i = 0; i < 3; ++i) {
        float h = (ba.getHeight() - 16) * (0.06f + 0.94f * d[i]);
        g.setColour(bc[i].withAlpha(d[i] > 0 ? 0.75f : 0.18f));
        g.fillRect(xs[i] + 1, ba.getBottom() - h, xs[i + 1] - xs[i] - 2, h);
        g.setColour(d[i] > 0.5f ? th::bg : th::ink);
        g.drawText(BN[i], (int)xs[i], (int)ba.getBottom() - 16, (int)(xs[i + 1] - xs[i]), 14, Justification::centred, false);
    }
    g.setColour(th::accent);
    g.fillRect(xs[1] - 1, ba.getY(), 2.0f, ba.getHeight());
    g.setColour(th::dim);
    g.drawText("MB DRIVE  -  SPLIT " + String(roundToInt(sp)) + " HZ (DRAG)", (int)ba.getX(), (int)r.getY() + 3, (int)ba.getWidth(), 14,
               Justification::centredLeft, false);
}

// ---- the FX chain ----

String fxValueText(int type, int k, float v) {
    auto pc = [](float x) { return String(roundToInt(x * 100)) + " %"; };
    auto hz = [](float f) { return f >= 1000 ? String(f / 1000.0f, f >= 10000 ? 0 : 1) + " kHz" : String(roundToInt(f)) + " Hz"; };
    switch (type) {
    case lbx::FX_REVERB: return k == 0 ? String(lbx::reverbSecs(v), 1) + " s" : k == 1 ? pc(v) : String(roundToInt(v * 100)) + " ms";
    case lbx::FX_DELAY: return k == 0 ? String(lbx::delayName(v)) : k == 1 ? pc(v * 0.92f) : hz(800.0f * std::pow(20.0f, v));
    case lbx::FX_FILTER: return k == 0 ? hz(lbx::filterHz(v)) : pc(v);
    case lbx::FX_PHASER: case lbx::FX_CHORUS: return k == 0 ? String(lbx::modHz(v), 2) + " Hz" : pc(v);
    case lbx::FX_COMP: return k == 0 ? String(lbx::compThreshDb(v), 1) + " dB" : k == 1 ? String(lbx::compRatio(v), 1) + ":1" : String(roundToInt(lbx::compReleaseMs(v))) + " ms";
    default: return "-";
    }
}
static lbx::FxSlot slotOf(Processor& p, int s) {
    String id = "fx" + String(s + 1);
    lbx::FxSlot f;
    f.type = (int)pnl::get(p, (id + "_type").toRawUTF8()); f.target = (int)pnl::get(p, (id + "_tgt").toRawUTF8());
    f.a = pnl::get(p, (id + "_a").toRawUTF8()); f.b = pnl::get(p, (id + "_b").toRawUTF8());
    f.c = pnl::get(p, (id + "_c").toRawUTF8()); f.mix = pnl::get(p, (id + "_mix").toRawUTF8());
    return f;
}
int64 FxPic::signature() {
    auto f = slotOf(proc, s);
    int64 h = 1469598103934665603LL;
    auto* b = reinterpret_cast<const uint8*>(&f);
    for (size_t i = 0; i < sizeof f; ++i) h = (h ^ b[i]) * 1099511628211LL;
    return h + (int64)(proc.engine.tempoNow.load() * 10);
}
void FxPic::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto f = slotOf(proc, s);
    auto a = r.reduced(8, 8).withTrimmedBottom(10);
    g.setFont(th::font(10, 1));
    Colour c = th::accent.withAlpha(f.mix > 0 ? 1.0f : 0.4f);
    Path pth;
    switch (f.type) {
    case lbx::FX_REVERB: {   // the level after an impulse, in dB, over 1.2 x its decay
        double t60 = lbx::reverbSecs(f.a), span = t60 * 1.2, pre = f.c * 0.1;
        g.setColour(th::line);
        for (int db = -20; db >= -60; db -= 20) { float y = a.getY() + a.getHeight() * (float)(-db / 70.0); g.drawHorizontalLine((int)y, a.getX(), a.getRight()); }
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            double t = span * x / a.getWidth(), db = t < pre ? -70 : -60.0 * (t - pre) / t60;
            float y = a.getY() + a.getHeight() * (float)jlimit(0.0, 1.0, -db / 70.0);
            if (x == 0) pth.startNewSubPath(a.getX(), y); else pth.lineTo(a.getX() + (float)x, y);
        }
        g.setColour(c); g.strokePath(pth, PathStrokeType(2));
        {   // DAMP: the highs (blue) die sooner than the whole
            Path hp;
            double t60h = t60 * (1.0 - 0.75 * f.b);
            for (int x = 0; x <= (int)a.getWidth(); ++x) {
                double t = span * x / a.getWidth(), db = t < pre ? -70 : -60.0 * (t - pre) / t60h;
                float y = a.getY() + a.getHeight() * (float)jlimit(0.0, 1.0, -db / 70.0);
                if (x == 0) hp.startNewSubPath(a.getX(), y); else hp.lineTo(a.getX() + (float)x, y);
            }
            g.setColour(th::hat);
            g.strokePath(hp, PathStrokeType(1.5f));
            g.drawText("HIGHS", a.toNearestInt().withTrimmedTop(14), Justification::topRight, false);
        }
        g.setColour(th::dim);
        g.drawText("-60 DB AT " + String(t60, 1) + " S", a.toNearestInt(), Justification::topRight, false);
        break;
    }
    case lbx::FX_DELAY: {   // the echoes over two bars: the left above the line, the right below
        double bpm = jmax(40.0f, proc.engine.tempoNow.load()), s16 = 60.0 / bpm / 4.0, d = lbx::delay16(f.a) * s16, span = 32 * s16;
        float cy = a.getCentreY(), fb = 0.92f * f.b, lv = 1;
        g.setColour(th::line);
        g.drawHorizontalLine((int)cy, a.getX(), a.getRight());
        for (int b = 0; b <= 32; b += 4) g.drawVerticalLine((int)(a.getX() + a.getWidth() * b / 32.0f), a.getY(), a.getBottom());
        for (int e = 1; e * d < span && lv > 0.01f; ++e) {
            float x = a.getX() + a.getWidth() * (float)(e * d / span), h = a.getHeight() * 0.48f * lv;
            g.setColour(c);
            if (e % 2) g.fillRect(x - 1.5f, cy - h, 3.0f, h); else g.fillRect(x - 1.5f, cy, 3.0f, h);
            lv *= fb;
        }
        g.setColour(th::dim);
        g.drawText(String("L"), a.toNearestInt(), Justification::topLeft, false);
        g.drawText(String("R"), a.toNearestInt(), Justification::bottomLeft, false);
        break;
    }
    case lbx::FX_FILTER: {   // the 12 dB lowpass, and the range MOVE swings it over
        double fc = lbx::filterHz(f.a), q = 0.6 + 9.0 * f.b * f.b, mv = 3.0 * f.c;
        a = a.withTrimmedLeft(20);
        freqGrid(g, a, 24);
        g.setColour(th::fx.withAlpha(0.22f));   // where MOVE swings the cutoff
        float x0 = fx(a, jmax(20.0, fc / std::exp2(mv))), x1 = fx(a, jmin(20000.0, fc * std::exp2(mv)));
        g.fillRect(x0, a.getY(), jmax(2.0f, x1 - x0), a.getHeight());
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            double fr = xf(a, a.getX() + (float)x), w = fr / fc;
            double mag = 1.0 / std::sqrt((1 - w * w) * (1 - w * w) + (w / q) * (w / q)), db = 20 * std::log10(mag);
            float y = a.getCentreY() - (float)jlimit(-24.0, 24.0, db) / 24.0f * a.getHeight() * 0.5f;
            if (x == 0) pth.startNewSubPath(a.getX(), y); else pth.lineTo(a.getX() + (float)x, y);
        }
        g.setColour(c); g.strokePath(pth, PathStrokeType(2));
        break;
    }
    case lbx::FX_PHASER: case lbx::FX_CHORUS: {   // the sweep over four of its cycles, the sides apart
        bool ph = f.type == lbx::FX_PHASER;
        float off = ph ? 1.5707963f : 3.14159265f * f.c, dep = ph ? f.b : 0.05f + 0.95f * f.b;
        for (int side = 0; side < 2; ++side) {
            Path q;
            for (int x = 0; x <= (int)a.getWidth(); ++x) {
                float t = 4 * 6.2831853f * (float)x / a.getWidth(), v = std::sin(t + (side ? off : 0.0f)) * dep;
                float y = a.getCentreY() - v * a.getHeight() * 0.45f;
                if (x == 0) q.startNewSubPath(a.getX(), y); else q.lineTo(a.getX() + (float)x, y);
            }
            g.setColour(side ? th::hat : c);
            g.strokePath(q, PathStrokeType(2));
        }
        g.setColour(th::dim);
        g.drawText(String(lbx::modHz(f.a), 2) + " HZ", a.toNearestInt(), Justification::topRight, false);
        break;
    }
    case lbx::FX_COMP: {   // out against in, -60..0 dB, with the make-up
        float th = lbx::compThreshDb(f.a), ra = lbx::compRatio(f.b), mk = -0.5f * th * (1 - 1 / ra);
        auto px = [&](float db) { return a.getX() + a.getWidth() * (db + 60) / 60; };
        auto py = [&](float db) { return a.getBottom() - a.getHeight() * jlimit(0.0f, 1.0f, (db + 60) / 60); };
        g.setColour(th::line);
        g.drawLine(px(-60), py(-60), px(0), py(0), 1);
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            float in = -60 + 60 * (float)x / a.getWidth(), out = (in > th ? th + (in - th) / ra : in) + mk;
            if (x == 0) pth.startNewSubPath(px(in), py(out)); else pth.lineTo(px(in), py(out));
        }
        g.setColour(c); g.strokePath(pth, PathStrokeType(2));
        g.setColour(th::snare);
        g.drawVerticalLine((int)px(th), a.getY(), a.getBottom());
        break;
    }
    default:
        g.setColour(th::dim);
        g.setFont(th::font(14, 1));
        g.drawText("EMPTY  -  PICK AN EFFECT", a.toNearestInt(), Justification::centred, false);
    }
}

// ---- the BLACK KEYS ----

static Colour fnCol(int f) {
    using namespace lbx;
    if (f == PF_R8 || f == PF_R16 || f == PF_R32) return th::accent;
    if (f == PF_KIL || f == PF_X2 || f == PF_X4 || f == PF_TRI || f == PF_BLD) return th::kick;
    if (f == PF_BMX || f == PF_CHS || f == PF_SHR) return th::snare;
    if (f >= PF_RISE && f <= PF_BOOM) return th::fx;
    if (f >= PF_CRUSH && f <= PF_PUMP) return th::fx;
    if (f == PF_NONE) return th::dim;
    return th::hat;
}
// a filter's response (12 dB kinds, a peak) on a log axis, for the cards
static void respCurve(Graphics& g, Rectangle<float> r, std::function<double(double)> db, Colour c, float range = 24) {
    Path p;
    for (int x = 0; x <= (int)r.getWidth(); ++x) {
        double f = 20.0 * std::pow(1000.0, x / (double)r.getWidth());
        float y = r.getCentreY() - (float)jlimit(-(double)range, (double)range, db(f)) / range * r.getHeight() * 0.5f;
        if (x == 0) p.startNewSubPath(r.getX(), y); else p.lineTo(r.getX() + (float)x, y);
    }
    g.setColour(th::line);
    g.drawHorizontalLine((int)r.getCentreY(), r.getX(), r.getRight());
    g.setColour(c);
    g.strokePath(p, PathStrokeType(2));
}
static double lp12(double f, double fc, double q) { double w = f / fc; return 20 * std::log10(1.0 / std::sqrt((1 - w * w) * (1 - w * w) + (w / q) * (w / q))); }
static double hp12(double f, double fc, double q) { double w = f / fc; return 20 * std::log10(w * w / std::sqrt((1 - w * w) * (1 - w * w) + (w / q) * (w / q))); }
void drawPadFn(Graphics& g, Rectangle<float> r, int fn, Processor& p, bool on) {
    using namespace lbx;
    Colour c = fnCol(fn).withAlpha(on ? 1.0f : 0.75f);
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 4);
    auto a = r.reduced(6, 6);
    // a bar of 16ths: its beats as lines
    auto grid = [&](int steps) {
        g.setColour(th::line);
        for (int k = 0; k <= steps; k += 4) g.drawVerticalLine((int)(a.getX() + a.getWidth() * k / steps), a.getY(), a.getBottom());
    };
    auto ticks = [&](double every16, int steps, float h = 0.7f) {   // hits every N 16ths over `steps`
        grid(steps);
        g.setColour(c);
        for (double t = 0; t < steps - 1e-9; t += every16) {
            float x = a.getX() + a.getWidth() * (float)(t / steps);
            g.fillRect(x, a.getBottom() - a.getHeight() * h, 2.0f, a.getHeight() * h);
        }
    };
    auto envelope = [&](std::function<float(double)> gain, int steps) {   // a gain over `steps` 16ths
        grid(steps);
        Path q;
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            float v = gain(steps * x / (double)a.getWidth());
            float y = a.getBottom() - a.getHeight() * v;
            if (x == 0) q.startNewSubPath(a.getX(), y); else q.lineTo(a.getX() + (float)x, y);
        }
        g.setColour(c); g.strokePath(q, PathStrokeType(2));
    };
    auto shape = [&](std::function<double(double)> f) {   // out against in
        Path q;
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            double in = -1 + 2.0 * x / a.getWidth(), out = f(in);
            float y = a.getCentreY() - (float)jlimit(-1.1, 1.1, out) * a.getHeight() * 0.45f;
            if (x == 0) q.startNewSubPath(a.getX(), y); else q.lineTo(a.getX() + (float)x, y);
        }
        g.setColour(th::line); g.drawLine(a.getX(), a.getBottom(), a.getRight(), a.getY(), 1);
        g.setColour(c); g.strokePath(q, PathStrokeType(2));
    };
    auto ramp = [&](std::function<double(double)> where, int steps) {   // where the break reads, step by step (a ramp: as recorded)
        grid(steps);
        Path q;
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            double t = steps * x / (double)a.getWidth(), w = where(t);
            float y = a.getBottom() - a.getHeight() * (float)jlimit(0.0, 1.0, w / steps);
            if (x == 0) q.startNewSubPath(a.getX(), y); else q.lineTo(a.getX() + (float)x, y);
        }
        g.setColour(th::dim.withAlpha(0.5f)); g.drawLine(a.getX(), a.getBottom(), a.getRight(), a.getY(), 1);
        g.setColour(c); g.strokePath(q, PathStrokeType(2));
    };
    float sw[AX_N], am[AX_N];
    for (int k = 0; k < AX_N; ++k) { sw[k] = p.engine.arpSweep[k].load(); am[k] = p.engine.arpAmt[k].load(); }
    double fsr = 48000.0;
    switch (fn) {
    case PF_R8: ticks(2, 16); break;
    case PF_R16: ticks(1, 16); break;
    case PF_R32: ticks(0.5, 16); break;
    case PF_REV: ramp([](double t) { double s = std::floor(t); return s + 1 - (t - s); }, 8); break;
    case PF_HLF: ramp([](double t) { return 2 + 0.5 * (t - 2) * (t > 2); }, 8); break;
    case PF_FRZ: ramp([](double t) { return t < 2 ? t : 2 + std::fmod(t - 2, 0.5); }, 8); break;
    case PF_VNL: envelope([](double t) { return t < 4 ? 0.85f : (float)std::max(0.0, 0.85 * (1.0 - (t - 4) / 4.0)); }, 16);   // the speed: down to a stop over a beat
        g.setColour(th::dim); g.drawText("SPEED", a.toNearestInt(), Justification::topRight, false); break;
    case PF_GAT: envelope([](double t) { return std::fmod(t, 1.0) < 0.5 ? 0.85f : 0.05f; }, 8); break;
    case PF_CHOP: envelope([](double t) { return std::fmod(t * 2, 2.0) < 1.0 ? 0.85f : 0.05f; }, 8); break;
    case PF_PUMP: envelope([](double t) { double b = std::fmod(t, 4.0) / 4.0; return 0.9f - 0.8f * (float)std::exp(-b / 0.22); }, 16); break;
    case PF_DUB: {   // a slice, its echoes 3/16 apart, side to side
        grid(16);
        float lv = 1;
        for (int e = 0; e < 6; ++e) {
            float x = a.getX() + a.getWidth() * (3.0f * e / 16.0f), h = a.getHeight() * 0.45f * lv;
            g.setColour(c);
            if (e % 2) g.fillRect(x, a.getCentreY(), 3.0f, h); else g.fillRect(x, a.getCentreY() - h, 3.0f, h);
            lv *= 0.55f;
        }
        break;
    }
    case PF_RND: {   // slices shuffled
        static const int S[8] = {5, 1, 7, 2, 6, 0, 3, 4};
        grid(8);
        g.setColour(c);
        for (int k = 0; k < 8; ++k) {
            float x0 = a.getX() + a.getWidth() * k / 8.0f, w = a.getWidth() / 8.0f;
            float y = a.getBottom() - a.getHeight() * (S[k] + 1) / 8.0f;
            g.drawLine(x0 + 2, y + a.getHeight() / 8.0f, x0 + w - 2, y, 2);
        }
        break;
    }
    case PF_KIL: case PF_X2: case PF_X4: case PF_TRI: {   // the kicks over a bar (KIL: none)
        grid(16);
        std::vector<double> hits;
        if (fn == PF_X2) for (int k = 0; k < 16; k += 2) hits.push_back(k);
        else if (fn == PF_X4) for (int k = 0; k < 16; ++k) hits.push_back(k);
        else if (fn == PF_TRI) for (double t = 0; t < 16; t += 4.0 / 3.0) hits.push_back(t);
        g.setColour(c);
        for (double t : hits) g.fillEllipse(a.getX() + a.getWidth() * (float)(t / 16) - 3, a.getCentreY() - 6, 9, 12);
        if (fn == PF_KIL) {
            static const char* OUT[KW_N] = {"THE KICKS OUT", "THE DRUMS OUT", "KICKS + DRUMS OUT"};
            int w = jlimit(0, KW_N - 1, (int)pnl::get(p, "kil_what"));
            g.setColour(th::kick.withAlpha(0.5f)); g.drawLine(a.getX(), a.getBottom(), a.getRight(), a.getY(), 3);
            g.setColour(th::ink); g.drawText(OUT[w], a.toNearestInt().removeFromTop(18), Justification::centred, false);
        }
        break;
    }
    case PF_KBR: {
        bool fade = (int)pnl::get(p, "kbr_mode") == 1;
        envelope([fade](double t) { return t < 4 ? 0.85f : fade ? (float)std::max(0.0, 0.85 - (t - 4) / 4 * 0.85) : 0.0f; }, 16);
        g.setColour(th::dim); g.drawText(fade ? "FADE" : "CUT", a.toNearestInt(), Justification::topRight, false);
        break;
    }
    case PF_BMX: {   // the break's kicks, snares, hats at BREAK MIX's levels
        const char* id[3] = {"bm_kick", "bm_snare", "bm_hat"};
        const Colour col[3] = {th::kick, th::snare, th::hat};
        for (int k = 0; k < 3; ++k) {
            float v = jlimit(0.0f, 1.0f, (pnl::get(p, id[k]) + 30.0f) / 42.0f);
            auto b = Rectangle<float>(a.getX() + a.getWidth() * k / 3.0f + 4, a.getBottom() - a.getHeight() * v, a.getWidth() / 3.0f - 8, a.getHeight() * v);
            g.setColour(col[k].withAlpha(on ? 1.0f : 0.6f)); g.fillRect(b);
        }
        break;
    }
    case PF_CHS: {   // CHAOS: some steps changed (its AMOUNT's share)
        float amt = jmax(0.4f, pnl::get(p, "c_amt"));
        for (int k = 0; k < 16; ++k) {
            uint32_t h = (uint32_t)k * 2654435761u ^ (uint32_t)pnl::get(p, "c_seed") * 40503u;
            bool ch = (float)((h >> 8) & 1023) / 1024.0f < amt;
            auto b = Rectangle<float>(a.getX() + a.getWidth() * k / 16.0f, a.getCentreY() - 8, a.getWidth() / 16.0f - 2, 16);
            g.setColour(ch ? c : th::panel2); g.fillRect(b);
        }
        break;
    }
    case PF_BLD: {   // the rolls faster, then the gap, the drop
        grid(16);
        g.setColour(c);
        for (double t = 0; t < 8; t += 2) g.fillRect(a.getX() + a.getWidth() * (float)(t / 16), a.getBottom() - a.getHeight() * 0.5f, 2.0f, a.getHeight() * 0.5f);
        for (double t = 8; t < 12; t += 1) g.fillRect(a.getX() + a.getWidth() * (float)(t / 16), a.getBottom() - a.getHeight() * 0.6f, 2.0f, a.getHeight() * 0.6f);
        for (double t = 12; t < 14; t += 0.5) g.fillRect(a.getX() + a.getWidth() * (float)(t / 16), a.getBottom() - a.getHeight() * 0.7f, 2.0f, a.getHeight() * 0.7f);
        g.setColour(th::kick); g.fillRect(a.getRight() - 3, a.getY(), 3.0f, a.getHeight());
        break;
    }
    case PF_SHR: {   // the bar's end filled
        int L = shredSteps((int)pnl::get(p, "shr_len"));
        grid(16);
        g.setColour(c.withAlpha(0.35f)); g.fillRect(a.getX() + a.getWidth() * (16 - L) / 16.0f, a.getY(), a.getWidth() * L / 16.0f, a.getHeight());
        g.setColour(c); g.drawText(shredName((int)pnl::get(p, "shr_move")), a.toNearestInt(), Justification::centredLeft, false);
        break;
    }
    case PF_RISE: case PF_DIVE: {   // where the sweep goes (faint, a bar held) and where it is now
        bool rise = fn == PF_RISE;
        auto at2 = [rise](double s2) { return rise ? 20.0 * std::pow(100.0, s2) : 20000.0 * std::pow(0.01, s2); };
        auto curve = [rise](double hz) { return [rise, hz](double f) { return rise ? hp12(f, hz, 1.4) : lp12(f, hz, 1.2); }; };
        respCurve(g, a, curve(at2(1.0)), th::dim.withAlpha(0.6f));
        respCurve(g, a, curve(at2(sw[rise ? AX_RISE : AX_DIVE])), c);
        g.setColour(th::dim); g.setFont(th::font(10, 1));
        g.drawText(rise ? "UP OVER A BAR HELD" : "DOWN OVER A BAR HELD", a.toNearestInt(), Justification::bottomRight, false);
        break;
    }
    case PF_RADIO: respCurve(g, a, [](double f) { double w = f / 1200.0, d = w - 1 / w; return 2 * 20 * std::log10(1.0 / std::sqrt(1 + d * d)); }, c); break;
    case PF_BOOM: respCurve(g, a, [](double f) { return 9.0 / (1 + std::pow(f / 110.0, 2)); }, c); break;
    case PF_JET: respCurve(g, a, [&](double f) { double d = 0.0005 + 0.0055 * (0.5 - 0.5 * std::cos(6.2831853 * sw[AX_JET])); return 20 * std::log10(std::fabs(1 + 0.5 * std::cos(6.2831853 * f * d)) + 1e-3); }, c, 12); break;
    case PF_PAN: {
        Path q, q2;
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            float t = 4 * 6.2831853f * x / a.getWidth(), v = 0.85f * std::sin(t);
            float yl = a.getCentreY() - a.getHeight() * 0.45f * (1 - std::max(0.0f, v)), yr = a.getCentreY() + a.getHeight() * 0.45f * (1 + std::min(0.0f, v));
            if (x == 0) { q.startNewSubPath(a.getX(), yl); q2.startNewSubPath(a.getX(), yr); } else { q.lineTo(a.getX() + (float)x, yl); q2.lineTo(a.getX() + (float)x, yr); }
        }
        g.setColour(c); g.strokePath(q, PathStrokeType(2)); g.setColour(th::hat); g.strokePath(q2, PathStrokeType(2));
        g.setColour(th::dim); g.drawText("L", a.toNearestInt(), Justification::topLeft, false); g.drawText("R", a.toNearestInt(), Justification::bottomLeft, false);
        break;
    }
    case PF_LOFI: respCurve(g, a, [](double f) { return hp12(f, 140, 0.707) + lp12(f, 3400, 0.9); }, c); break;
    case PF_CRUSH: shape([](double x) { const double q = 6; double u = x * q; return (u - std::sin(6.283185307179586 * u) / 6.283185307179586) / q; }); break;
    case PF_DIST: shape([](double x) { return 0.75 * std::tanh(5 * x) / 0.75; }); break;
    case PF_RING: {
        Path q;
        for (int x = 0; x <= (int)a.getWidth(); ++x) {
            float t = (float)x / a.getWidth(), v = std::sin(6.2831853f * 3 * t) * std::sin(6.2831853f * 17 * t);
            float y = a.getCentreY() - v * a.getHeight() * 0.45f;
            if (x == 0) q.startNewSubPath(a.getX(), y); else q.lineTo(a.getX() + (float)x, y);
        }
        g.setColour(c); g.strokePath(q, PathStrokeType(1.5f));
        break;
    }
    default:
        g.setColour(th::dim);
        g.drawText("NOTHING", a.toNearestInt(), Justification::centred, false);
    }
    ignoreUnused(fsr, am);
}

Rectangle<float> KeysView::card(int i) const {
    float w = getWidth() / 6.0f, h = getHeight() / 2.0f;
    return Rectangle<float>(w * (float)(i % 6), h * (float)(i / 6), w, h).reduced(4);
}
int KeysView::at(Point<float> q) const {
    for (int i = 0; i < Processor::kPads; ++i) if (card(i).contains(q)) return i;
    return -1;
}
int64 KeysView::signature() {
    int64 h = (int64)proc.engine.liveNow.load() * 31;
    for (int i = 0; i < Processor::kPads; ++i) h = h * 37 + proc.padFn[i].load() * 2 + (proc.padLatch[i] ? 1 : 0);
    for (int a2 = 0; a2 < lbx::AX_N; ++a2) h = h * 7 + (int64)(proc.engine.arpSweep[a2].load() * 200);
    return h + sig(proc, {"kbr_mode", "kil_what", "bm_kick", "bm_snare", "bm_hat", "c_amt", "c_seed", "shr_move", "shr_len", "r_start"}) + down;
}
void KeysView::paint(Graphics& g) {
    uint32_t live = proc.engine.liveNow.load();
    for (int i = 0; i < Processor::kPads; ++i) {
        int f = proc.padFn[i].load();
        bool on = f != lbx::PF_NONE && ((live & lbx::pfBit(f)) || proc.padIsOn(i) || (f == lbx::PF_BLD && proc.engine.buildNow.load() > 0));
        auto r = card(i);
        g.setColour(th::panel2);
        g.fillRoundedRectangle(r, 6);
        g.setColour(on ? fnCol(f) : th::line);
        g.drawRoundedRectangle(r, 6, on ? 2.5f : 1.0f);
        auto top = r.reduced(8, 4).removeFromTop(38);
        g.setColour(fnCol(f));
        g.setFont(th::font(20, 2));
        g.drawText(lbx::padShort(f), top.removeFromLeft(top.getWidth() * 0.5f).toNearestInt(), Justification::centredLeft, false);
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        g.drawText("KEY " + String(i + 1) + "  -  NOTE " + String(16 + i), top.toNearestInt(), Justification::centredRight, false);
        auto pic = r.reduced(8, 0).withTrimmedTop(42).withTrimmedBottom(26);
        drawPadFn(g, pic, f, proc, on);
        g.setColour(on ? th::ink : th::dim);
        g.setFont(th::font(12, 1));
        auto foot = r.reduced(10, 4).removeFromBottom(20);
        if (proc.padLatch[i]) {   // LATCH: a press on, a press off
            auto pill = foot.removeFromRight(46).reduced(0, 2);
            g.setColour(th::line); g.drawRoundedRectangle(pill, 8, 1);
            g.setColour(th::dim); g.setFont(th::font(10, 2)); g.drawText("LATCH", pill.toNearestInt(), Justification::centred, false);
            g.setFont(th::font(12, 1));
            g.setColour(on ? th::ink : th::dim);
        }
        g.drawText(lbx::padLong(f), foot.toNearestInt(), Justification::centredLeft, true);
    }
}
void KeysView::mouseDown(const MouseEvent& e) {
    int i = at(e.position);
    if (i < 0) return;
    if (e.mods.isPopupMenu()) { if (auto* m = findParentComponentOfClass<Main>()) m->padMenu(i); return; }
    down = i;
    proc.padSet(i, true);
}
void KeysView::mouseUp(const MouseEvent&) {
    if (down >= 0) proc.padSet(down, false);
    down = -1;
}

// ---- BUILD ----

int64 BuildView::signature() {
    return sig(proc, {"bld_bars", "bld_style", "bld_drums", "bld_gap", "bld_after"}) + proc.engine.buildNow.load() * 7919LL +
           (int64)(proc.engine.buildDone.load() * 400) * 104729LL;
}
void BuildView::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    static const int BB[3] = {1, 2, 4};
    int bars = BB[jlimit(0, 2, (int)pnl::get(proc, "bld_bars"))], style = (int)pnl::get(proc, "bld_style");
    int len = 16 * bars, gap = jmin(len - 1, lbx::buildGap16((int)pnl::get(proc, "bld_gap"))), body = len - gap;
    auto a = r.reduced(10, 8).withTrimmedTop(18).withTrimmedBottom(16);
    auto xs = [&](double st) { return a.getX() + a.getWidth() * (float)(st / (len + 4)); };   // 4 steps of the drop after
    g.setFont(th::font(11, 1));
    for (int b = 0; b <= bars; ++b) {
        g.setColour(th::line);
        g.drawVerticalLine((int)xs(16.0 * b), a.getY(), a.getBottom());
        if (b < bars) { g.setColour(th::dim); g.drawText("BAR " + String(b + 1), (int)xs(16.0 * b) + 4, (int)a.getBottom() + 2, 60, 12, Justification::centredLeft, false); }
    }
    // the rolls' parts
    if (style != lbx::BS_RISE) {
        struct Part { double from, to; const char* name; int div; };
        Part parts[3] = {{0, body * 0.5, "1/8", 2}, {body * 0.5, body * 0.75, "1/16", 1}, {body * 0.75, (double)body, "1/32", 0}};
        float band = a.getHeight() * 0.38f;
        for (auto& p2 : parts) {
            auto rr = Rectangle<float>(xs(p2.from), a.getBottom() - band, xs(p2.to) - xs(p2.from), band).reduced(1, 0);
            g.setColour(th::snare.withAlpha(0.22f + 0.2f * (2 - p2.div)));
            g.fillRect(rr);
            g.setColour(th::snare);
            double step = p2.div == 2 ? 2.0 : p2.div == 1 ? 1.0 : 0.5;
            for (double t = p2.from; t < p2.to - 1e-9; t += step) g.fillRect(xs(t), rr.getY() + 4, 1.5f, rr.getHeight() - 8);
            g.setColour(th::bg);
            g.setFont(th::font(12, 2));
            g.drawText(p2.name, rr.toNearestInt().withTrimmedTop(2), Justification::centredTop, false);
        }
    }
    // RISE: the highpass climbing 20 Hz - 2 kHz over the build
    if (style != lbx::BS_ROLLS) {
        Path pth;
        float top = a.getY() + 4, bot = a.getBottom() - a.getHeight() * 0.42f;
        pth.startNewSubPath(xs(0), bot);
        for (int i = 1; i <= 64; ++i) { double t = body * i / 64.0; pth.lineTo(xs(t), bot - (bot - top) * (float)(i / 64.0)); }
        g.setColour(th::fx);
        g.strokePath(pth, PathStrokeType(2));
        g.drawText("RISE", (int)xs(body * 0.5), (int)top, 60, 14, Justification::centredLeft, false);
    }
    // the GAP and the DROP
    if (gap > 0) {
        g.setColour(th::panel2);
        g.fillRect(Rectangle<float>(xs(body), a.getY(), xs(len) - xs(body), a.getHeight()));
        g.setColour(th::dim);
        g.drawText("GAP", Rectangle<float>(xs(body), a.getY(), jmax(30.0f, xs(len) - xs(body)), 14).toNearestInt(), Justification::centred, false);
    }
    g.setColour(th::kick);
    g.fillRect(xs(len) - 1, a.getY(), 3.0f, a.getHeight());
    g.setFont(th::font(14, 2));
    g.drawText("DROP", (int)xs(len) + 6, (int)a.getY(), 60, 18, Justification::centredLeft, false);
    // where it is
    int st = proc.engine.buildNow.load();
    g.setFont(th::font(12, 1));
    g.setColour(st ? th::accent : th::dim);
    g.drawText(st == 1 ? "ARMED: FROM THE NEXT BAR" : st == 2 ? "BUILDING" : st == 3 ? "THE GAP" : "PRESS BUILD, OR A BLD KEY (PLAYING)", (int)a.getX(),
               (int)r.getY() + 3, (int)a.getWidth(), 14, Justification::centredLeft, false);
    if (st >= 2) {
        float x = xs(proc.engine.buildDone.load() * len);
        g.setColour(th::accent);
        g.fillRect(x - 1, a.getY(), 2.0f, a.getHeight());
    }
}

// ---- CHAOS ----

// the settings as the engine reads them (AMOUNT 0: what the CHS key plays, 40 %)
static lbx::ChaosParams chaosParams(Processor& p) {
    lbx::ChaosParams c;
    c.amount = pnl::get(p, "c_amt"); c.rev = pnl::get(p, "c_rev"); c.rolls = pnl::get(p, "c_rolls");
    c.seed = (int)pnl::get(p, "c_seed"); c.evolve = (int)pnl::get(p, "c_evolve");
    c.target = (int)pnl::get(p, "c_target"); c.where = (int)pnl::get(p, "c_where");
    if (c.amount <= 0) c.amount = 0.4f;
    return c;
}
// each step of the break lane: its slice as the engine resolves it (the B. lanes: FOLLOW's or FIRST's slice of the role;
// -1 a HOLD or a REST), the lane it came from, and what CHAOS makes of it
struct ChCell { int base = -1, lane = lbx::L_BREAK; lbx::ChaosHit hit{-1, false, 1, 0}; };
static std::vector<ChCell> chaosPlan(const lbx::Pattern& P, const lbx::Break& b, const lbx::ChaosParams& c, uint32_t epoch) {
    int ns = b.slices(), bl = jmax(1, (int)P.len[lbx::L_BREAK]);
    std::vector<ChCell> out((size_t)bl);
    auto roleSlice = [&](uint8_t role, int loopSlice) {
        int first = -1, last = -1;
        for (int s = 0; s < ns; ++s) if (b.roles[(size_t)s] & role) { if (first < 0) first = s; last = s; }
        if (first < 0) return -1;
        if (P.pick == lbx::PK_FIRST) return first;
        for (int s = jmin(loopSlice, ns - 1); s >= 0; --s) if (b.roles[(size_t)s] & role) return s;
        return last;
    };
    static const int RL[3] = {lbx::L_BS, lbx::L_BK, lbx::L_BH};
    static const uint8_t RB[3] = {lbx::R_S, lbx::R_K, lbx::R_H};
    for (int st = 0; st < bl; ++st) {
        auto& cell = out[(size_t)st];
        int loopSlice = st % ns;
        for (int j = 0; j < 3 && cell.base < 0; ++j)
            if (P.at(RL[j], st).v) { cell.base = roleSlice(RB[j], loopSlice); if (cell.base >= 0) cell.lane = RL[j]; }
        if (cell.base < 0) {
            uint8_t v = P.at(lbx::L_BREAK, st).v;
            cell.base = v == lbx::BK_LOOP ? loopSlice : v >= lbx::BK_HOLD ? -1 : (v - lbx::BK_SLICE0) % ns;
        }
        if (cell.base >= 0) cell.hit = lbx::chaosAt(c, b.roles.data(), ns, cell.base, st, bl, epoch);
    }
    return out;
}

int64 ChaosView::signature() {
    int pi = proc.engine.patternNow.load();
    const auto& P = proc.model[pi];
    int64 h = sig(proc, {"c_amt", "c_rev", "c_rolls", "c_seed", "c_evolve", "c_target", "c_where", "c_mode", "b_index", "shr_move", "shr_every", "shr_len"});
    for (int l : {lbx::L_BREAK, lbx::L_BK, lbx::L_BS, lbx::L_BH})
        for (int k = 0; k < P.len[l]; ++k) h = (h ^ (P.s[l][k].v + 7 * P.s[l][k].flags + 31 * P.s[l][k].rat)) * 1099511628211LL;
    return h + pi * 31 + P.len[lbx::L_BREAK] * 7 + P.pick + (int64)(pointer_sized_int)proc.breakFor(pi) +
           proc.engine.patStep.load() * 1000003LL + proc.engine.chaosLoops.load() * 7919LL + (proc.engine.chaosHeard.load() ? 3 : 0);
}
void ChaosView::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    const lbx::Break* b = proc.breakFor(proc.engine.patternNow.load());
    if (!b || !b->slices()) return;
    const auto& P = proc.model[proc.engine.patternNow.load()];
    int bl = jmax(1, (int)P.len[lbx::L_BREAK]);
    lbx::ChaosParams c = chaosParams(proc);
    bool heard = proc.engine.chaosHeard.load();
    uint32_t epoch = lbx::chaosEpoch(c, proc.engine.chaosLoops.load());
    auto plan = chaosPlan(P, *b, c, epoch);
    int rows = (bl + 15) / 16;
    auto a = r.reduced(8, 6).withTrimmedTop(18);
    float cw = a.getWidth() / 16.0f, ch = jmin(58.0f, a.getHeight() / (float)jmax(1, rows));   // (12 under each row: SHRED's fill)
    g.setFont(th::font(12, 1));
    g.setColour(heard ? th::accent : th::dim);
    int ev = lbx::chaosEvolveLoops(c.evolve);
    g.drawText(heard ? (ev ? "HEARD  -  VARIATION " + String((int)epoch + 1) + ", A NEW ONE EVERY " + String(ev) + (ev > 1 ? " LOOPS" : " LOOP")
                           : String("HEARD  -  THE SAME EVERY LOOP"))
                     : String("NOT HEARD  -  AMOUNT 0 OR THE CHS KEY: THIS IS WHAT IT WOULD DO"),
               (int)a.getX(), (int)r.getY() + 4, (int)a.getWidth(), 16, Justification::centredLeft, false);
    int playing = proc.engine.patStep.load();
    int changed = 0;
    for (int st = 0; st < bl; ++st) {
        auto cell = Rectangle<float>(a.getX() + cw * (float)(st % 16), a.getY() + ch * (float)(st / 16), cw, ch).withTrimmedBottom(12).reduced(1.5f);
        const auto& pc = plan[(size_t)st];
        g.setColour(th::panel2);
        g.fillRoundedRectangle(cell, 3);
        if (pc.base >= 0) {
            const auto& h = pc.hit;
            uint8_t role = b->roles[(size_t)h.slice];
            Colour rc = (role & lbx::R_S) ? th::snare : (role & lbx::R_K) ? th::kick : (role & lbx::R_H) ? th::hat : th::dim;
            if (h.kind) {
                ++changed;
                g.setColour(rc.withAlpha(heard ? 0.85f : 0.35f));
                g.fillRoundedRectangle(cell, 3);
            }
            g.setColour(h.kind ? th::bg : th::dim);
            g.setFont(th::font(jmin(18.0f, ch * 0.42f), 2));
            g.drawText(String(h.slice + 1), cell, Justification::centred, false);
            g.setFont(th::font(10, 1));
            if (h.kind & lbx::CH_SWAP) g.drawText(String(pc.base + 1) + ">", cell.reduced(3, 1), Justification::topLeft, false);
            if (h.kind & lbx::CH_REV) g.drawText(CharPointer_UTF8("\xe2\x97\x80"), cell.reduced(3, 1), Justification::topRight, false);
            if (h.kind & lbx::CH_ROLL)
                for (int d = 0; d < h.rat; ++d) g.fillEllipse(cell.getX() + 4 + (float)d * 6, cell.getBottom() - 7, 4, 4);
        } else {
            g.setColour(th::line);
            g.setFont(th::font(12, 1));
            g.drawText(P.at(lbx::L_BREAK, st).v == lbx::BK_REST ? "REST" : "-", cell, Justification::centred, false);
        }
        if (playing >= 0 && playing % bl == st) { g.setColour(th::accent); g.drawRoundedRectangle(cell, 3, 2); }
        {   // SHRED's fills on the bars EVERY gives (by the key: wherever it is asked)
            static const int SE[5] = {0, 1, 2, 4, 8};
            int every = SE[jlimit(0, 4, (int)pnl::get(proc, "shr_every"))], L = lbx::shredSteps((int)pnl::get(proc, "shr_len"));
            if (every > 0 && st % 16 >= 16 - L && (st / 16 + 1) % every == 0) {
                g.setColour(th::snare);
                g.fillRect(cell.getX(), cell.getBottom() + 1, cell.getWidth(), 2.5f);
                if (st % 16 == 16 - L) {
                    g.setFont(th::font(9, 2));
                    g.drawText(lbx::shredName((int)pnl::get(proc, "shr_move")), Rectangle<float>(cell.getX(), cell.getBottom() + 3, cw * 4, 10).toNearestInt(),
                               Justification::centredLeft, false);
                }
            }
        }
    }
    g.setColour(th::dim);
    g.setFont(th::font(12, 1));
    g.drawText(String(changed) + " OF " + String(bl) + " STEPS CHANGED", (int)a.getX(), (int)r.getY() + 4, (int)a.getWidth(), 16,
               Justification::centredRight, false);
}

int chaosPrint(Processor& p, int pi) {
    const lbx::Break* b = p.breakFor(pi);
    if (!b || !b->slices() || pi < 0 || pi >= lbx::kPatterns) return 0;
    lbx::Pattern& P = p.model[pi];
    lbx::ChaosParams c = chaosParams(p);
    int bl = jmax(1, (int)P.len[lbx::L_BREAK]);
    auto plan = chaosPlan(P, *b, c, lbx::chaosEpoch(c, p.engine.chaosLoops.load()));
    int n = 0;
    for (int st = 0; st < bl; ++st) {
        const auto& pc = plan[(size_t)st];
        if (pc.base < 0 || !pc.hit.kind) continue;
        // the B. lanes on at that step go (a shorter or longer lane would lose other steps: that step is left)
        bool ok = true;
        for (int l : {lbx::L_BS, lbx::L_BK, lbx::L_BH}) if (P.at(l, st).v && P.len[l] != bl) ok = false;
        if (!ok) continue;
        lbx::Step s = P.at(pc.lane, st);
        for (int l : {lbx::L_BS, lbx::L_BK, lbx::L_BH}) P.s[l][(size_t)st].v = 0;
        s.v = (uint8_t)(lbx::BK_SLICE0 + pc.hit.slice);
        if (pc.hit.rev) s.flags ^= lbx::SF_REV;
        s.rat = (uint8_t)jmax((int)s.rat, pc.hit.rat);
        P.s[lbx::L_BREAK][(size_t)st] = s;
        ++n;
    }
    p.commit(pi);
    pnl::set(p, "c_amt", 0.0f);   // CHAOS off: the pattern holds it now (the FM-1's PRINT)
    return n;
}

// ---- BREAK MIX ----

int64 BreakMixView::signature() {
    return sig(proc, {"bm_kick", "bm_snare", "bm_hat", "bm_active", "b_index"}) + (int64)(pointer_sized_int)proc.breakShown() +
           (proc.engine.killKick.load() || (proc.engine.liveNow.load() & lbx::pfBit(lbx::PF_KIL)) ? 7 : 0) + (int64)pnl::get(proc, "kil_what") * 11;
}
void BreakMixView::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    const lbx::Break* b = proc.breakShown();
    if (!b || !b->len()) return;
    auto a = r.reduced(8, 22).withTrimmedBottom(0);
    int W = (int)a.getWidth();
    if (b != shown || W != shownW) {
        shown = b; shownW = W;
        lo.assign((size_t)W, 0); hi.assign((size_t)W, 0);
        for (int x = 0; x < W; ++x) {
            int s0 = (int)((int64)b->len() * x / W), s1 = (int)((int64)b->len() * (x + 1) / W);
            for (int i = s0; i < s1; ++i) { float v = 0.5f * (b->l[(size_t)i] + b->r[(size_t)i]); lo[(size_t)x] = jmin(lo[(size_t)x], v); hi[(size_t)x] = jmax(hi[(size_t)x], v); }
        }
    }
    int act = (int)pnl::get(proc, "bm_active");
    bool kk = (proc.engine.killKick.load() || (proc.engine.liveNow.load() & lbx::pfBit(lbx::PF_KIL))) &&
              (int)pnl::get(proc, "kil_what") != lbx::KW_DRUMS;   // (KIL on the drums alone: the kicks play)
    bool on = act == lbx::BM_ALWAYS || act == lbx::BM_ON_KICK || ((act == lbx::BM_WITH_KICK || act == lbx::BM_ON_5_13) && !kk) || (act == lbx::BM_NO_KICK && kk);
    float gk = on ? lbx::bmGain(pnl::get(proc, "bm_kick")) : 1, gs = on ? lbx::bmGain(pnl::get(proc, "bm_snare")) : 1, gh = on ? lbx::bmGain(pnl::get(proc, "bm_hat")) : 1;
    int ns = b->slices();
    float scale = 1.0f;
    for (size_t x = 0; x < hi.size(); ++x) scale = jmax(scale, hi[x] * 1.05f, -lo[x] * 1.05f);
    float cy = a.getCentreY(), amp = a.getHeight() * 0.5f / 2.0f;   // (room for +6 dB above the flat)
    for (int x = 0; x < W; ++x) {
        int sl = jlimit(0, ns - 1, x * ns / W);
        uint8 rl = b->roles[(size_t)sl];
        Colour c = th::dim.withAlpha(0.6f);
        float gg = 1;
        if (rl & lbx::R_S) { c = th::snare; gg = gs; } else if (rl & lbx::R_K) { c = th::kick; gg = gk; } else if (rl & lbx::R_H) { c = th::hat; gg = gh; }
        g.setColour(c.withAlpha(0.9f));
        float h0 = hi[(size_t)x] / scale * amp * jmin(gg, 4.0f), l0 = lo[(size_t)x] / scale * amp * jmin(gg, 4.0f);
        g.fillRect(a.getX() + (float)x, cy - h0, 1.0f, jmax(1.0f, h0 - l0));
    }
    g.setColour(th::line);
    for (int k = 0; k <= ns; k += 4) g.fillRect(a.getX() + a.getWidth() * (float)k / (float)ns, a.getY(), 1.0f, a.getHeight());
    g.setFont(th::font(12, 2));
    g.setColour(on ? th::ink : th::dim);
    g.drawText(String(b->name) + (on ? String("  -  BREAK MIX ON") : act == lbx::BM_OFF ? String("  -  OFF") : String("  -  WAITING (") + lbx::bmActiveName(act) + ")"),
               r.reduced(8, 4).withHeight(14), Justification::topLeft, false);
    g.setColour(th::dim);
    g.setFont(th::font(11, 1));
    g.drawText("K S H: THE SLICE MAP'S ROLES (CLICK THEM UNDER THE BREAK TO CHANGE ONE)", r.reduced(8, 4), Justification::bottomLeft, false);
}

// ---- a drum ----

int64 DrumPreview::signature() {
    auto p = proc.currentDrum(d);
    int64 h = 1469598103934665603LL;
    auto* b = reinterpret_cast<const uint8*>(&p);
    for (size_t i = 0; i < sizeof p; ++i) h = (h ^ b[i]) * 1099511628211LL;
    return h + (int64)(pointer_sized_int)proc.sampleAt(d + 1) + getWidth();
}
void DrumPreview::paint(Graphics& g) {
    int64 s = signature();
    if (s != rendered) {
        rendered = s;
        lbx::Drum dr((lbx::DrumKind)d);
        dr.prepare(48000);
        dr.setSample(proc.sampleAt(d + 1));
        dr.setParams(proc.currentDrum(d));
        dr.trigger(0.9f, false);
        std::vector<float> l(48000 / 2), r(48000 / 2);
        dr.render(l.data(), r.data(), (int)l.size());
        int W = jmax(1, getWidth());
        lo.assign((size_t)W, 0); hi.assign((size_t)W, 0);
        for (int i = 0; i < W; ++i) {
            size_t a = l.size() * (size_t)i / (size_t)W, z = l.size() * (size_t)(i + 1) / (size_t)W;
            for (size_t j = a; j < z; ++j) { lo[(size_t)i] = jmin(lo[(size_t)i], l[j]); hi[(size_t)i] = jmax(hi[(size_t)i], l[j]); }
        }
    }
    auto r = getLocalBounds().toFloat();
    g.setColour(th::bg);
    g.fillRoundedRectangle(r, 5);
    auto pr = r.reduced(8, 6).withTrimmedBottom(14);
    g.setFont(th::font(11, 1));
    for (int ms = 0; ms <= 500; ms += 100) {
        float x = pr.getX() + pr.getWidth() * (float)ms / 500.0f;
        g.setColour(th::line); g.fillRect(x, pr.getY(), 1.0f, pr.getHeight());
        g.setColour(th::dim); g.drawText(String(ms) + " ms", (int)x - 25, (int)pr.getBottom() + 1, 50, 12, Justification::centred, false);
    }
    static const Colour C[3] = {th::snare, th::hat, th::clap};
    g.setColour(C[d].withAlpha(0.9f));
    float cy = pr.getCentreY(), amp = pr.getHeight() * 0.48f;
    for (size_t i = 0; i < hi.size(); ++i) {
        float x = pr.getX() + (float)i * pr.getWidth() / (float)hi.size();
        g.fillRect(x, cy - hi[i] * amp, jmax(1.0f, pr.getWidth() / (float)hi.size()), jmax(1.0f, (hi[i] - lo[i]) * amp));
    }
    g.setColour(th::dim);
    g.drawText("CLICK: HEAR IT", pr.reduced(6, 4), Justification::bottomRight, false);
}
void DrumPreview::mouseDown(const MouseEvent&) { proc.engine.audition.store(1 + d); }

void Card::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(th::panel2.withAlpha(0.6f));
    g.fillRoundedRectangle(r, 6);
    g.setColour(col);
    g.fillRect(r.getX() + 8, r.getY() + 8, 3.0f, 14.0f);
    g.setColour(th::ink);
    g.setFont(th::font(15, 2));
    g.drawText(title, (int)r.getX() + 17, (int)r.getY() + 4, 300, 22, Justification::centredLeft, false);
}

// ---- the windows' contents ----

namespace {

// a box of knobs and pictures laid out by its own resized
class Box : public Component {
public:
    // (the components first: what the layout holds, attachments among them, goes before them)
    OwnedArray<Component> owned;
    std::function<void(Box&)> layout;
    ~Box() override { layout = nullptr; }
    template <class T> T* add(T* c) { owned.add(c); addAndMakeVisible(c); return c; }
    void resized() override { if (layout) layout(*this); }
};

struct KS { const char* id; const char* name; bool bip; };

void knobRow(Box& b, Processor& p, std::initializer_list<KS> ks, Colour c, std::vector<Knob*>& out) {
    for (auto& k : ks) out.push_back(b.add(new Knob(p, k.id, k.name, c, k.bip)));
}
void place(const std::vector<Knob*>& ks, int x, int y, int w, int h) {
    for (size_t i = 0; i < ks.size(); ++i) ks[i]->setBounds(x + (int)i * w, y, w - 2, h);
}

std::vector<EqCurve::Band> preBands() {
    return {{EqCurve::PEAK, "k_eql", "k_eqlhz", "k_eqlq", th::hat, "LOW"},
            {EqCurve::PEAK, "k_eqm", "k_eqmhz", "k_eqmq", th::snare, "MID"},
            {EqCurve::PEAK, "k_eqh", "k_eqhhz", "k_eqhq", th::clap, "HIGH"}};
}
std::vector<EqCurve::Band> postBands() {
    return {{EqCurve::LOW_SHELF, "k_pl", "k_plhz", nullptr, th::hat, "LOW"},
            {EqCurve::PEAK, "k_pm", "k_pmhz", "k_pmq", th::snare, "MID"},
            {EqCurve::HIGH_SHELF, "k_ph", "k_phhz", nullptr, th::clap, "HIGH"}};
}
// the PRE EQ's picture adds the SUB SPLIT's line: what is under it goes round the distortion
std::function<void(Graphics&, Rectangle<float>)> subShade(Processor& p) {
    return [&p](Graphics& g, Rectangle<float> r) {
        float xs = pnl::get(p, "k_xsub");
        if (xs < 30) return;
        float x = r.getX() + r.getWidth() * (float)(std::log(xs / 20.0) / std::log(1000.0));
        g.setColour(th::hat.withAlpha(0.10f));
        g.fillRect(r.getX(), r.getY(), x - r.getX(), r.getHeight());
        g.setColour(th::hat.withAlpha(0.7f));
        g.setFont(th::font(11, 2));
        g.drawText("SUB: ROUND", (int)r.getX() + 2, (int)r.getBottom() - 14, 80, 12, Justification::centredLeft, false);
    };
}

Box* preEqBox(Processor& p, int w, int h) {
    auto* b = new Box();
    auto* curve = b->add(new EqCurve(p, preBands(), 4 * 48000.0, 15, subShade(p)));
    auto ks = std::make_shared<std::vector<Knob*>>();
    knobRow(*b, p, {{"k_eql", "LOW", true}, {"k_eqlhz", "LOW HZ", false}, {"k_eqlq", "LOW Q", false},
                    {"k_eqm", "MID", true}, {"k_eqmhz", "MID HZ", false}, {"k_eqmq", "MID Q", false},
                    {"k_eqh", "HIGH", true}, {"k_eqhhz", "HIGH HZ", false}, {"k_eqhq", "HIGH Q", false}}, th::kick, *ks);
    b->layout = [curve, ks](Box& bx) {
        int kh = 78, kw = bx.getWidth() / 9;
        curve->setBounds(0, 0, bx.getWidth(), bx.getHeight() - kh - 4);
        place(*ks, 0, bx.getHeight() - kh, kw, kh);
    };
    b->setSize(w, h);
    return b;
}
Box* postEqBox(Processor& p, int w, int h) {
    auto* b = new Box();
    auto* curve = b->add(new EqCurve(p, postBands(), 48000.0, 12));
    auto ks = std::make_shared<std::vector<Knob*>>();
    knobRow(*b, p, {{"k_pl", "LOW", true}, {"k_plhz", "LOW HZ", false}, {"k_pm", "MID", true}, {"k_pmhz", "MID HZ", false},
                    {"k_pmq", "MID Q", false}, {"k_ph", "HIGH", true}, {"k_phhz", "HIGH HZ", false}}, th::kick, *ks);
    b->layout = [curve, ks](Box& bx) {
        int kh = 78, kw = bx.getWidth() / 7;
        curve->setBounds(0, 0, bx.getWidth(), bx.getHeight() - kh - 4);
        place(*ks, 0, bx.getHeight() - kh, kw, kh);
    };
    b->setSize(w, h);
    return b;
}
Box* distoBox(Processor& p, int w, int h) {
    auto* b = new Box();
    auto* curve = b->add(new ShaperCurve(p));
    auto ks = std::make_shared<std::vector<Knob*>>();
    knobRow(*b, p, {{"k_drive", "DRIVE", false}, {"k_disto", "DISTO", false}, {"k_tone", "TONE", false}}, th::kick, *ks);
    // the six types as buttons: each in sight, the one in use lit
    auto types = std::make_shared<std::vector<Chip*>>();
    static const char* T[] = {"CLIP", "TANH", "FOLD", "RECT", "TUBE", "CRUSH"};
    for (int i = 0; i < 6; ++i) {
        auto* c = b->add(new Chip());
        c->text = T[i]; c->col = th::kick;
        c->onClick = [&p, i] { pnl::set(p, "k_type", (float)i); pnl::set(p, "k_wtab", 0.0f); };
        c->lit = [&p, i] { return (int)pnl::get(p, "k_type") == i && pnl::get(p, "k_wtab") < 0.5f; };
        types->push_back(c);
    }
    // the WAVETABLE in TYPE's place: its window (lit while a table plays)
    auto* wt = b->add(new Chip());
    wt->text = "WAVETABLE"; wt->col = th::kick;
    wt->onClick = [wt] { if (auto* m = wt->findParentComponentOfClass<Main>()) m->openPanel("wavetable"); };
    wt->lit = [&p] { return pnl::get(p, "k_wtab") > 0.5f; };
    b->layout = [curve, ks, types, wt](Box& bx) {
        int kw = 66, right = kw * 3, tw = right / 3;
        curve->setBounds(0, 0, bx.getWidth() - right - 10, bx.getHeight());
        wt->setBounds(6, bx.getHeight() - 28, 104, 22);
        wt->toFront(false);
        int x0 = bx.getWidth() - right;
        for (int i = 0; i < 6; ++i) (*types)[(size_t)i]->setBounds(x0 + (i % 3) * tw, (i / 3) * 34, tw - 4, 30);
        place(*ks, x0, 70, kw, jmin(84, bx.getHeight() - 70));
    };
    b->setSize(w, h);
    return b;
}
Box* wtBox(Processor& p, int w, int h) {
    auto* b = new Box();
    auto* view = b->add(new WaveTableView(p));
    auto tabs = std::make_shared<std::vector<Chip*>>();
    static const char* T[] = {"OFF", "CLASSIC", "FAT", "FOLD", "DIGITAL"};
    for (int i = 0; i < 5; ++i) {
        auto* c = b->add(new Chip());
        c->text = T[i]; c->col = i ? th::kick : th::dim;
        c->onClick = [&p, i] { pnl::set(p, "k_wtab", (float)i); };
        c->lit = [&p, i] { return (int)std::lround(pnl::get(p, "k_wtab")) == i; };
        tabs->push_back(c);
    }
    auto ks = std::make_shared<std::vector<Knob*>>();
    knobRow(*b, p, {{"k_wpos", "POSITION", false}, {"k_wscan", "SCAN", true}, {"k_drive", "DRIVE", false}, {"k_disto", "DISTO", false}}, th::kick, *ks);
    b->layout = [view, tabs, ks](Box& bx) {
        int kh = 84, cw = (bx.getWidth() - 8) / 5;
        for (int i = 0; i < 5; ++i) (*tabs)[(size_t)i]->setBounds(i * cw, 0, cw - 6, 28);
        view->setBounds(0, 36, bx.getWidth(), bx.getHeight() - 36 - kh - 6);
        place(*ks, 0, bx.getHeight() - kh, bx.getWidth() / 4, kh);
    };
    b->setSize(w, h);
    return b;
}
Box* subBox(Processor& p, int w, int h) {
    auto* b = new Box();
    auto* curve = b->add(new SubCurve(p));
    auto ks = std::make_shared<std::vector<Knob*>>();
    knobRow(*b, p, {{"k_xsub", "SUB SPLIT", false}}, th::hat, *ks);
    b->layout = [curve, ks](Box& bx) {
        curve->setBounds(0, 0, bx.getWidth() - 74, bx.getHeight());
        place(*ks, bx.getWidth() - 70, bx.getHeight() / 2 - 42, 70, 84);
    };
    b->setSize(w, h);
    return b;
}
Box* gainBox(Processor& p, GainCurve::What what, int w, int h) {
    auto* b = new Box();
    auto* curve = b->add(new GainCurve(p, what));
    auto ks = std::make_shared<std::vector<Knob*>>();
    Selector* on = nullptr;
    if (what == GainCurve::CROSS) {
        knobRow(*b, p, {{"x_amt", "AMOUNT", false}, {"x_len", "LENGTH", false}, {"x_ret", "RETURN", false}}, th::kick, *ks);
        on = b->add(new Selector());
        on->label = "ON"; on->labelW = 22;
        on->text = [&p] { return String(lbx::crossOnName((int)pnl::get(p, "x_on"))); };
        on->step = [&p](int d, bool) { pnl::set(p, "x_on", (float)(((int)pnl::get(p, "x_on") + d + lbx::XO_N) % lbx::XO_N)); };
    } else if (what == GainCurve::DUCK) {
        knobRow(*b, p, {{"duck", "DEPTH", false}, {"duck_rel", "RELEASE", false}}, th::accent, *ks);
        on = b->add(new Selector());   // SPARE: the break's snares and / or hats left whole by the duck; RAISED: each role
        on->label = "SPARE"; on->labelW = 46;   // as far as BREAK MIX raises it
        on->text = [&p] { static const char* N[lbx::DS_N] = {"OFF", "SNARES", "HATS", "SNARES + HATS", "RAISED"}; return String(N[jlimit(0, lbx::DS_N - 1, (int)pnl::get(p, "duck_spare"))]); };
        on->step = [&p](int d, bool) { pnl::set(p, "duck_spare", (float)(((int)pnl::get(p, "duck_spare") + d + lbx::DS_N) % lbx::DS_N)); };
    }
    else {
        knobRow(*b, p, {{"b_filter", "FILTER", true}, {"b_reso", "RESO", false}}, th::accent, *ks);
        knobRow(*b, p, {{"d_filter", "DRUM FLT", true}}, th::hat, *ks);
    }
    b->layout = [curve, ks, on](Box& bx) {
        int kh = 80, kw = 72;
        curve->setBounds(0, 0, bx.getWidth(), bx.getHeight() - kh - 6);
        place(*ks, 0, bx.getHeight() - kh, kw, kh);
        if (on) on->setBounds((int)ks->size() * kw + 10, bx.getHeight() - kh + 22, bx.getWidth() - (int)ks->size() * kw - 10, 32);
    };
    b->setSize(w, h);
    return b;
}
Box* drumBox(Processor& p, int d, int w, int h) {
    auto* b = new Box();
    auto* pic = b->add(new DrumPreview(p, d));
    static const char* N[3] = {"s", "h", "c"};
    static const Colour C[3] = {th::snare, th::hat, th::clap};
    String id(N[d]);
    auto ks = std::make_shared<std::vector<Knob*>>();
    for (auto [suffix, name, bip] : {std::tuple{"_level", "LEVEL", false}, std::tuple{"_tune", "TUNE", true}, std::tuple{"_decay", "DECAY", false}, std::tuple{"_tone", "TONE", false}})
        ks->push_back(b->add(new Knob(p, (id + suffix).toRawUTF8(), name, C[d], bip)));
    // the lab: SNAP, SHAPE and LAYER (named for the drum), GATE
    auto lab = std::make_shared<std::vector<Knob*>>();
    lab->push_back(b->add(new Knob(p, (id + "_snap").toRawUTF8(), "SNAP", C[d], false)));
    lab->push_back(b->add(new Knob(p, (id + "_shape").toRawUTF8(), lbx::drumShapeName(d), C[d], false)));
    lab->push_back(b->add(new Knob(p, (id + "_layer").toRawUTF8(), lbx::drumLayerName(d), C[d], false)));
    auto* gk = b->add(new Knob(p, (id + "_gate").toRawUTF8(), "GATE", C[d], false));
    std::string gid = (id + "_gate").toStdString();
    gk->valueFn = [&p, gid] { float g = pnl::get(p, gid.c_str()); return g <= 0 ? String("OFF") : String(roundToInt(lbx::drumGateMs(g))) + " ms"; };
    lab->push_back(gk);
    auto* preset = b->add(new Selector());
    preset->label = "PRESET"; preset->labelW = 54;
    auto pi = std::make_shared<int>(0);
    preset->text = [d, pi] { int n; return String(lbx::drumPresets(d, n)[*pi].name); };
    preset->step = [&p, d, pi](int dd, bool) { int n; lbx::drumPresets(d, n); *pi = ((*pi + dd) % n + n) % n; p.applyDrumPreset(d, *pi); };
    auto* load = b->add(new TextButton("LOAD A SAMPLE"));
    auto* synth = b->add(new TextButton("SYNTH"));
    auto chooser = std::make_shared<std::unique_ptr<FileChooser>>();
    load->onClick = [&p, d, chooser] {
        *chooser = std::make_unique<FileChooser>("A SAMPLE", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        (*chooser)->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                [&p, d](const FileChooser& fc) { if (fc.getResult().existsAsFile()) p.importSample(d + 1, fc.getResult()); });
    };
    synth->onClick = [&p, d] { p.clearSample(d + 1); };
    b->layout = [pic, ks, lab, preset, load, synth](Box& bx) {
        int kh = 80, kw = 70, y2 = bx.getHeight() - kh, y1 = y2 - kh - 4;
        pic->setBounds(0, 34, bx.getWidth(), y1 - 40);
        preset->setBounds(0, 0, 260, 28);
        place(*ks, 0, y1, kw, kh);
        place(*lab, 0, y2, kw, kh);
        int x = 4 * kw + 8;
        load->setBounds(x, y1 + 8, bx.getWidth() - x, 30);
        synth->setBounds(x, y1 + 44, bx.getWidth() - x, 30);
    };
    b->setSize(w, h);
    return b;
}

// the signal's way through the kick, drawn (the editor's OUTPUT card)
class Chain : public Component {
public:
    explicit Chain(Processor& p) : proc(p) {}
    void paint(Graphics& g) override {
        static const char* S[] = {"OSC + CLICK", "SAMPLE", "PRE EQ", "DRIVE", "DISTO", "TONE", "KICK EQ", "OUT"};
        int n = 8;
        float w = (float)getWidth() / (float)n, h = (float)getHeight();
        bool xs = pnl::get(proc, "k_xsub") >= 30;
        for (int i = 0; i < n; ++i) {
            auto r = Rectangle<float>((float)i * w + 3, h * 0.3f, w - 14, h * 0.4f);
            g.setColour(i >= 2 && i <= 5 ? th::kick.withAlpha(0.25f) : th::panel2);
            g.fillRoundedRectangle(r, 4);
            g.setColour(th::ink);
            g.setFont(th::font(12, 2));
            g.drawText(S[i], r, Justification::centred, false);
            if (i < n - 1) { g.setColour(th::dim); g.drawArrow(Line<float>(r.getRight() + 1, r.getCentreY(), r.getRight() + 10, r.getCentreY()), 1.5f, 6, 6); }
        }
        if (xs) {   // the lows round the distortion
            float x0 = 1.5f * w, x1 = 6.5f * w, y = h * 0.86f;
            g.setColour(th::hat);
            Path p;
            p.startNewSubPath(x0, h * 0.7f); p.lineTo(x0, y); p.lineTo(x1, y); p.lineTo(x1, h * 0.72f);
            g.strokePath(p, PathStrokeType(1.6f));
            g.setFont(th::font(11, 2));
            g.drawText("SUB SPLIT: THE LOWS UNDER " + String((int)pnl::get(proc, "k_xsub")) + " Hz GO ROUND, CLEAN",
                       (int)x0 + 8, (int)y - 13, (int)(x1 - x0), 12, Justification::centredLeft, false);
        }
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        g.drawText("4x OVERSAMPLED, ANTI-ALIASED", Rectangle<float>(2.0f * w, 0, 4.0f * w - 10, h * 0.28f), Justification::centred, false);
    }
private:
    Processor& proc;
};

// the KICK editor: every setting in sight, grouped by what it does to the sound
class KickEditor : public Component, private Timer {
public:
    explicit KickEditor(Processor& p) : proc(p), preview(p, false), time(p), harm(p) {
        for (auto* c : {&cKick, &cPitch, &cBody, &cTime, &cHarm, &cSample, &cOut, &cPre, &cDist, &cSub, &cPost}) addAndMakeVisible(c);
        addAndMakeVisible(preview);
        addAndMakeVisible(time);
        addAndMakeVisible(harm);
        preset.label = "PRESET"; preset.labelW = 46;
        preset.text = [this] { int n; return String(lbx::kickPresets(n)[presetIdx].name); };
        preset.step = [this](int d, bool) { int n; lbx::kickPresets(n); presetIdx = ((presetIdx + d) % n + n) % n; proc.applyKickPreset(presetIdx); };
        addAndMakeVisible(preset);
        hear.onClick = [this] { proc.engine.audition.store(0); };
        addAndMakeVisible(hear);
        auto mk = [&](std::vector<Knob*>& v, std::initializer_list<KS> ks) {
            for (auto& k : ks) { v.push_back(new Knob(p, k.id, k.name, th::kick, k.bip)); addAndMakeVisible(v.back()); owned.add(v.back()); }
        };
        mk(kPitch, {{"k_tune", "TUNE", false}, {"k_drop", "DROP", false}, {"k_dropms", "DROP TIME", false}});
        mk(kBody, {{"k_attack", "ATTACK", false}, {"k_decay", "DECAY", false}, {"k_punch", "PUNCH", false}, {"k_body", "BODY", false},
                   {"k_click", "CLICK", false}, {"k_clickhz", "CLICK TONE", false}});
        mk(kTime, {{"k_tailat", "TAIL AT", false}, {"k_denv", "DRIVE ENV", true}, {"k_denvms", "ENV TIME", false}});
        mk(kHarm, {{"k_h2", "2ND", true}, {"k_h3", "3RD", true}, {"k_h4", "4TH", true}, {"k_h5", "5TH", true}});
        mk(kSample, {{"k_smp", "SAMPLE", false}, {"k_smptune", "SMP TUNE", true}});
        mk(kOut, {{"k_level", "LEVEL", false}});
        static const char* TN[4] = {"CLASSIC", "CLEAN", "DIRTY", "CHOP"};
        for (int i = 0; i < 4; ++i) {
            auto* c = new Chip();
            c->text = TN[i]; c->col = i == 1 ? th::hat : i == 3 ? th::snare : th::kick;
            c->onClick = [this, i] { pnl::set(proc, "k_tail", (float)i); };
            c->lit = [this, i] { return (int)pnl::get(proc, "k_tail") == i; };
            tails.add(c);
            addAndMakeVisible(c);
        }
        pre.reset(preEqBox(p, 600, 250));
        dist.reset(distoBox(p, 380, 150));
        sub.reset(subBox(p, 200, 150));
        post.reset(postEqBox(p, 600, 170));
        chain = std::make_unique<Chain>(p);
        for (auto* c : {pre.get(), dist.get(), sub.get(), post.get(), chain.get()}) addAndMakeVisible(c);
        load.onClick = [this] {
            chooser = std::make_unique<FileChooser>("A KICK SAMPLE", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                 [this](const FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.importSample(0, fc.getResult()); repaint(); });
        };
        clearSmp.onClick = [this] { proc.clearSample(0); repaint(); };
        addAndMakeVisible(load); addAndMakeVisible(clearSmp);
        sculpt.text = "SCULPT"; sculpt.col = th::kick;   // SCREAM, WRECK, MB DRIVE: their own window
        sculpt.onClick = [this] { if (auto* m = findParentComponentOfClass<Main>()) m->openPanel("sculpt"); };
        sculpt.lit = [this] { auto* m = findParentComponentOfClass<Main>(); return m && m->panelOpen("sculpt"); };
        addAndMakeVisible(sculpt);
        // the memories M1-M8: a click the kick back on the knobs, a right click the knobs stored there; lit the one playing
        for (int i = 0; i < lbx::kKickMems; ++i) {
            auto* c = new MemChip();
            c->text = "M" + String(i + 1);
            c->onClick = [this, i] { proc.recallKickMem(i); };
            c->onStore = [this, i] { proc.storeKickMem(i); };
            c->lit = [this, i] { return proc.engine.kickPlaying.load() == i + 1; };
            c->filled = [this, i] { return proc.kmemSet[i]; };
            mems.add(c);
            addAndMakeVisible(c);
        }
        setSize(1236, 736);
        startTimerHz(10);
    }
    void resized() override {
        const int LW = 604, R = 616, RW = 620, kw = 62, kh = 76;
        // left: the kick, then what shapes it in time, then its colour, then its way out
        cKick.setBounds(0, 0, LW, 236);
        preview.setBounds(10, 32, LW - 20, 196);
        for (int i = 0; i < mems.size(); ++i) mems[i]->setBounds(100 + i * 28, 4, 26, 24);
        preset.setBounds(LW - 268, 3, 180, 26);
        hear.setBounds(LW - 84, 3, 76, 26);
        cPitch.setBounds(0, 244, 3 * kw + 18, 108);
        cBody.setBounds(3 * kw + 26, 244, LW - 3 * kw - 26, 108);
        place(kPitch, 9, 272, kw, kh);
        place(kBody, cBody.getX() + 9, 272, kw, kh);
        cTime.setBounds(0, 360, LW, 140);
        time.setBounds(10, 388, 250, 104);
        for (int i = 0; i < 4; ++i) tails[i]->setBounds(268 + (i % 2) * 76, 392 + (i / 2) * 34, 72, 28);
        place(kTime, 424, 392, 60, 100);
        cHarm.setBounds(0, 508, 360, 120);
        harm.setBounds(10, 536, 92, 84);
        place(kHarm, 108, 540, kw, kh + 4);
        cSample.setBounds(368, 508, LW - 368, 120);
        place(kSample, 377, 540, 56, kh + 4);
        load.setBounds(377 + 116, 538, LW - 377 - 116 - 8, 26);
        clearSmp.setBounds(377 + 116, 570, LW - 377 - 116 - 8, 26);
        cOut.setBounds(0, 636, LW, 100);
        place(kOut, 9, 660, kw, kh);
        chain->setBounds(kw + 20, 652, LW - kw - 28, 82);
        // right: the EQ before the distortion, the distortion and the sub split, the EQ after it
        cPre.setBounds(R, 0, RW, 300);
        pre->setBounds(R + 10, 34, RW - 20, 258);
        cDist.setBounds(R, 310, 398, 190);
        sculpt.setBounds(R + 398 - 88, 314, 80, 24);
        dist->setBounds(R + 10, 344, 380, 148);
        cSub.setBounds(R + 406, 310, RW - 406, 190);
        sub->setBounds(R + 412, 344, RW - 418, 148);
        cPost.setBounds(R, 510, RW, 226);
        post->setBounds(R + 10, 544, RW - 20, 184);
    }
    void paint(Graphics& g) override {
        g.setColour(th::dim);
        g.setFont(th::font(11, 1));
        auto* s = proc.sampleAt(0);
        g.drawText(s ? String(s->name) : String("NO SAMPLE: THE SYNTHESIS ALONE"), 377 + 116, 602, 604 - 377 - 124, 14, Justification::centredLeft, true);
    }
private:
    void timerCallback() override { for (auto* c : tails) c->repaint(); for (auto* c : mems) c->repaint(); sculpt.repaint(); }
    // a memory: filled or empty, lit while a pattern plays it; a right click stores the knobs in it
    struct MemChip : Chip {
        std::function<void()> onStore;
        std::function<bool()> filled;
        void mouseUp(const MouseEvent& e) override {
            if (!getLocalBounds().contains(e.getPosition())) return;
            if (e.mods.isPopupMenu()) { if (onStore) onStore(); }
            else if (onClick) onClick();
        }
        void paint(Graphics& g) override {
            col = filled && filled() ? th::kick : th::dim;
            Chip::paint(g);
            if (filled && filled() && !(lit && lit())) { g.setColour(th::kick); g.fillEllipse((float)getWidth() - 7, 3, 4, 4); }
        }
    };
    OwnedArray<MemChip> mems;
    Processor& proc;
    KickPreview preview;
    TimeCurve time;
    HarmBars harm;
    Card cKick{"THE KICK", th::kick}, cPitch{"PITCH", th::snare}, cBody{"BODY AND CLICK", th::kick},
        cTime{"IN TIME  -  THE TAIL, THE DRIVE", th::hat}, cHarm{"HARMONICS  -  INTO THE BODY", th::kick}, cSample{"SAMPLE LAYER", th::clap},
        cOut{"OUT  -  THE WAY THROUGH", th::accent}, cPre{"PRE EQ  -  INTO THE DISTORTION", th::snare},
        cDist{"DISTORTION", th::kick}, cSub{"SUB SPLIT", th::hat}, cPost{"KICK EQ  -  AFTER IT", th::clap};
    Selector preset;
    Chip sculpt;
    TextButton hear{"HEAR"}, load{"LOAD A KICK SAMPLE"}, clearSmp{"SYNTHESIS ONLY"};
    std::vector<Knob*> kPitch, kBody, kTime, kHarm, kSample, kOut;
    OwnedArray<Knob> owned;
    OwnedArray<Chip> tails;
    std::unique_ptr<Component> pre, dist, sub, post, chain;
    std::unique_ptr<FileChooser> chooser;
    int presetIdx = 0;
};

}  // namespace

std::unique_ptr<Component> makePanel(Processor& p, const String& id, String& title, Colour& col) {
    col = th::kick;
    if (id == "kick") { title = "KICK"; return std::make_unique<KickEditor>(p); }
    if (id == "preeq") { title = "PRE EQ  -  THE KICK INTO ITS DISTORTION"; return std::unique_ptr<Component>(preEqBox(p, 640, 330)); }
    if (id == "kickeq") { title = "KICK EQ  -  AFTER THE DISTORTION"; return std::unique_ptr<Component>(postEqBox(p, 600, 300)); }
    if (id == "disto") { title = "DISTORTION"; return std::unique_ptr<Component>(distoBox(p, 560, 260)); }
    if (id == "wavetable") { title = "WAVETABLE  -  DISTO'S CURVES, SCANNED"; return std::unique_ptr<Component>(wtBox(p, 600, 420)); }
    if (id == "sub") { col = th::hat; title = "SUB SPLIT"; return std::unique_ptr<Component>(subBox(p, 520, 230)); }
    if (id == "cross") { title = "CROSS  -  THE KICK GIVES WAY TO THE SNARE"; return std::unique_ptr<Component>(gainBox(p, GainCurve::CROSS, 600, 330)); }
    if (id == "duck") { col = th::accent; title = "DUCK  -  THE BREAK UNDER THE KICK"; return std::unique_ptr<Component>(gainBox(p, GainCurve::DUCK, 520, 300)); }
    if (id == "filter") { col = th::accent; title = "THE FILTERS  -  THE BREAK'S AND THE DRUMS'"; return std::unique_ptr<Component>(gainBox(p, GainCurve::FILTER, 560, 300)); }
    if (id == "fx") {
        col = th::fx; title = "FX  -  FOUR SLOTS, EACH ON THE BREAK, THE DRUMS, THE KICK OR THE MIX";
        auto* b = new Box();
        struct SlotUi { Card* card; Selector* type; std::vector<Chip*> tgt; FxPic* pic; std::vector<Knob*> ks; };
        auto ui = std::make_shared<std::vector<SlotUi>>();
        for (int s2 = 0; s2 < 4; ++s2) {
            SlotUi u;
            String id = "fx" + String(s2 + 1);
            u.card = new Card("FX " + String(s2 + 1), th::fx);
            b->owned.add(u.card); b->addAndMakeVisible(u.card); u.card->toBack();
            u.type = b->add(new Selector());
            std::string tid = (id + "_type").toStdString(), gid = (id + "_tgt").toStdString();
            u.type->text = [&p, tid] { return String(lbx::fxName((int)pnl::get(p, tid.c_str()))); };
            u.type->step = [&p, tid](int d, bool) { pnl::set(p, tid.c_str(), (float)(((int)pnl::get(p, tid.c_str()) + d + lbx::FX_N) % lbx::FX_N)); };
            for (int t = 0; t < lbx::FT_N; ++t) {
                auto* c = b->add(new Chip());
                c->text = lbx::fxTargetName(t); c->col = t == lbx::FT_BREAK ? th::snare : t == lbx::FT_DRUMS ? th::hat : t == lbx::FT_KICK ? th::kick : th::accent;
                c->onClick = [&p, gid, t] { pnl::set(p, gid.c_str(), (float)t); };
                c->lit = [&p, gid, t] { return (int)pnl::get(p, gid.c_str()) == t; };
                u.tgt.push_back(c);
            }
            u.pic = b->add(new FxPic(p, s2));
            for (int k = 0; k < 4; ++k) {
                static const char* SF[4] = {"_a", "_b", "_c", "_mix"};
                auto* kn = b->add(new Knob(p, (id + SF[k]).toRawUTF8(), k == 3 ? "MIX" : "-", th::fx, false));
                std::string kid = (id + SF[k]).toStdString();
                if (k < 3) {
                    kn->nameFn = [&p, tid, k] { return String(lbx::fxKnobName((int)pnl::get(p, tid.c_str()), k)); };
                    kn->valueFn = [&p, tid, kid, k] { return fxValueText((int)pnl::get(p, tid.c_str()), k, pnl::get(p, kid.c_str())); };
                } else
                    kn->nameFn = [&p, tid] { int t = (int)pnl::get(p, tid.c_str()); return String(t == lbx::FX_REVERB || t == lbx::FX_DELAY || t == lbx::FX_CHORUS ? "SEND" : "MIX"); };
                u.ks.push_back(kn);
            }
            ui->push_back(u);
        }
        struct Poll : Timer {   // the knobs' names follow the effect picked (here or by the host)
            std::shared_ptr<std::vector<SlotUi>> u;
            explicit Poll(std::shared_ptr<std::vector<SlotUi>> uu) : u(std::move(uu)) { startTimerHz(8); }
            void timerCallback() override { for (auto& s3 : *u) { for (auto* k : s3.ks) k->repaint(); for (auto* c : s3.tgt) c->repaint(); s3.type->repaint(); } }
        };
        auto poll = std::make_shared<Poll>(ui);
        b->layout = [ui, poll](Box& bx) {
            int w = bx.getWidth() / 4;
            for (int s3 = 0; s3 < 4; ++s3) {
                auto& u = (*ui)[(size_t)s3];
                int x = s3 * w;
                u.card->setBounds(x + 2, 0, w - 4, bx.getHeight());
                u.type->setBounds(x + 66, 4, w - 76, 26);
                int cw = (w - 20) / lbx::FT_N;
                for (int t = 0; t < lbx::FT_N; ++t) u.tgt[(size_t)t]->setBounds(x + 10 + t * cw, 36, cw - 3, 24);
                u.pic->setBounds(x + 10, 66, w - 20, bx.getHeight() - 66 - 96);
                int kw = (w - 20) / 4;
                place(u.ks, x + 10, bx.getHeight() - 90, kw, 86);
            }
        };
        b->setSize(1200, 380);
        return std::unique_ptr<Component>(b);
    }
    if (id == "sculpt") {
        title = "SCULPT  -  LAYERS, SCREAM, WRECK, MB DRIVE";
        auto* b = new Box();
        auto* view = b->add(new SculptView(p));
        auto scr = std::make_shared<std::vector<Knob*>>(), wr = std::make_shared<std::vector<Knob*>>(), mb = std::make_shared<std::vector<Knob*>>();
        knobRow(*b, p, {{"k_scream", "SCREAM", false}}, th::kick, *scr);
        knobRow(*b, p, {{"k_wramt", "AMOUNT", false}, {"k_wrtone", "TONE", false}, {"k_wrmix", "MIX", false}}, th::snare, *wr);
        knobRow(*b, p, {{"k_mbl", "LOW", false}, {"k_mbm", "MID", false}, {"k_mbh", "HIGH", false}, {"k_mbsplit", "SPLIT", false}}, th::hat, *mb);
        auto gr = std::make_shared<std::vector<Knob*>>(), sy = std::make_shared<std::vector<Knob*>>();
        knobRow(*b, p, {{"k_grit", "GRIT", false}, {"k_gritms", "DECAY", false}, {"k_grithz", "TONE", false}}, th::clap, *gr);
        knobRow(*b, p, {{"k_syn", "SYNTH", false}, {"k_synms", "DECAY", false}, {"k_syntone", "TONE", false}, {"k_synshape", "SAW / SQ", false}}, th::clap, *sy);
        auto* oct = b->add(new Selector());
        oct->label = "OCT"; oct->labelW = 34;
        oct->text = [&p] { static const char* N[3] = {"-1", "0", "+1"}; return String(N[jlimit(0, 2, (int)pnl::get(p, "k_synoct"))]); };
        oct->step = [&p](int d, bool) { pnl::set(p, "k_synoct", (float)jlimit(0, 2, (int)pnl::get(p, "k_synoct") + d)); };
        auto types = std::make_shared<std::vector<Chip*>>();
        for (int i = 0; i < lbx::WR_N; ++i) {
            auto* c = b->add(new Chip());
            c->text = lbx::wreckName(i); c->col = i ? th::snare : th::dim;
            c->onClick = [&p, i] { pnl::set(p, "k_wreck", (float)i); };
            c->lit = [&p, i] { return (int)pnl::get(p, "k_wreck") == i; };
            types->push_back(c);
        }
        auto* hint = b->add(new Label({}, {}));
        hint->setColour(Label::textColourId, th::dim);
        hint->setFont(th::font(12, 1));
        auto cards = std::make_shared<std::vector<Card*>>();
        for (auto [t, c] : {std::pair{"SCREAM", th::kick}, std::pair{"WRECK", th::snare}, std::pair{"MB DRIVE", th::hat},
                            std::pair{"GRIT  -  NOISE IN THE BODY", th::clap}, std::pair{"SYNTH  -  A SAW ON ITS PITCH", th::clap}}) {
            auto* cd = new Card(t, c);
            b->owned.add(cd);
            b->addAndMakeVisible(cd);
            cd->toBack();
            cards->push_back(cd);
        }
        // what TONE does for the type in use, said under it (polled: a type picked elsewhere too)
        struct Hint : Timer {
            Processor& p; Label* l;
            Hint(Processor& pp, Label* ll) : p(pp), l(ll) { startTimerHz(8); timerCallback(); }
            void timerCallback() override {
                static const char* H[lbx::WR_N] = {"OFF: THE KICK AS IT IS", "OCT: THE OCTAVE UP, AMOUNT THE ONE OVER IT TOO",
                                                   "RING: TONE THE RATIO, 1X TO 8X THE KICK'S PITCH", "SUB: AN OCTAVE DOWN, AMOUNT ITS LEVEL",
                                                   "DIODE: ONE SIDE CLIPS EARLY", "TAPE: SOFT, ROUND", "BIAS: LOPSIDED, EVEN HARMONICS"};
                l->setText(H[jlimit(0, lbx::WR_N - 1, (int)pnl::get(p, "k_wreck"))], dontSendNotification);
            }
        };
        auto hinter = std::make_shared<Hint>(p, hint);
        b->layout = [view, scr, wr, mb, types, hint, cards, hinter, gr, sy, oct](Box& bx) {
            const int kw = 66, kh = 84, top = bx.getHeight() - kh - 58, ltop = top - 8 - (kh + 44);
            view->setBounds(0, 0, bx.getWidth(), ltop - 8);
            {   // the layers' row
                int gw = 3 * kw + 16;
                (*cards)[3]->setBounds(0, ltop, gw, kh + 40);
                place(*gr, 8, ltop + 34, kw, kh);
                (*cards)[4]->setBounds(gw + 8, ltop, bx.getWidth() - gw - 8, kh + 40);
                place(*sy, gw + 16, ltop + 34, kw, kh);
                oct->setBounds(gw + 16 + 4 * kw + 8, ltop + 56, 120, 28);
            }
            int x = 0;
            (*cards)[0]->setBounds(x, top, kw + 16, bx.getHeight() - top);
            place(*scr, x + 8, top + 44, kw, kh);
            x += kw + 24;
            int ww = bx.getWidth() - x - (4 * kw + 24) - 8;
            (*cards)[1]->setBounds(x, top, ww, bx.getHeight() - top);
            int cw = (ww - 16) / lbx::WR_N;
            for (int i = 0; i < lbx::WR_N; ++i) (*types)[(size_t)i]->setBounds(x + 8 + i * cw, top + 30, cw - 3, 24);
            place(*wr, x + 8, top + 58, kw, kh);
            hint->setBounds(x + 8 + 3 * kw + 6, top + 60, ww - 3 * kw - 20, 40);
            int mx = x + ww + 8;
            (*cards)[2]->setBounds(mx, top, bx.getWidth() - mx, bx.getHeight() - top);
            place(*mb, mx + 8, top + 44, kw, kh);
        };
        b->setSize(900, 560);
        return std::unique_ptr<Component>(b);
    }
    if (id == "keys") {
        col = th::snare; title = "BLACK KEYS  -  WHAT EACH ONE DOES (A CLICK PLAYS IT, A RIGHT CLICK ITS JOB)";
        auto* v = new KeysView(p);
        v->setSize(1200, 400);
        return std::unique_ptr<Component>(v);
    }
    if (id == "build") {
        col = th::kick; title = "BUILD AND DROP";
        auto* b = new Box();
        auto* view = b->add(new BuildView(p));
        auto sels = std::make_shared<std::vector<Selector*>>();
        auto choice = [&p, b, sels](const char* label, const char* id, int n, std::function<String(int)> name) {
            auto* s2 = b->add(new Selector());
            s2->label = label; s2->labelW = 52;
            s2->text = [&p, id, name] { return name((int)pnl::get(p, id)); };
            s2->step = [&p, id, n](int d, bool) { pnl::set(p, id, (float)(((int)pnl::get(p, id) + d + n) % n)); };
            sels->push_back(s2);
        };
        choice("BARS", "bld_bars", 3, [](int i) { static const char* N[3] = {"1 BAR", "2 BARS", "4 BARS"}; return String(N[jlimit(0, 2, i)]); });
        choice("STYLE", "bld_style", 3, [](int i) { static const char* N[3] = {"ROLLS + RISE", "ROLLS", "RISE"}; return String(N[jlimit(0, 2, i)]); });
        choice("DRUMS", "bld_drums", 3, [](int i) { static const char* N[3] = {"KEEP", "NO KICK", "NONE"}; return String(N[jlimit(0, 2, i)]); });
        choice("GAP", "bld_gap", 6, [](int i) { return String(lbx::buildGapName(i)); });
        choice("AFTER", "bld_after", 18, [](int i) { return i == 0 ? String("THE SAME PATTERN") : i == 1 ? String("THE NEXT PATTERN") : "PATTERN " + String(i - 1); });
        auto* go = b->add(new Chip());
        go->text = "BUILD"; go->col = th::kick;
        go->onClick = [&p] { p.engine.buildAsk.store(true); };
        go->lit = [&p] { return p.engine.buildNow.load() > 0; };
        struct Poll : Timer { Chip* c; explicit Poll(Chip* cc) : c(cc) { startTimerHz(15); } void timerCallback() override { c->repaint(); } };
        auto poll = std::make_shared<Poll>(go);
        b->layout = [view, sels, go, poll](Box& bx) {
            int top = bx.getHeight() - 3 * 30;
            view->setBounds(0, 0, bx.getWidth(), top - 8);
            int w = (bx.getWidth() - 130) / 2;
            for (int i = 0; i < (int)sels->size(); ++i) (*sels)[(size_t)i]->setBounds((i % 2) * (w + 6), top + (i / 2) * 30, w, 27);
            go->setBounds(bx.getWidth() - 120, top, 120, 57);
        };
        b->setSize(760, 330);
        return std::unique_ptr<Component>(b);
    }
    if (id == "chaos") {
        col = th::snare; title = "CHAOS AND SHRED  -  THE BREAK VARIED, THE SAME EVERY LOOP";
        auto* b = new Box();
        auto* view = b->add(new ChaosView(p));
        auto ks = std::make_shared<std::vector<Knob*>>();
        knobRow(*b, p, {{"c_amt", "AMOUNT", false}, {"c_rev", "REVERSE", false}, {"c_rolls", "ROLLS", false}}, th::snare, *ks);
        auto sels = std::make_shared<std::vector<Selector*>>();
        auto choice = [&p, b, sels](const char* label, const char* id, int n, std::function<String(int)> name) {
            auto* s2 = b->add(new Selector());
            s2->label = label; s2->labelW = 60;
            s2->text = [&p, id, name] { return name((int)pnl::get(p, id)); };
            s2->step = [&p, id, n](int d, bool shift) { pnl::set(p, id, (float)(((int)pnl::get(p, id) + d * (shift ? 10 : 1) % n + n * 10) % n)); };
            sels->push_back(s2);
        };
        choice("SEED", "c_seed", 100, [](int i) { return String(i); });
        choice("EVOLVE", "c_evolve", 5, [](int i) { static const char* N[5] = {"OFF", "EVERY LOOP", "2 LOOPS", "4 LOOPS", "8 LOOPS"}; return String(N[jlimit(0, 4, i)]); });
        choice("TARGET", "c_target", lbx::CT_N, [](int i) { return String(lbx::chaosTargetName(i)); });
        choice("WHERE", "c_where", lbx::CW_N, [](int i) { return String(lbx::chaosWhereName(i)); });
        choice("HEARD", "c_mode", 2, [](int i) { return String(i ? "ON THE CHS KEY" : "ALWAYS"); });
        // SHRED: a fill at the bar's end (its own row)
        choice("SHRED", "shr_move", lbx::SH_N, [](int i) { return String(lbx::shredName(i)); });
        choice("EVERY", "shr_every", 5, [](int i) { static const char* N[5] = {"BY THE SHR KEY", "EVERY BAR", "2 BARS", "4 BARS", "8 BARS"}; return String(N[jlimit(0, 4, i)]); });
        choice("LENGTH", "shr_len", 3, [](int i) { static const char* N[3] = {"1/4 BAR", "1/2 BAR", "1 BAR"}; return String(N[jlimit(0, 2, i)]); });
        // PRINT: the variation into the pattern playing (its break lane), CHAOS off; UNDO puts the pattern and AMOUNT back
        struct Undo { bool has = false; int pi = 0; lbx::Pattern pat; float amt = 0; };
        auto undo = std::make_shared<Undo>();
        auto* print = b->add(new Chip());
        print->text = "PRINT"; print->col = th::snare;
        auto* back = b->add(new Chip());
        back->text = "UNDO"; back->col = th::dim;
        back->lit = [undo] { return undo->has; };
        print->onClick = [&p, undo, view] {
            int pi = p.engine.patternNow.load();
            undo->pi = pi; undo->pat = p.model[pi]; undo->amt = pnl::get(p, "c_amt"); undo->has = true;
            chaosPrint(p, pi);
            view->repaint();
        };
        back->onClick = [&p, undo, view] {
            if (!undo->has) return;
            p.model[undo->pi] = undo->pat;
            p.commit(undo->pi);
            pnl::set(p, "c_amt", undo->amt);
            undo->has = false;
            view->repaint();
        };
        b->layout = [view, ks, sels, print, back](Box& bx) {
            int kh = 86, kw = 74, shr = 36, top = bx.getHeight() - shr - kh;
            view->setBounds(0, 0, bx.getWidth(), top - 8);
            place(*ks, 0, top, kw, kh);
            int x0 = 3 * kw + 12, sw = (bx.getWidth() - x0) / 2 - 4;
            for (int i = 0; i < 5; ++i) {
                int col2 = i < 3 ? 0 : 1, row = i < 3 ? i : i - 3;
                (*sels)[(size_t)i]->setBounds(x0 + col2 * (sw + 8), top + row * 29, sw, 26);
            }
            int px = x0 + sw + 8;
            print->setBounds(px, top + 58, sw / 2 - 3, 26);
            back->setBounds(px + sw / 2 + 3, top + 58, sw - sw / 2 - 3, 26);
            int w3 = (bx.getWidth() - 16) / 3;   // SHRED's row
            for (int i = 5; i < (int)sels->size(); ++i) (*sels)[(size_t)i]->setBounds((i - 5) * (w3 + 8), bx.getHeight() - 28, w3, 26);
        };
        b->setSize(780, 370);   // four rows of 16 (64 steps) over the knobs, SHRED's row under them
        return std::unique_ptr<Component>(b);
    }
    if (id == "brkmix") {
        col = th::snare; title = "BREAK MIX  -  THE BREAK'S OWN KICKS, SNARES, HATS";
        auto* b = new Box();
        auto* view = b->add(new BreakMixView(p));
        std::vector<std::tuple<const char*, const char*, Colour>> fd = {{"bm_kick", "KICKS", th::kick}, {"bm_snare", "SNARES", th::snare}, {"bm_hat", "HATS", th::hat}};
        auto faders = std::make_shared<std::vector<Slider*>>();
        auto atts = std::make_shared<std::vector<std::unique_ptr<SliderParameterAttachment>>>();
        auto names = std::make_shared<std::vector<Label*>>();
        for (auto& [id2, nm, c] : fd) {
            auto* sl = b->add(new Slider(Slider::LinearVertical, Slider::TextBoxBelow));
            sl->setTextBoxStyle(Slider::TextBoxBelow, true, 60, 18);
            sl->setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
            sl->getProperties().set("col", (int64)c.getARGB());
            auto* prm = dynamic_cast<RangedAudioParameter*>(p.params.getParameter(id2));
            atts->push_back(std::make_unique<SliderParameterAttachment>(*prm, *sl));
            sl->setDoubleClickReturnValue(true, 0.0);
            sl->textFromValueFunction = [prm](double) { return prm->getCurrentValueAsText(); };
            sl->updateText();
            faders->push_back(sl);
            auto* lb = b->add(new Label({}, nm));
            lb->setColour(Label::textColourId, c);
            lb->setJustificationType(Justification::centred);
            names->push_back(lb);
        }
        auto act = std::make_shared<std::vector<Chip*>>();
        for (int i = 0; i < lbx::BM_N; ++i) {
            auto* c = b->add(new Chip());
            c->text = lbx::bmActiveName(i); c->col = i ? th::snare : th::dim;
            c->onClick = [&p, i] { pnl::set(p, "bm_active", (float)i); };
            c->lit = [&p, i] { return (int)pnl::get(p, "bm_active") == i; };
            act->push_back(c);
        }
        auto* hint = b->add(new Label({}, "ACTIVE: WHEN THE LEVELS ARE HEARD"));
        hint->setColour(Label::textColourId, th::dim);
        b->layout = [view, faders, names, act, hint, atts](Box& bx) {
            int fw = 70, fx = bx.getWidth() - 3 * fw;
            view->setBounds(0, 0, fx - 10, bx.getHeight() - 82);
            for (int i = 0; i < 3; ++i) {
                (*names)[(size_t)i]->setBounds(fx + i * fw, 0, fw, 20);
                (*faders)[(size_t)i]->setBounds(fx + i * fw, 22, fw, bx.getHeight() - 22);
            }
            hint->setBounds(0, bx.getHeight() - 78, fx - 10, 18);
            int cw = (fx - 10) / 3;
            for (int i = 0; i < (int)act->size(); ++i) (*act)[(size_t)i]->setBounds((i % 3) * cw, bx.getHeight() - 58 + (i / 3) * 30, cw - 4, 26);
        };
        b->setSize(720, 330);
        return std::unique_ptr<Component>(b);
    }
    if (id == "master") {
        col = th::accent; title = "MASTER  -  LOUDNESS AND LIMITER, THE LAST 30 SECONDS";
        auto* b = new Box();
        auto* view = b->add(new MasterView(p));
        auto ks = std::make_shared<std::vector<Knob*>>();
        knobRow(*b, p, {{"m_kick", "KICK", false}, {"m_drums", "DRUMS", false}, {"b_level", "BREAK", false}, {"master", "MASTER", false}}, th::accent, *ks);
        auto* reset = b->add(new TextButton("INTEGRATED AGAIN"));
        reset->onClick = [&p] { p.loudReset.store(true); };
        b->layout = [view, ks, reset](Box& bx) {
            view->setBounds(0, 0, bx.getWidth(), bx.getHeight() - 90);
            place(*ks, 0, bx.getHeight() - 82, 72, 82);
            reset->setBounds(4 * 72 + 16, bx.getHeight() - 60, bx.getWidth() - 4 * 72 - 16, 32);
        };
        b->setSize(660, 330);
        return std::unique_ptr<Component>(b);
    }
    static const char* DN[3] = {"snare", "hat", "clap"};
    static const char* DT[3] = {"SNARE", "HAT", "CLAP"};
    static const Colour DC[3] = {th::snare, th::hat, th::clap};
    for (int d = 0; d < 3; ++d)
        if (id == DN[d]) { col = DC[d]; title = DT[d]; return std::unique_ptr<Component>(drumBox(p, d, 470, 400)); }
    return nullptr;
}
