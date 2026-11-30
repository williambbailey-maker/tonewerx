// Dual Delay's window: a cream 19" rack unit. Delay section on the left with coloured-cap knobs,
// a VU and a grid of note-value keys in the middle, the tape and filter section on the right.
#pragma once

#include "Faceplate.h"

class DelayFace final : public ppj::Face {
 public:
  static constexpr int W = 1000, H = 422;

  explicit DelayFace(ppj::FaceHost& host) : ppj::Face(host) {
    using namespace ppj;
    const juce::Colour blue(0xff1f6fb8), orange(0xffe2922a), red(0xffcc2026);
    auto cap = [](juce::Colour c) { return [c](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::capKnob(g, r, a, c); }; };
    auto dark = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::capKnob(g, r, a, juce::Colour(0xff202020)); };

    // delay section
    knob("at", cap(blue), circle(211, 318, 12));
    knob("bt", cap(orange), circle(251, 318, 12));
    knob("sa", cap(red), circle(291, 318, 12));
    knob("aog", cap(blue), circle(211, 375, 12));
    knob("bog", cap(orange), circle(251, 375, 12));
    knob("pansp", cap(red), circle(291, 375, 12));
    key("aoo", FaceButton::Toggle, 203, 438, "");
    key("boo", FaceButton::Toggle, 228, 438, "");
    key("pong", FaceButton::Cycle, 253, 438, "");
    key("kall", FaceButton::Momentary, 278, 438, "");
    key("hold", FaceButton::Momentary, 303, 438, "");

    // centre
    knob("mix", dark, circle(349, 425, 12));
    knob("fb", cap(red), circle(391, 427, 17));
    knob("og", dark, circle(437, 425, 12));
    for (int d = 0; d < 2; ++d)
      for (const auto& q : kGrid) {
        auto& b = key(juce::String(d == 0 ? "a" : "b") + q.suffix, FaceButton::Toggle, kGridX[q.col], kGridY[q.row], kRowLetters[q.row]);
        grid_[d].push_back(&b);
      }
    for (int d = 0; d < 2; ++d) {
      pick_[d] = std::make_unique<Pick>(*this, d);
      addAndMakeVisible(*pick_[d]);
      pick_[d]->setBounds(keyRect(kGridX[4], kGridY[d]));
    }
    showGrid(0);

    // tape and filter
    knob("tape", cap(blue), circle(489, 323, 12));
    knob("tapelf", cap(orange), circle(530, 323, 12));
    knob("tapew", cap(red), circle(571, 323, 12));
    key("tapeoo", FaceButton::Toggle, 489, 362, "");
    key("tapews", FaceButton::Toggle, 530, 362, "");
    key("shold", FaceButton::Momentary, 571, 362, "");
    knob("fa", cap(blue), circle(505, 405, 12));
    knob("ff", cap(orange), circle(545, 405, 12));
    key("foo", FaceButton::Toggle, 505, 445, "");
    key("kfb", FaceButton::Momentary, 545, 445, "");
  }

  juce::Point<int> designSize() const override { return {W, H}; }

  ppj::FaceColours colours() const override {
    ppj::FaceColours c;
    c.drawer = juce::Colour(0xff1c1b19);
    c.drawerInk = juce::Colour(0xffefeae0);
    c.drawerSoft = juce::Colour(0xffa8a296);
    c.accent = juce::Colour(0xffe2922a);
    c.knob = juce::Colour(0xff1f6fb8);
    return c;
  }

  void tick() override {
    const float next = ballistics(needle_, levelPos(-30.0f, 3.0f), 0.3f, 0.12f);
    if (std::abs(next - needle_) > 0.001f) {
      needle_ = next;
      repaint(rect(331, 268, 122, 69));
    }
    const bool lit = state().getRawParameterValue("tapeoo")->load() > 0.5f;
    if (lit != tapeLit_) {
      tapeLit_ = lit;
      repaint(rect(577, 344, 12, 12));
    }
  }

  void paint(juce::Graphics& g) override {
    using namespace ppj::fp;
    const auto all = getLocalBounds().toFloat();
    // rack ears and faceplate
    const juce::Colour cream(0xffe9e4d6), creamDark(0xffd6cfbd);
    g.setGradientFill(juce::ColourGradient(cream.brighter(0.05f), 0, 0, creamDark, 0, all.getBottom(), false));
    g.fillRect(all);
    grain(g, rounded(all, 0.0f), 0.08f, 51);
    for (auto ear : {rectf(160, 260, 18, 195), rectf(604, 260, 18, 195)}) {
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xffdcd6c8), ear.getX(), 0, juce::Colour(0xffbdb6a6), ear.getRight(), 0, false));
      g.fillRect(ear);
      for (float y : {290.0f, 430.0f}) {
        const float ex = ear.getX() / k() + 160.0f;
        const auto s = rectf(ex + 3.0f, y, 12, 5);
        g.setColour(juce::Colour(0xff1a1a1a));
        g.fillRoundedRectangle(s, s.getHeight() * 0.5f);
      }
      g.setColour(juce::Colour(0x30000000));
      g.fillRect(ear.getRight() - 1.0f, ear.getY(), 1.0f, ear.getHeight());
    }
    // side orange tabs, as on the reference's case edge
    for (auto t : {rectf(161, 352, 16, 6), rectf(605, 352, 16, 6)}) {
      g.setColour(juce::Colour(0xffe2922a));
      g.fillRoundedRectangle(t, 2.0f);
    }
    // recessed section panels
    for (auto p : {rectf(183, 265, 135, 187), rectf(464, 265, 134, 187)}) {
      g.setColour(juce::Colour(0x22000000));
      g.fillRoundedRectangle(p.translated(0, 1.5f), 6.0f);
      g.setGradientFill(juce::ColourGradient(cream.brighter(0.04f), p.getX(), p.getY(), creamDark.darker(0.03f), p.getX(), p.getBottom(), false));
      g.fillRoundedRectangle(p, 6.0f);
      g.setColour(juce::Colour(0x50000000));
      g.drawRoundedRectangle(p, 6.0f, 1.0f);
      g.setColour(juce::Colour(0x80ffffff));
      g.drawRoundedRectangle(p.translated(0, 1.0f).reduced(1.0f), 6.0f, 0.8f);
    }

    const juce::Colour ink(0xff2a2824), edge(0x90ffffff);
    engraved(g, "DELAY SECTION", rectf(183, 274, 135, 12), 17.0f, ink, edge, false, juce::Justification::centred, 0.02f);
    engraved(g, "TAPE SECTION", rectf(464, 274, 134, 12), 17.0f, ink, edge, false, juce::Justification::centred, 0.02f);

    // delay knob scales and labels
    const char* top[] = {"A TIME", "B TIME", "SPRING"};
    const char* low[] = {"A LEVEL", "B LEVEL", "SPREAD"};
    const float xs[] = {211, 251, 291};
    for (int i = 0; i < 3; ++i) {
      tickScale(g, pt(xs[i], 318), 14.5f * k(), 16.5f * k(), 11, 1.0f, ink, 5, 1.2f * k());
      scaleNumbers(g, pt(xs[i], 318), 20.0f * k(), i < 2 ? juce::StringArray{"0", "", "500", "", "1K"} : juce::StringArray{"0", "", "50", "", "100"}, 8.0f, ink);
      engraved(g, top[i], rectf(xs[i] - 20, 337, 40, 10), 11.5f, ink, edge, false, juce::Justification::centred, 0.02f);
      tickScale(g, pt(xs[i], 375), 14.5f * k(), 16.5f * k(), 13, 1.0f, ink, 2, 1.2f * k());
      scaleNumbers(g, pt(xs[i], 375), 20.0f * k(), i < 2 ? juce::StringArray{"-24", "", "-9", "", "+6"} : juce::StringArray{"0", "", "50", "", "100"}, 8.0f, ink);
      engraved(g, low[i], rectf(xs[i] - 20, 396, 40, 10), 11.5f, ink, edge, false, juce::Justification::centred, 0.02f);
    }
    const char* keys[] = {"A ON", "B ON", "PONG", "KILL", "HOLD"};
    for (int i = 0; i < 5; ++i) engraved(g, keys[i], rectf(191 + 25.0f * i, 418, 24, 12), 9.5f, ink, edge, false, juce::Justification::centred, 0.0f);

    // centre: VU, grid, bottom knobs
    vuMeter(g, rectf(331, 268, 122, 69), needle_, false, juce::Colour(0xfffbf8ee), juce::Colour(0xffd8d0bc), juce::Colour(0xff1a1a1a), juce::Colour(0xffc8201a), "DUAL DELAY",
            "TONEWERX AUDIO PLUGINS");
    engraved(g, "QUANTIZE", rectf(331, 339, 122, 10), 12.0f, ink, edge, false, juce::Justification::centred, 0.30f);
    const char* cols[] = {"1/32", "1/16", "1/8", "1/4", "DELAY"};
    for (int i = 0; i < 5; ++i) engraved(g, cols[i], rectf(kGridX[i] - 14, 353, 28, 9), 11.0f, ink, edge, true, juce::Justification::centred, 0.0f);
    tickScale(g, pt(391, 427), 20.0f * k(), 22.0f * k(), 13, 1.0f, ink, 3, 1.0f * k());
    engraved(g, "MIX", rectf(330, 441, 38, 10), 11.0f, ink, edge, false);
    engraved(g, "FEEDBACK", rectf(366, 446, 50, 10), 11.0f, ink, edge, false);
    engraved(g, "OUTPUT", rectf(418, 441, 38, 10), 11.0f, ink, edge, false);

    // tape and filter
    const char* tt[] = {"TAPE", "LO-FI", "WOBBLE"};
    const float tx[] = {489, 530, 571};
    for (int i = 0; i < 3; ++i) engraved(g, tt[i], rectf(tx[i] - 22, 298, 44, 10), 11.5f, ink, edge, false, juce::Justification::centred, 0.02f);
    const char* tk[] = {"IN", "STEREO", "S.HOLD"};
    for (int i = 0; i < 3; ++i) engraved(g, tk[i], rectf(tx[i] - 18, 347, 36, 9), 9.5f, ink, edge, false, juce::Justification::centred, 0.0f);
    jewel(g, pt(583, 350), 2.6f * k(), juce::Colour(0xffff3a2a), tapeLit_);
    engraved(g, "FILTER", rectf(485, 383, 40, 10), 11.5f, ink, edge, false);
    engraved(g, "FREQ", rectf(525, 383, 40, 10), 11.5f, ink, edge, false);
    engraved(g, "ON", rectf(493, 427, 24, 9), 9.5f, ink, edge, false);
    engraved(g, "KILL FB", rectf(531, 427, 28, 9), 9.5f, ink, edge, false);
  }

 private:
  struct Q {
    const char* suffix;
    int col, row;
  };
  // note-value keys: columns 1/32, 1/16, 1/8, 1/4; rows straight, triplet, dotted
  static constexpr Q kGrid[10] = {{"q32", 0, 0}, {"qd32", 0, 2}, {"qt16", 1, 1}, {"q16", 1, 0}, {"qd16", 1, 2},
                                  {"qt8", 2, 1}, {"q8", 2, 0},   {"qd8", 2, 2},  {"qtq", 3, 1}, {"qq", 3, 0}};
  static constexpr float kGridX[5] = {343, 368, 391, 414, 437};
  static constexpr float kGridY[3] = {373, 388, 403};
  static constexpr const char* kRowLetters[3] = {"N", "T", "D"};

  /** A or B: which delay's note values the grid shows. Window state only, not a parameter. */
  struct Pick : juce::Component {
    Pick(DelayFace& f, int d) : face(f), index(d) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics& g) override { ppj::fp::keyCap(g, getLocalBounds().toFloat(), index == 0 ? "A" : "B", face.shown_ == index, down); }
    void mouseDown(const juce::MouseEvent&) override { down = true, face.showGrid(index); }
    void mouseUp(const juce::MouseEvent&) override { down = false, repaint(); }
    DelayFace& face;
    int index;
    bool down = false;
  };

  void showGrid(int d) {
    shown_ = d;
    for (int i = 0; i < 2; ++i)
      for (auto* b : grid_[i]) b->setVisible(i == d);
    for (auto& p : pick_)
      if (p) p->repaint();
  }

  ppj::FaceButton& key(const juce::String& id, ppj::FaceButton::Mode mode, float x, float y, const juce::String& letter) {
    return button(id, mode, [letter](juce::Graphics& g, juce::Rectangle<float> r, const ppj::FaceButton::Look& l) { ppj::fp::keyCap(g, r, letter, l.on || l.down, l.down); },
                  keyRect(x, y));
  }

  // measured on the reference at 462 x 195, origin at its top-left corner (160, 260)
  static constexpr float k() { return 1000.0f / 462.0f; }
  static juce::Point<float> pt(float x, float y) { return {(x - 160.0f) * k(), (y - 260.0f) * k()}; }
  static juce::Rectangle<float> rectf(float x, float y, float w, float h) { return {(x - 160.0f) * k(), (y - 260.0f) * k(), w * k(), h * k()}; }
  static juce::Rectangle<int> rect(float x, float y, float w, float h) { return rectf(x, y, w, h).toNearestInt(); }
  static juce::Rectangle<int> circle(float x, float y, float r) { return rect(x - r, y - r, 2 * r, 2 * r); }
  static juce::Rectangle<int> keyRect(float x, float y) { return rect(x - 6.5f, y - 6.5f, 13, 13); }

  float needle_ = 0.0f;
  bool tapeLit_ = true;
  int shown_ = 0;
  std::vector<ppj::FaceButton*> grid_[2];
  std::unique_ptr<Pick> pick_[2];
};
