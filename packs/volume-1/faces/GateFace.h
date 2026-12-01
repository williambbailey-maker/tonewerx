// Drum Gate's window: a silver-grey 19" rack unit. Big threshold knob on the left with the on/off
// toggle and the Learn lamp under it; a key-level meter in the middle whose black plate picks the
// source; release on the right with hold and range under it.
#pragma once

#include "Wrapper.h"
#include "../dsp/DrumGate.h"

class GateFace final : public ppj::Face {
 public:
  static constexpr int W = 1000, H = 324;

  explicit GateFace(ppj::FaceHost& host) : ppj::Face(host) {
    using namespace ppj;
    if (auto* p = dynamic_cast<ppj::Processor<pp::DrumGate>*>(host.processor)) gate_ = &p->dsp();
    if (gate_ != nullptr) seen_ = gate_->learnCount();

    knob("th", [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { crossKnob(g, r, a); }, circle(283, 253, 50));
    knob("rel", [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { tabKnob(g, r, a); }, circle(750, 268, 29), kRelStart, kRelEnd);
    auto small = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { smallKnob(g, r, a); };
    knob("hld", small, circle(706, 380, 13));
    knob("rng", small, circle(793, 380, 13));

    button("on", FaceButton::Toggle, [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { fp::batToggle(g, r.getCentre(), r.getHeight() * 0.95f, l.on, true); },
           circle(240, 380, 15));
    button("lrn", FaceButton::Toggle,
           [this](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) {
             const bool lit = l.on ? blink_ : flash_ > 0;
             learnLamp(g, r.getCentre(), r.getWidth() * 0.5f, lit, l.down);
           },
           circle(325, 373, 15));

    // The plate under the meter picks the source. Picking one loads that source's settings, so the
    // source is bound here through a hidden control (it keeps it out of the drawer) and the plate does the work.
    button("src", FaceButton::Select, [](juce::Graphics&, juce::Rectangle<float>, const FaceButton::Look&) {}, rect(0, 0, 1, 1)).setVisible(false);
    plate_ = std::make_unique<SourcePlate>(*this);
    addAndMakeVisible(*plate_);
    plate_->setBounds(rect(412, 296, 236, 76));
  }

  juce::Point<int> designSize() const override { return {W, H}; }

  ppj::FaceColours colours() const override {
    ppj::FaceColours c;
    c.drawer = juce::Colour(0xff1d1d1f);
    c.drawerInk = juce::Colour(0xffeceae4);
    c.drawerSoft = juce::Colour(0xffa09d96);
    c.accent = juce::Colour(0xffe0402a);
    c.knob = juce::Colour(0xff1a1a1a);
    return c;
  }

  void tick() override {
    ++frame_;
    // needle: key level, -60 to 0 dB
    const float key = gate_ ? gate_->keyDb() : -120.0f;
    const float next = ballistics(needle_, juce::jlimit(-0.04f, 1.04f, (key + 60.0f) / 60.0f), 0.45f, 0.10f);
    const bool open = gate_ != nullptr && gate_->isOpen();
    const float th = state().getRawParameterValue("th")->load();
    if (std::abs(next - needle_) > 0.001f || open != open_ || th != th_) {
      needle_ = next;
      open_ = open;
      th_ = th;
      repaint(rect(412, 178, 236, 118));
    }
    // Learn: the lamp blinks while it listens and stays lit a moment when it has finished
    const bool listening = gate_ != nullptr && gate_->learning();
    const bool b = listening ? (frame_ / 8) % 2 == 0 : true;
    if (b != blink_) blink_ = b, repaintLamp();
    if (gate_ != nullptr && gate_->learnCount() != seen_) {
      seen_ = gate_->learnCount();
      result_ = gate_->result();
      flash_ = 30 * 6;
      repaintLamp();
    }
    if (flash_ > 0 && --flash_ == 0) repaintLamp();
    const float prog = listening ? gate_->learnProgress() : -1.0f;
    const int src = juce::roundToInt(state().getRawParameterValue("src")->load());
    if (prog != progress_ || src != src_ || (flash_ > 0) != showing_) {
      progress_ = prog;
      src_ = src;
      showing_ = flash_ > 0;
      plate_->repaint();
    }
  }

  void paint(juce::Graphics& g) override {
    using namespace ppj::fp;
    const auto all = getLocalBounds().toFloat();
    const juce::Colour plateTop(0xffdedcd5), plateBottom(0xffc8c6be), ink(0xff2a2a2a), edge(0x90ffffff);

    // faceplate with its rack ears
    g.fillAll(juce::Colour(0xff1b1b1c));
    const auto plate = rounded(all, 4.0f * k());
    g.setGradientFill(juce::ColourGradient(plateTop, 0, 0, plateBottom, 0, all.getBottom(), false));
    g.fillPath(plate);
    grain(g, plate, 0.07f, 63);
    scratches(g, plate, juce::Colours::white, 60, 0.18f, 64);
    // brushed sheen across the middle
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00ffffff), 0, 0, juce::Colour(0x00ffffff), all.getRight(), 0, false));
    {
      juce::ColourGradient sheen(juce::Colour(0x00ffffff), 0, 0, juce::Colour(0x00ffffff), all.getRight(), 0, false);
      sheen.addColour(0.45, juce::Colour(0x28ffffff));
      g.setGradientFill(sheen);
      g.fillPath(plate);
    }
    for (float x : {148.0f, 877.0f}) {  // where the ears meet the front panel
      const float px = X(x);
      g.setColour(juce::Colour(0x38000000));
      g.fillRect(px - 0.5f, 0.0f, 1.2f, all.getHeight());
      g.setColour(juce::Colour(0x70ffffff));
      g.fillRect(px + 0.9f, 0.0f, 1.0f, all.getHeight());
    }
    for (float y : {236.0f, 350.0f}) {  // ear slots
      for (bool left : {true, false}) {
        const auto s = left ? rectf(76, y - 5, 36, 10) : rectf(913, y - 5, 36, 10);
        g.setColour(juce::Colour(0x60ffffff));
        g.fillRoundedRectangle(s.translated(0, 1.2f), s.getHeight() * 0.5f);
        g.setColour(juce::Colour(0xff151516));
        g.fillRoundedRectangle(s, s.getHeight() * 0.5f);
      }
    }
    bevel(g, all, 4.0f * k(), 2.0f, 0.5f, 0.35f);
    for (auto p : {pt(182, 178), pt(182, 404), pt(838, 174), pt(838, 404)}) screw(g, p, 4.2f * k(), juce::Colour(0xff6e6d69), 0.3f + p.x * 0.013f);

    // threshold
    dotScale(g, pt(283, 253), 75.0f * k(), 11, 2.0f * k(), juce::Colour(0xff151515));
    engraved(g, "-80", rectf(186, 302, 40, 14), 10.5f * k(), ink, edge, true);
    engraved(g, "0 dB", rectf(334, 302, 44, 14), 10.5f * k(), ink, edge, true);
    engraved(g, "THRESHOLD", rectf(223, 330, 120, 16), 12.5f * k(), ink, edge, true, juce::Justification::centred, 0.04f);
    text(g, "TONEWERX", rectf(150, 350, 70, 10), 7.0f * k(), juce::Colour(0xff4a4945), true, juce::Justification::centred, 0.28f);
    engraved(g, "ON / OFF", rectf(210, 403, 60, 12), 8.0f * k(), ink, edge, true);
    engraved(g, "LEARN", rectf(295, 403, 60, 12), 8.0f * k(), ink, edge, true);

    // release
    dotScale(g, pt(750, 268), 55.0f * k(), 9, 1.8f * k(), juce::Colour(0xff151515), kRelStart, kRelEnd);
    engraved(g, "FAST", rectf(672, 190, 40, 12), 9.5f * k(), ink, edge, true);
    engraved(g, "SLOW", rectf(818, 298, 40, 12), 9.5f * k(), ink, edge, true);
    engraved(g, "RELEASE", rectf(698, 329, 100, 16), 12.5f * k(), ink, edge, true, juce::Justification::centred, 0.04f);
    for (float x : {706.0f, 793.0f}) {
      for (float dx : {-21.0f, 21.0f}) {
        const auto d = pt(x + dx, 387);
        g.setColour(juce::Colour(0xff151515));
        g.fillEllipse(d.x - 2.0f, d.y - 2.0f, 4.0f, 4.0f);
      }
    }
    engraved(g, "HOLD", rectf(676, 403, 60, 12), 8.0f * k(), ink, edge, true);
    engraved(g, "RANGE", rectf(763, 403, 60, 12), 8.0f * k(), ink, edge, true);

    meter(g);
    engraved(g, "DRUM GATE", rectf(430, 384, 200, 26), 23.0f * k(), juce::Colour(0xff262626), edge, true, juce::Justification::centred, 0.02f);
  }

 private:
  static constexpr float kRelStart = ppj::fp::kPi * 1.70f, kRelEnd = ppj::fp::kPi * 2.62f;

  // measured on the reference (1024 x 576 render, panel from x 80 to 945, y 148 to 428)
  static constexpr float k() { return 1000.0f / 865.0f; }
  static float X(float x) { return (x - 80.0f) * k(); }
  static float Y(float y) { return (y - 148.0f) * k(); }
  static juce::Point<float> pt(float x, float y) { return {X(x), Y(y)}; }
  static juce::Rectangle<float> rectf(float x, float y, float w, float h) { return {X(x), Y(y), w * k(), h * k()}; }
  static juce::Rectangle<int> rect(float x, float y, float w, float h) { return rectf(x, y, w, h).toNearestInt(); }
  static juce::Rectangle<int> circle(float x, float y, float r) { return rect(x - r, y - r, 2 * r, 2 * r); }

  void repaintLamp() { repaint(rect(300, 348, 50, 50)); }

  // ---- the meter: key level on a cream face behind glass, the threshold marked in red

  void meter(juce::Graphics& g) {
    using namespace ppj::fp;
    const auto frame = rectf(412, 178, 236, 194);
    dropShadow(g, rounded(frame, 6.0f), 8.0f, {0, 3}, 0.55f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2e2e2e), frame.getX(), frame.getY(), juce::Colour(0xff060606), frame.getX(), frame.getBottom(), false));
    g.fillRoundedRectangle(frame, 6.0f);
    const auto face = rectf(419, 185, 222, 114);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff6f2e6), face.getCentreX(), face.getY() + face.getHeight() * 0.8f, juce::Colour(0xffd9d3c2), face.getX(), face.getY(),
                                           true));
    g.fillRect(face);
    const juce::Colour ink(0xff1e1e1e), red(0xffd2261c);
    {
      juce::Graphics::ScopedSaveState s(g);
      g.reduceClipRegion(face.toNearestInt());
      const auto pivot = pt(530, 332);
      const float r0 = 112.0f * k(), r1 = 123.0f * k();
      const float a0 = -0.70f, a1 = 0.70f;
      auto angle = [&](float pos) { return a0 + (a1 - a0) * pos; };
      juce::Path arc;
      arc.addCentredArc(pivot.x, pivot.y, r0, r0, 0.0f, a0, a1, true);
      g.setColour(ink);
      g.strokePath(arc, juce::PathStrokeType(1.3f));
      // a comb of cells between the two arcs, like the reference's scale
      for (int i = 0; i <= 20; ++i) {
        const float a = angle(static_cast<float>(i) / 20.0f);
        const bool major = i % 4 == 0;
        const auto p = polar(pivot, r0, a), q = polar(pivot, major ? r1 + 2.0f * k() : r1, a);
        g.setColour(i >= 18 ? red : ink);
        g.drawLine(p.x, p.y, q.x, q.y, major ? 1.6f : 1.0f);
      }
      juce::Path outer;
      outer.addCentredArc(pivot.x, pivot.y, r1, r1, 0.0f, a0, angle(0.9f), true);
      g.setColour(ink);
      g.strokePath(outer, juce::PathStrokeType(1.0f));
      juce::Path hot;
      hot.addCentredArc(pivot.x, pivot.y, r1, r1, 0.0f, angle(0.9f), a1, true);
      g.setColour(red);
      g.strokePath(hot, juce::PathStrokeType(2.0f));
      const char* nums[] = {"-60", "-48", "-36", "-24", "-12", "0"};
      for (int i = 0; i < 6; ++i) {
        const auto t = polar(pivot, r1 + 9.0f * k(), angle(static_cast<float>(i) / 5.0f));
        text(g, nums[i], {t.x - 14.0f, t.y - 6.0f, 28.0f, 12.0f}, 7.6f * k(), i == 5 ? red : ink, false, juce::Justification::centred, 0.0f);
      }
      // threshold marker
      const float thPos = juce::jlimit(0.0f, 1.0f, (th_ + 60.0f) / 60.0f);
      juce::Path tri;
      tri.addTriangle(0.0f, -r0 + 1.0f, -4.0f, -r0 + 9.0f, 4.0f, -r0 + 9.0f);
      tri.applyTransform(juce::AffineTransform::rotation(angle(thPos)).translated(pivot));
      g.setColour(red);
      g.fillPath(tri);
      // captions and the open lamp, where the reference has its badge
      text(g, "DRUM GATE", rectf(470, 251, 120, 14), 10.5f * k(), ink, true, juce::Justification::centred, 0.02f);
      text(g, "DB KEY LEVEL", rectf(470, 265, 120, 11), 7.6f * k(), ink.withAlpha(0.8f), false, juce::Justification::centred, 0.06f);
      const auto lamp = pt(530, 240);
      const float lr = 3.6f * k();
      if (open_) {
        g.setGradientFill(juce::ColourGradient(juce::Colour(0x8838d060), lamp, juce::Colour(0x0038d060), lamp.translated(lr * 3.5f, 0), true));
        g.fillEllipse(lamp.x - lr * 3.5f, lamp.y - lr * 3.5f, lr * 7.0f, lr * 7.0f);
      }
      g.setColour(juce::Colour(0xff202020));
      g.fillEllipse(lamp.x - lr - 1.0f, lamp.y - lr - 1.0f, 2 * lr + 2.0f, 2 * lr + 2.0f);
      g.setGradientFill(juce::ColourGradient(open_ ? juce::Colour(0xffd8ffd0) : juce::Colour(0xff4c5a4a), lamp.x - lr * 0.3f, lamp.y - lr * 0.4f,
                                             open_ ? juce::Colour(0xff28a040) : juce::Colour(0xff1e261d), lamp.x + lr, lamp.y + lr, true));
      g.fillEllipse(lamp.x - lr, lamp.y - lr, 2 * lr, 2 * lr);
      text(g, "OPEN", {lamp.x + lr + 3.0f, lamp.y - 5.0f, 30.0f, 10.0f}, 6.5f * k(), ink.withAlpha(0.8f), true, juce::Justification::centredLeft, 0.08f);
      // needle: red, pivoting behind the plate
      const float a = angle(needle_);
      const auto tip = polar(pivot, r1 + 1.0f * k(), a), base = polar(pivot, 30.0f * k(), a);
      g.setColour(juce::Colour(0x38000000));
      g.drawLine(base.x + 2.0f, base.y + 2.0f, tip.x + 2.0f, tip.y + 2.0f, 1.6f);
      g.setColour(red);
      g.drawLine(base.x, base.y, tip.x, tip.y, 1.5f);
      // glass
      g.setGradientFill(juce::ColourGradient(juce::Colour(0x50ffffff), face.getX(), face.getY(), juce::Colour(0x00ffffff), face.getX(), face.getCentreY(), false));
      g.fillRect(face);
      g.setColour(juce::Colour(0x40000000));
      g.fillRect(face.withHeight(3.0f));
    }
  }

  // ---- the source plate

  struct SourcePlate : juce::Component, juce::SettableTooltipClient {
    explicit SourcePlate(GateFace& f) : face(f) {
      setMouseCursor(juce::MouseCursor::PointingHandCursor);
      setTooltip("Pick what this track is: its settings load. Then press Learn while it plays.");
    }

    void paint(juce::Graphics& g) override {
      using namespace ppj::fp;
      const auto r = getLocalBounds().toFloat();
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff262626), 0, 0, juce::Colour(0xff0d0d0d), 0, r.getBottom(), false));
      g.fillRect(r);
      grain(g, rounded(r, 0.0f), 0.30f, 71, true);
      g.setColour(juce::Colour(0x30ffffff));
      g.fillRect(r.withHeight(1.0f));
      const float s = r.getWidth() / 236.0f;
      for (auto p : {juce::Point<float>(20 * s, 13 * s), juce::Point<float>(r.getWidth() - 20 * s, 13 * s)}) screw(g, p, 5.0f * s, juce::Colour(0xff3a3a3a), 0.8f);
      if (over) {
        g.setColour(juce::Colour(0x14ffffff));
        g.fillRect(r);
      }
      const juce::Colour soft(0xff8d8a84), white(0xfff0ede6), amber(0xfff3b23c);
      text(g, "SOURCE", {0, 6 * s, r.getWidth(), 10 * s}, 7.5f * s, soft, true, juce::Justification::centred, 0.25f);
      const auto names = juce::StringArray::fromTokens(pp::DrumGate::info().params[pp::DrumGate::SRC].choices, "|", "");
      const juce::String name = names[juce::jlimit(0, names.size() - 1, face.src_)].toUpperCase();
      text(g, name, {0, 18 * s, r.getWidth() - 0, 24 * s}, 19.0f * s, white, true, juce::Justification::centred, 0.10f);
      // a small arrow says it opens a menu
      const float tw = juce::GlyphArrangement::getStringWidth(font(19.0f * s, true, 0.10f), name);
      juce::Path arrow;
      const float ax = r.getCentreX() + tw * 0.5f + 8 * s, ay = 30 * s;
      arrow.addTriangle(ax, ay - 2.5f * s, ax + 7 * s, ay - 2.5f * s, ax + 3.5f * s, ay + 2.5f * s);
      g.setColour(soft);
      g.fillPath(arrow);

      juce::String status;
      juce::Colour statusColour = soft;
      if (face.progress_ >= 0.0f) {
        status = "LISTENING  " + juce::String(juce::roundToInt(face.progress_ * 100.0f)) + " %";
        statusColour = amber;
        const auto bar = juce::Rectangle<float>(r.getWidth() * 0.2f, 63 * s, r.getWidth() * 0.6f, 3 * s);
        g.setColour(juce::Colour(0xff333333));
        g.fillRoundedRectangle(bar, 1.5f * s);
        g.setColour(amber);
        g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * face.progress_), 1.5f * s);
      } else if (face.showing_) {
        switch (face.result_) {
          case pp::DrumGate::Success: status = "LEARNED: THRESHOLD, HOLD, RELEASE", statusColour = juce::Colour(0xff7fd88a); break;
          case pp::DrumGate::NoContrast: status = "HITS TOO CLOSE TO THE BLEED", statusColour = amber; break;
          default: status = "NO CLEAR HITS HEARD", statusColour = amber; break;
        }
      } else {
        status = "PRESS LEARN WHILE IT PLAYS";
      }
      text(g, status, {0, 46 * s, r.getWidth(), 12 * s}, 7.6f * s, statusColour, true, juce::Justification::centred, 0.08f);
    }

    void mouseEnter(const juce::MouseEvent&) override { over = true, repaint(); }
    void mouseExit(const juce::MouseEvent&) override { over = false, repaint(); }
    void mouseDown(const juce::MouseEvent&) override {
      juce::PopupMenu m;
      const auto names = juce::StringArray::fromTokens(pp::DrumGate::info().params[pp::DrumGate::SRC].choices, "|", "");
      m.addSectionHeader("What is this track?");
      for (int i = 0; i < names.size(); ++i) m.addItem(i + 1, names[i], true, i == face.src_);
      juce::Component::SafePointer<SourcePlate> safe(this);
      m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [safe](int id) {
        if (safe != nullptr && id > 0) safe->face.host_.loadPreset(id - 1);  // presets are in source order
      });
    }

    GateFace& face;
    bool over = false;
  };

  // ---- knobs drawn for this face

  /** The big threshold knob: knurled black rim, a recessed centre with a cross-shaped grip, a white dot. */
  static void crossKnob(juce::Graphics& g, juce::Rectangle<float> b, float angle) {
    using namespace ppj::fp;
    const auto c = b.getCentre();
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    knobShadow(g, c, r, 0.65f, 0.16f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3a3a), c.x, c.y - r, juce::Colour(0xff070707), c.x, c.y + r, false));
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    for (int i = 0; i < 60; ++i) {  // knurl
      const float a = angle + 2 * kPi * static_cast<float>(i) / 60.0f;
      const auto p = polar(c, r * 0.80f, a), q = polar(c, r * 0.985f, a);
      const float lit = 0.5f + 0.5f * std::cos(a + 0.7f);
      g.setColour(juce::Colour::greyLevel(0.08f + 0.32f * lit));
      g.drawLine(p.x, p.y, q.x, q.y, 1.3f);
    }
    // recessed centre
    const float ir = r * 0.70f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff050505), c.x, c.y - ir, juce::Colour(0xff2c2c2c), c.x, c.y + ir, false));
    g.fillEllipse(c.x - ir, c.y - ir, 2 * ir, 2 * ir);
    const float fr = ir * 0.93f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3c3c3c), c.x - fr * 0.6f, c.y - fr * 0.8f, juce::Colour(0xff121212), c.x + fr * 0.6f, c.y + fr * 0.8f, false));
    g.fillEllipse(c.x - fr, c.y - fr, 2 * fr, 2 * fr);
    // the cross grip
    for (int k = 0; k < 2; ++k) {
      juce::Path bar;
      const float len = fr * 0.92f, w = fr * 0.17f;
      bar.addRoundedRectangle(-len, -w, 2 * len, 2 * w, w);
      const auto t = juce::AffineTransform::rotation(angle + kPi * 0.5f * static_cast<float>(k)).translated(c);
      g.setColour(juce::Colour(0x80000000));
      g.fillPath(bar, t.translated(1.5f, 2.5f));
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4a4a4a), c.x, c.y - fr, juce::Colour(0xff0a0a0a), c.x, c.y + fr, false));
      g.fillPath(bar, t);
      g.setColour(juce::Colour(0x24ffffff));
      g.strokePath(bar, juce::PathStrokeType(0.8f), t);
    }
    const float hr = fr * 0.20f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff555555), c.x - hr, c.y - hr, juce::Colour(0xff0c0c0c), c.x + hr, c.y + hr, false));
    g.fillEllipse(c.x - hr, c.y - hr, 2 * hr, 2 * hr);
    g.setColour(juce::Colour(0xff050505));
    g.fillEllipse(c.x - hr * 0.35f, c.y - hr * 0.35f, hr * 0.7f, hr * 0.7f);
    // pointer dot on the rim
    const auto d = polar(c, r * 0.89f, angle);
    const float dr = juce::jmax(2.0f, r * 0.055f);
    g.setColour(juce::Colour(0xfff6f6f2));
    g.fillEllipse(d.x - dr, d.y - dr, 2 * dr, 2 * dr);
  }

  /** The release knob: glossy black with a knurled skirt and a white tab sticking out as the pointer. */
  static void tabKnob(juce::Graphics& g, juce::Rectangle<float> b, float angle) {
    using namespace ppj::fp;
    const auto c = b.getCentre();
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    // the tab, under the body
    {
      juce::Path tab;
      tab.addRoundedRectangle(-r * 0.16f, -r * 1.22f, r * 0.32f, r * 0.7f, r * 0.08f);
      const auto t = juce::AffineTransform::rotation(angle).translated(c);
      g.setColour(juce::Colour(0x70000000));
      g.fillPath(tab, t.translated(1.5f, 2.5f));
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3a3a), c.x - r, c.y - r, juce::Colour(0xff050505), c.x + r, c.y + r, false));
      g.fillPath(tab, t);
      juce::Path stripe;
      stripe.addRectangle(-r * 0.05f, -r * 1.18f, r * 0.10f, r * 0.42f);
      g.setColour(juce::Colour(0xfff4f4f0));
      g.fillPath(stripe, t);
    }
    knobShadow(g, c, r, 0.7f, 0.2f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2e2e2e), c.x, c.y - r, juce::Colour(0xff030303), c.x, c.y + r, false));
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    for (int i = 0; i < 44; ++i) {
      const float a = angle + 2 * kPi * static_cast<float>(i) / 44.0f;
      const auto p = polar(c, r * 0.84f, a), q = polar(c, r * 0.99f, a);
      const float lit = 0.5f + 0.5f * std::cos(a + 0.8f);
      g.setColour(juce::Colour::greyLevel(0.06f + 0.30f * lit));
      g.drawLine(p.x, p.y, q.x, q.y, 1.1f);
    }
    const float tr = r * 0.80f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3e3e3e), c.x - tr * 0.5f, c.y - tr * 0.8f, juce::Colour(0xff060606), c.x + tr * 0.5f, c.y + tr * 0.8f, false));
    g.fillEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x55ffffff), c.x - tr * 0.3f, c.y - tr * 0.6f, juce::Colour(0x00ffffff), c.x, c.y, true));
    g.fillEllipse(c.x - tr * 0.75f, c.y - tr * 0.85f, tr * 1.0f, tr * 0.7f);
  }

  /** Small black knob with a grey cap and a white line. */
  static void smallKnob(juce::Graphics& g, juce::Rectangle<float> b, float angle) {
    using namespace ppj::fp;
    const auto c = b.getCentre();
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    knobShadow(g, c, r, 0.65f, 0.2f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff8a8a86), c.x - r, c.y - r, juce::Colour(0xff2a2a28), c.x + r, c.y + r, false));
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    const float tr = r * 0.80f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3a3a), c.x - tr * 0.5f, c.y - tr * 0.8f, juce::Colour(0xff080808), c.x + tr * 0.5f, c.y + tr * 0.8f, false));
    g.fillEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr);
    const auto p0 = polar(c, tr * 0.05f, angle), p1 = polar(c, tr * 0.95f, angle);
    g.setColour(juce::Colour(0xfff2f2ee));
    g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(1.6f, r * 0.16f));
  }

  /** The Learn lamp: chrome bezel, amber lens, glowing when lit. */
  static void learnLamp(juce::Graphics& g, juce::Point<float> c, float r, bool lit, bool down) {
    using namespace ppj::fp;
    g.setColour(juce::Colour(0x50000000));
    g.fillEllipse(c.x - r + 1.0f, c.y - r + 2.0f, 2 * r, 2 * r);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff4f4f0), c.x - r, c.y - r, juce::Colour(0xff55544f), c.x + r, c.y + r, false));
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    const float br = r * 0.80f;
    g.setColour(juce::Colour(0xff1a1a1a));
    g.fillEllipse(c.x - br, c.y - br, 2 * br, 2 * br);
    const float lr = r * (down ? 0.66f : 0.70f);
    const juce::Colour lens(0xffff7a2a);
    if (lit) {
      g.setGradientFill(juce::ColourGradient(lens.withAlpha(0.55f), c, lens.withAlpha(0.0f), c.translated(r * 2.6f, 0), true));
      g.fillEllipse(c.x - r * 2.6f, c.y - r * 2.6f, r * 5.2f, r * 5.2f);
    }
    const juce::Colour body = lit ? lens : juce::Colour(0xff5a2a16);
    g.setGradientFill(juce::ColourGradient(lit ? juce::Colour(0xfffff0c8) : body.brighter(0.5f), c.x - lr * 0.2f, c.y - lr * 0.3f, body.darker(0.7f), c.x + lr, c.y + lr, true));
    g.fillEllipse(c.x - lr, c.y - lr, 2 * lr, 2 * lr);
    g.setColour(juce::Colour(0x99ffffff));
    g.fillEllipse(c.x - lr * 0.55f, c.y - lr * 0.6f, lr * 0.5f, lr * 0.35f);
  }

  pp::DrumGate* gate_ = nullptr;
  std::unique_ptr<SourcePlate> plate_;
  float needle_ = 0.0f, th_ = -30.0f, progress_ = -1.0f;
  bool open_ = false, blink_ = true, showing_ = false;
  int frame_ = 0, seen_ = 0, result_ = 0, flash_ = 0, src_ = -1;
};
