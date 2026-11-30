// Color Limiter's window: a sage-grey limiting amplifier in a walnut box. One big knob in a dashed
// bezel, a horizontal gain-reduction meter, two hex-nut lamps and two small knobs.
#pragma once

#include "Faceplate.h"

class LimiterFace final : public ppj::Face {
 public:
  static constexpr int W = 450, H = 600;

  explicit LimiterFace(ppj::FaceHost& host) : ppj::Face(host) {
    using namespace ppj;
    knob("th", [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::bezelKnob(g, r, a); }, circle(145, 192, 72));
    auto small = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::dotKnob(g, r, a); };
    knob("co", small, circle(87, 305, 22));
    knob("out", small, circle(205, 305, 22));
    auto lamp = [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { fp::hexLamp(g, r.getCentre(), r.getWidth() * 0.5f, l.on); };
    button("on", FaceButton::Toggle, lamp, circle(42, 140, 12));
    button("lm", FaceButton::Toggle, lamp, circle(248, 140, 12));
    button("rt", FaceButton::Cycle,
           [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) {
             const auto c = r.getCentre();
             const float rr = r.getWidth() * 0.5f;
             juce::Path hex;
             for (int i = 0; i < 6; ++i) {
               const auto p = fp::polar(c, rr, static_cast<float>(i) * fp::kPi / 3.0f + fp::kPi / 6.0f);
               if (i == 0) hex.startNewSubPath(p);
               else hex.lineTo(p);
             }
             hex.closeSubPath();
             fp::dropShadow(g, hex, 4.0f, {1, 2}, 0.5f);
             g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe0e0dc), c.x - rr, c.y - rr, juce::Colour(0xff5a5a56), c.x + rr, c.y + rr, false));
             g.fillPath(hex);
             g.setColour(l.down ? juce::Colour(0xff2a2a2a) : juce::Colour(0xff151515));
             g.fillEllipse(c.x - rr * 0.55f, c.y - rr * 0.55f, rr * 1.1f, rr * 1.1f);
             g.setColour(juce::Colour(0x50ffffff));
             for (int i = -1; i <= 1; ++i) g.drawLine(c.x - rr * 0.35f, c.y + i * rr * 0.2f, c.x + rr * 0.35f, c.y + i * rr * 0.2f, 0.8f);
           },
           circle(145, 305, 10));
  }

  juce::Point<int> designSize() const override { return {W, H}; }

  ppj::FaceColours colours() const override {
    ppj::FaceColours c;
    c.drawer = juce::Colour(0xff2a1b12);
    c.drawerInk = juce::Colour(0xffe6ebe4);
    c.drawerSoft = juce::Colour(0xffa8b3a6);
    c.accent = juce::Colour(0xfff0c060);
    c.knob = juce::Colour(0xff151515);
    return c;
  }

  void tick() override {
    // gain reduction in dB (0..24) as needle travel over the 18 dB scale, 0 dB at the right
    const float gr = host_.meter ? host_.meter() * 24.0f : 0.0f;
    const float target = juce::jlimit(0.0f, 1.0f, 1.0f - gr / 18.0f);
    const float next = ballistics(needle_, target, 0.5f, 0.15f);
    if (std::abs(next - needle_) > 0.001f) {
      needle_ = next;
      repaint(rect(62, 56, 168, 32));
    }
    const auto t = state().getParameter("rt")->getCurrentValueAsText();
    if (t != ratio_) {
      ratio_ = t;
      repaint(rect(110, 314, 70, 16));
    }
  }

  void paint(juce::Graphics& g) override {
    using namespace ppj::fp;
    const auto all = getLocalBounds().toFloat();
    // walnut box
    const auto box = rounded(all, 22.0f * k());
    wood(g, box, juce::Colour(0xff5a3420), 41, false);
    g.setColour(juce::Colour(0x60000000));
    g.drawRoundedRectangle(all.reduced(1.0f), 22.0f * k(), 2.0f);
    bevel(g, all.reduced(2.0f), 20.0f * k(), 4.0f, 0.18f, 0.5f);
    // recess and plate
    const auto plateR = rectf(18, 18, 254, 352);
    g.setColour(juce::Colour(0xff120a06));
    g.fillRoundedRectangle(plateR.expanded(4.0f), 6.0f);
    const auto plate = rounded(plateR, 4.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffd3dbd2), plateR.getX(), plateR.getY(), juce::Colour(0xffa9b4a8), plateR.getRight(), plateR.getBottom(), false));
    g.fillPath(plate);
    mottle(g, plate, juce::Colour(0xff7d8a7c), 50, 12.0f, 60.0f, 0.25f, 5);
    grain(g, plate, 0.16f, 6, true);
    scratches(g, plate, juce::Colours::white, 120, 0.35f, 7);
    scratches(g, plate, juce::Colours::black, 50, 0.15f, 8);
    bevel(g, plateR, 4.0f, 2.0f, 0.6f, 0.4f);
    for (auto p : {pt(32, 32), pt(258, 32), pt(32, 356), pt(258, 356)}) screw(g, p, 3.4f * k(), juce::Colour(0xff8a8f88), 0.4f + p.x * 0.01f);

    const juce::Colour ink(0xff1e2420), edge(0x80ffffff);
    // title
    {
      const auto r = rectf(40, 33, 210, 14);
      g.setFont(font(17.0f, true, 0.22f));
      const juce::String a = "COLOR", b = "  LIMITING AMPLIFIER";
      const float wa = juce::GlyphArrangement::getStringWidth(font(17.0f, true, 0.22f), a);
      const float wb = juce::GlyphArrangement::getStringWidth(font(11.5f, true, 0.16f), b);
      const float x0 = r.getCentreX() - (wa + wb) * 0.5f;
      engraved(g, a, {x0, r.getY(), wa + 4, r.getHeight()}, 17.0f, ink, edge, true, juce::Justification::centredLeft, 0.22f);
      engraved(g, b, {x0 + wa, r.getY() + 1.5f, wb + 4, r.getHeight()}, 11.5f, ink, edge, true, juce::Justification::centredLeft, 0.16f);
    }

    // horizontal meter
    {
      const auto frame = rectf(62, 56, 168, 32);
      dropShadow(g, rounded(frame, 5.0f), 6.0f, {0, 2}, 0.5f);
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2e2e2e), frame.getX(), frame.getY(), juce::Colour(0xff080808), frame.getX(), frame.getBottom(), false));
      g.fillRoundedRectangle(frame, 5.0f);
      const auto face = frame.reduced(6.0f * k(), 5.0f * k());
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff3f1e4), face.getCentreX(), face.getCentreY(), juce::Colour(0xffcfcab4), face.getX(), face.getY(), true));
      g.fillRoundedRectangle(face, 2.0f);
      const char* nums[] = {"-18", "-16", "-14", "-12", "-10", "-8", "-6", "-4", "-2", "0"};
      const auto scale = face.reduced(10.0f, 0.0f);
      for (int i = 0; i <= 18; ++i) {
        const float x = scale.getX() + scale.getWidth() * static_cast<float>(i) / 18.0f;
        const bool major = i % 2 == 0;
        g.setColour(juce::Colour(0xff222222));
        g.drawLine(x, face.getY() + 2.0f, x, face.getY() + (major ? 8.0f : 5.0f), major ? 1.2f : 0.8f);
        g.drawLine(x, face.getBottom() - (major ? 8.0f : 5.0f), x, face.getBottom() - 2.0f, major ? 1.2f : 0.8f);
        if (major) text(g, nums[i / 2], {x - 12.0f, face.getCentreY() - 7.0f, 24.0f, 14.0f}, 10.5f, juce::Colour(0xff1a1a1a), true, juce::Justification::centred, 0.0f);
      }
      const float nx = scale.getX() + scale.getWidth() * needle_;
      g.setColour(juce::Colour(0x40000000));
      g.fillRect(nx + 1.0f, face.getY(), 2.2f, face.getHeight());
      g.setColour(juce::Colour(0xffd0201a));
      g.fillRect(nx - 1.1f, face.getY(), 2.2f, face.getHeight());
      g.setGradientFill(juce::ColourGradient(juce::Colour(0x50ffffff), face.getX(), face.getY(), juce::Colour(0x00ffffff), face.getX(), face.getCentreY(), false));
      g.fillRect(face);
    }

    engraved(g, "POWER", rectf(22, 113, 40, 10), 10.0f, ink, edge, true);
    engraved(g, "MID / SIDE", rectf(218, 113, 60, 10), 10.0f, ink, edge, true);

    // the big knob's printed scale: threshold, -36 to 0 dB
    scaleNumbers(g, pt(145, 192), 82.0f * k(), {"-36", "", "-18", "", "0"}, 9.5f, ink, kStart, kEnd, true);
    engraved(g, "THRESHOLD", rectf(95, 276, 100, 12), 13.0f, ink, edge, true, juce::Justification::centred, 0.10f);
    engraved(g, "RATIO " + ratio_, rectf(110, 318, 70, 10), 9.5f, ink, edge, true);
    engraved(g, "COLOR", rectf(57, 339, 60, 12), 12.0f, ink, edge, true);
    engraved(g, "OUTPUT", rectf(175, 339, 60, 12), 12.0f, ink, edge, true);
    text(g, "TONEWERX", rectf(115, 350, 60, 10), 7.0f, juce::Colour(0xff3a423c), true, juce::Justification::centred, 0.3f);
  }

 private:
  // measured on the reference at 290 x 387
  static constexpr float k() { return 450.0f / 290.0f; }
  static juce::Point<float> pt(float x, float y) { return {x * k(), y * k()}; }
  static juce::Rectangle<float> rectf(float x, float y, float w, float h) { return {x * k(), y * k(), w * k(), h * k()}; }
  static juce::Rectangle<int> rect(float x, float y, float w, float h) { return rectf(x, y, w, h).toNearestInt(); }
  static juce::Rectangle<int> circle(float x, float y, float r) { return rect(x - r, y - r, 2 * r, 2 * r); }

  float needle_ = 1.0f;
  juce::String ratio_;
};
