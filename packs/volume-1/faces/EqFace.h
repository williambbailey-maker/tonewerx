// Tilt EQ's window: a teal powder-coated module with an orange side panel, black bakelite knobs,
// a level strip and a bottom row of trims and a mode display.
#pragma once

#include "Faceplate.h"

class EqFace final : public ppj::Face {
 public:
  static constexpr int W = 500, H = 702;

  explicit EqFace(ppj::FaceHost& host) : ppj::Face(host) {
    using namespace ppj;
    auto big = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::bakeliteKnob(g, r, a, true); };
    auto small = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::bakeliteKnob(g, r, a, true); };

    for (int i = 0; i < 4; ++i) {
      const auto& row = kBlue[i];
      knob(row.big, big, circle(85, kBlueY[i], 27));
      if (row.small != nullptr) knob(row.small, small, circle(163, kBlueY[i] + 22, 16));
      if (row.listen != nullptr)
        button(row.listen, FaceButton::Toggle, [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { fp::miniSlide(g, r, l.on); },
               rect(149, kBlueY[i] - 20, 26, 10));
    }
    for (int i = 0; i < 3; ++i) knob(kOrange[i].big, big, circle(256, kOrangeY[i], 26));

    auto trim = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::bakeliteKnob(g, r, a, true); };
    knob("ppig", trim, circle(64, 503, 11));
    knob("ppog", trim, circle(110, 503, 11));
    knob("out", trim, circle(275, 503, 11));
    button("on", FaceButton::Toggle, [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { fp::powerKey(g, r, l.on, juce::Colour(0xff1f5a70)); },
           rect(222, 496, 14, 14));
    button("tlm", FaceButton::Cycle,
           [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) {
             const float k = r.getHeight() / 17.0f;
             auto pill = r.withWidth(40.0f * k);
             g.setColour(juce::Colour(0x70000000));
             g.fillRoundedRectangle(pill.translated(0, 1.5f), pill.getHeight() * 0.5f);
             g.setGradientFill(juce::ColourGradient(juce::Colour(0xff050505), pill.getX(), pill.getY(), juce::Colour(0xff1c1c1c), pill.getX(), pill.getBottom(), false));
             g.fillRoundedRectangle(pill, pill.getHeight() * 0.5f);
             g.setColour(l.over ? juce::Colour(0xff6a6a6a) : juce::Colour(0xff3a3a3a));
             g.drawRoundedRectangle(pill.reduced(0.5f), pill.getHeight() * 0.5f, 1.0f);
             ppj::fp::text(g, l.text, pill, 7.2f * k, juce::Colour(0xfff0a060), false, juce::Justification::centred, 0.02f);
             const float kr = 9.0f * k;
             const float angle = ppj::fp::kStart + (ppj::fp::kEnd - ppj::fp::kStart) * juce::jlimit(0.0f, 1.0f, l.value / 3.0f);
             ppj::fp::bakeliteKnob(g, {r.getRight() - 2 * kr, r.getCentreY() - kr, 2 * kr, 2 * kr}, angle, true);
           },
           rect(147, 505, 58, 17));
  }

  juce::Point<int> designSize() const override { return {W, H}; }

  ppj::FaceColours colours() const override {
    ppj::FaceColours c;
    c.drawer = juce::Colour(0xff0f2c38);
    c.drawerInk = juce::Colour(0xffeef3f4);
    c.drawerSoft = juce::Colour(0xff8fb0bb);
    c.accent = juce::Colour(0xffe8802e);
    c.knob = juce::Colour(0xff141416);
    return c;
  }

  void tick() override {
    const float next = ballistics(level_, levelPos(-48.0f, 0.0f), 0.6f, 0.1f);
    if (std::abs(next - level_) > 0.004f) {
      level_ = next;
      repaint(rect(27, 463, 293, 15));
    }
  }

  void paint(juce::Graphics& g) override {
    using namespace ppj::fp;
    const auto all = getLocalBounds().toFloat();
    // chassis and side rails
    g.setColour(juce::Colour(0xff0b0b0c));
    g.fillRoundedRectangle(all, 6.0f);
    for (auto rail : {rectf(5, 62, 20, 473), rectf(322, 62, 20, 473)}) {
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff26262a), rail.getX(), 0, juce::Colour(0xff050506), rail.getRight(), 0, false));
      g.fillRect(rail);
      g.setColour(juce::Colour(0xff000000));
      g.fillRoundedRectangle(rail.reduced(rail.getWidth() * 0.32f, 18.0f), 3.0f);
      g.setColour(juce::Colour(0x18ffffff));
      g.drawRoundedRectangle(rail.reduced(rail.getWidth() * 0.32f, 18.0f), 3.0f, 1.0f);
    }

    const juce::Colour teal(0xff1f5a70), orange(0xffe07a2c);
    panel(g, rectf(27, 66, 180, 396), teal, 11);
    panel(g, rectf(208, 66, 112, 396), orange, 23);
    panel(g, rectf(27, 479, 293, 54), teal.darker(0.1f), 37);

    // level strip
    const auto strip = rectf(27, 463, 293, 15);
    g.setColour(juce::Colour(0xff060606));
    g.fillRect(strip);
    const auto ticks = strip.reduced(4.0f * k(), 3.5f * k());
    const int n = 96;
    for (int i = 0; i < n; ++i) {
      const float x = ticks.getX() + ticks.getWidth() * static_cast<float>(i) / static_cast<float>(n - 1);
      const bool lit = static_cast<float>(i) / static_cast<float>(n - 1) <= level_ && level_ > 0.001f;
      g.setColour(lit ? juce::Colour(0xfff6f6ee) : juce::Colour(0xff5c5c5c));
      g.fillRect(x - 0.6f, ticks.getY(), 1.2f, ticks.getHeight());
    }

    const juce::Colour white(0xfff2f2ee), ink(0xff1b1b1b);
    // headers
    engraved(g, "EQ", rectf(60, 73, 115, 14), 15.0f, white, juce::Colour(0x50000000), true);
    engraved(g, "TILT", rectf(215, 73, 70, 14), 13.0f, white, juce::Colour(0x50000000), true);
    // header power keys are decorative twins of the real one below; the plugin has one switch
    screw(g, pt(44, 84), 4.5f * k() * 0.6f, juce::Colour(0xff1a1a1a));
    screw(g, pt(304, 83), 4.5f * k() * 0.6f, juce::Colour(0xff1a1a1a));

    for (int i = 0; i < 4; ++i) {
      const auto& row = kBlue[i];
      const float y = kBlueY[i];
      text(g, "-", rectf(52, y + 18, 12, 12), 15.0f, white, true);
      text(g, "+", rectf(104, y + 18, 12, 12), 14.0f, white, true);
      engraved(g, row.label, rectf(45, y + 37, 80, 14), 12.5f, white, juce::Colour(0x50000000), true);
      if (row.small != nullptr) {
        text(g, "-", rectf(138, y + 30, 10, 10), 12.0f, white, true);
        text(g, "+", rectf(178, y + 30, 10, 10), 11.0f, white, true);
        engraved(g, row.smallLabel, rectf(138, y + 40, 50, 10), 8.5f, white, juce::Colour(0x50000000), true);
      }
      if (row.listen != nullptr) {
        curveIcon(g, pt(137, y - 15), i == 0, white);
        text(g, "SOLO", rectf(176, y - 20, 28, 10), 6.5f, white, true);
      }
    }
    screw(g, pt(42, 168), 2.6f * k(), juce::Colour(0xff141414));
    screw(g, pt(42, 355), 2.6f * k(), juce::Colour(0xff141414));
    screw(g, pt(191, 262), 2.6f * k(), juce::Colour(0xff141414));

    for (int i = 0; i < 3; ++i) {
      const float y = kOrangeY[i];
      text(g, "-", rectf(226, y + 18, 12, 12), 15.0f, ink, true);
      text(g, "+", rectf(275, y + 18, 12, 12), 14.0f, ink, true);
      engraved(g, kOrange[i].label, rectf(216, y + 33, 80, 12), 10.0f, white, juce::Colour(0x40000000), true);
      peakIcon(g, pt(290, y - 16), white);
    }
    screw(g, pt(306, 160), 2.6f * k(), juce::Colour(0xff141414));
    screw(g, pt(306, 330), 2.6f * k(), juce::Colour(0xff141414));

    // bottom row
    const char* labels[] = {"IN TRIM", "OUT TRIM", "POWER", "OUTPUT"};
    const float xs[] = {64, 110, 229, 275};
    for (int i = 0; i < 4; ++i) engraved(g, labels[i], rectf(xs[i] - 26, 519, 52, 10), 8.0f, white, juce::Colour(0x50000000), true);
    engraved(g, "LOUDNESS", rectf(146, 487, 60, 10), 8.5f, white, juce::Colour(0x50000000), true);
    screw(g, pt(37, 505), 2.4f * k(), juce::Colour(0xff141414));
    screw(g, pt(306, 505), 2.4f * k(), juce::Colour(0xff141414));
  }

 private:
  struct BlueRow {
    const char *big, *small, *listen, *label, *smallLabel;
  };
  static constexpr BlueRow kBlue[4] = {{"frh", "frsh", "flh", "HIGH CUT", "RES"},
                                       {"fsh", nullptr, nullptr, "HI SLOPE", nullptr},
                                       {"fsl", nullptr, nullptr, "LO SLOPE", nullptr},
                                       {"frl", "frsl", "fll", "LOW CUT", "RES"}};
  static constexpr float kBlueY[4] = {128, 218, 310, 400};
  struct OrangeRow {
    const char *big, *label;
  };
  static constexpr OrangeRow kOrange[3] = {{"tg", "TILT"}, {"trh", "HI RANGE"}, {"trl", "LO RANGE"}};
  static constexpr float kOrangeY[3] = {138, 258, 378};

  // The layout was measured on the reference at 337 x 473; everything scales from there.
  static constexpr float k() { return 500.0f / 337.0f; }
  static juce::Point<float> pt(float x, float y) { return {(x - 5.0f) * k(), (y - 62.0f) * k()}; }
  static juce::Rectangle<float> rectf(float x, float y, float w, float h) { return {(x - 5.0f) * k(), (y - 62.0f) * k(), w * k(), h * k()}; }
  static juce::Rectangle<int> rect(float x, float y, float w, float h) { return rectf(x, y, w, h).toNearestInt(); }
  static juce::Rectangle<int> circle(float x, float y, float r) { return rect(x - r, y - r, 2 * r, 2 * r); }

  static void panel(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, int seed) {
    using namespace ppj::fp;
    const auto p = rounded(r, 2.0f);
    g.setGradientFill(juce::ColourGradient(c.brighter(0.12f), r.getX(), r.getY(), c.darker(0.25f), r.getRight(), r.getBottom(), false));
    g.fillPath(p);
    mottle(g, p, c.darker(0.6f), 60, 10.0f, 46.0f, 0.35f, seed);
    mottle(g, p, c.brighter(0.5f), 40, 6.0f, 30.0f, 0.18f, seed + 1);
    grain(g, p, 0.22f, seed + 2, true);
    scratches(g, p, juce::Colours::white, 40, 0.12f, seed + 3);
    g.setColour(juce::Colour(0x50000000));
    g.drawRect(r, 1.0f);
  }

  static void curveIcon(juce::Graphics& g, juce::Point<float> c, bool shelf, juce::Colour col) {
    juce::Path p;
    if (shelf) {
      p.startNewSubPath(c.x - 7, c.y + 3);
      p.lineTo(c.x - 2, c.y + 3);
      p.quadraticTo(c.x + 1, c.y - 4, c.x + 7, c.y - 4);
    } else {
      p.startNewSubPath(c.x - 7, c.y - 4);
      p.quadraticTo(c.x - 1, c.y - 4, c.x + 2, c.y + 3);
      p.lineTo(c.x + 7, c.y + 3);
    }
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.3f));
  }

  static void peakIcon(juce::Graphics& g, juce::Point<float> c, juce::Colour col) {
    juce::Path p;
    p.startNewSubPath(c.x - 7, c.y + 4);
    p.quadraticTo(c.x - 2, c.y + 4, c.x, c.y - 5);
    p.quadraticTo(c.x + 2, c.y + 4, c.x + 7, c.y + 4);
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.3f));
  }

  float level_ = 0.0f;
};
