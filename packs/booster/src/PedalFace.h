// Loop Lab Booster's window: a cream stompbox. Three brass knobs down the middle, two black
// trim knobs and a lamp switch on the right, the name running up the left beside a red level strip.
#pragma once

#include "Faceplate.h"

class PedalFace final : public ppj::Face {
 public:
  static constexpr int W = 460, H = 620;

  explicit PedalFace(ppj::FaceHost& host) : ppj::Face(host) {
    using namespace ppj;
    auto gold = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::goldKnob(g, r, a); };
    auto black = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::scallopKnob(g, r, a); };
    for (int i = 0; i < 3; ++i) knob(kGold[i].id, gold, centred(kGoldX, kGoldY[i], kGoldR));
    knob("input", black, centred(kTrimX, kTrimY[0], kTrimR));
    knob("crunch", black, centred(kTrimX, kTrimY[1], kTrimR));
    button("type", FaceButton::Cycle,
           [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) {
             // a black housing with an amber lamp that lights for the two digital types
             const auto hr = r.withSizeKeepingCentre(34, 52);
             fp::dropShadow(g, fp::rounded(hr, 8.0f), 6.0f, {1, 3}, 0.5f);
             g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3a3a), hr.getX(), hr.getY(), juce::Colour(0xff0a0a0a), hr.getX(), hr.getBottom(), false));
             g.fillRoundedRectangle(hr, 8.0f);
             g.setColour(juce::Colour(0x40ffffff));
             g.drawRoundedRectangle(hr.reduced(0.5f), 8.0f, 0.8f);
             const bool lit = juce::roundToInt(l.value) != 0;
             fp::jewel(g, {hr.getCentreX(), hr.getY() + 15.0f}, 9.5f, juce::Colour(0xffffc23a), lit);
             fp::text(g, "ON", {hr.getX(), hr.getY() + 29.0f, hr.getWidth(), 14.0f}, 9.5f, juce::Colour(0xffeeeae0), true);
           },
           centred(kTrimX, kLampY, 30).withSizeKeepingCentre(40, 60));
  }

  juce::Point<int> designSize() const override { return {W, H}; }

  ppj::FaceColours colours() const override {
    ppj::FaceColours c;
    c.drawer = juce::Colour(0xff241a15);
    c.drawerInk = juce::Colour(0xfff3eee2);
    c.drawerSoft = juce::Colour(0xffb59f86);
    c.accent = juce::Colour(0xffd9a560);
    c.knob = juce::Colour(0xff111111);
    return c;
  }

  void tick() override {
    const float target = levelPos(-42.0f, 0.0f);
    const float next = ballistics(level_, target, 0.6f, 0.08f);
    if (std::abs(next - level_) > 0.002f) {
      level_ = next;
      repaint(strip().expanded(12).toNearestInt());
    }
    const auto t = state().getParameter("type")->getCurrentValueAsText();
    if (t != typeText_) {
      typeText_ = t;
      repaint();
    }
  }

  void paint(juce::Graphics& g) override {
    using namespace ppj::fp;
    const auto all = getLocalBounds().toFloat();
    // enclosure rim
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff6a4434), 0, 0, juce::Colour(0xff2a1810), 0, all.getBottom(), false));
    g.fillRoundedRectangle(all, 22.0f);
    // cream plate
    const auto plate = all.reduced(8.0f);
    const auto platePath = rounded(plate, 18.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff6f1e6), plate.getX(), plate.getY(), juce::Colour(0xffe2d9c6), plate.getRight(), plate.getBottom(), false));
    g.fillPath(platePath);
    grain(g, platePath, 0.10f, 3);
    bevel(g, plate, 18.0f, 3.0f, 0.7f, 0.25f);
    // raised inner panel
    const auto inner = plate.reduced(24.0f, 22.0f);
    g.setColour(juce::Colour(0x18000000));
    g.drawRoundedRectangle(inner.translated(0, 1.5f), 14.0f, 2.0f);
    g.setColour(juce::Colour(0x90ffffff));
    g.drawRoundedRectangle(inner, 14.0f, 1.2f);

    for (float x : {30.0f, 430.0f})
      for (float y : {129.0f, 473.0f}) screw(g, {x, y}, 7.5f, juce::Colour(0xff222222), 0.5f + x * 0.01f);

    // level strip
    const auto s = strip();
    g.setColour(juce::Colour(0xff151515));
    g.fillRoundedRectangle(s.expanded(4.0f), 4.0f);
    g.setColour(juce::Colour(0xff6c5a48));
    g.drawRoundedRectangle(s.expanded(4.0f), 4.0f, 1.2f);
    g.setColour(juce::Colour(0xff2a0a08));
    g.fillRect(s);
    const float h = s.getHeight() * juce::jlimit(0.0f, 1.0f, level_);
    if (h > 0.5f) {
      const auto lit = s.withTop(s.getBottom() - h);
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xffff8a70), lit.getCentreX(), lit.getY(), juce::Colour(0xffd8261a), lit.getCentreX(), s.getBottom(), false));
      g.fillRect(lit);
      g.setColour(juce::Colour(0x40ff4030));
      g.fillRect(lit.expanded(3.0f, 0.0f));
    }
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x60ffffff), s.getX(), 0, juce::Colour(0x00ffffff), s.getRight(), 0, false));
    g.fillRect(s.withWidth(s.getWidth() * 0.4f));

    // the name, running up the left side, in brass
    {
      juce::Graphics::ScopedSaveState st(g);
      const juce::Point<float> c(118.0f, 326.0f);
      g.addTransform(juce::AffineTransform::rotation(-kPi * 0.5f, c.x, c.y));
      const juce::Rectangle<float> r(c.x - 170.0f, c.y - 22.0f, 340.0f, 44.0f);
      text(g, "LOOP BOOSTER", r.translated(1.2f, 1.2f), 36.0f, juce::Colour(0x50000000), false, juce::Justification::centred, 0.10f);
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xffa8794a), r.getX(), r.getY(), juce::Colour(0xff4a2e18), r.getX(), r.getBottom(), false));
      g.setFont(font(36.0f, false, 0.10f));
      g.drawText("LOOP BOOSTER", r, juce::Justification::centred, false);
    }

    const juce::Colour ink(0xff4a443c), dots(0xffb89a78);
    for (int i = 0; i < 3; ++i) {
      dotScale(g, {kGoldX, kGoldY[i]}, kGoldR + 16.0f, 11, 1.8f, dots);
      engraved(g, kGold[i].label, {kGoldX - 80.0f, kGoldY[i] + kGoldR + 18.0f, 160.0f, 18.0f}, 13.5f, ink, juce::Colour(0x90ffffff), false, juce::Justification::centred, 0.08f);
    }
    for (int i = 0; i < 2; ++i) dotScale(g, {kTrimX, kTrimY[i]}, kTrimR + 9.0f, 11, 1.5f, dots);
    engraved(g, "Input Adj", {kTrimX - 60.0f, kTrimY[0] - kTrimR - 30.0f, 120.0f, 16.0f}, 12.5f, ink, juce::Colour(0x90ffffff), true, juce::Justification::centred, 0.02f);
    engraved(g, "Crunch Adj", {kTrimX - 60.0f, kTrimY[1] + kTrimR + 13.0f, 120.0f, 16.0f}, 12.5f, ink, juce::Colour(0x90ffffff), true, juce::Justification::centred, 0.02f);
    engraved(g, typeText_, {kTrimX - 70.0f, kLampY + 31.0f, 140.0f, 16.0f}, 13.0f, ink, juce::Colour(0x90ffffff), true, juce::Justification::centred, 0.02f);
  }

 private:
  struct Gold {
    const char* id;
    const char* label;
  };
  static constexpr Gold kGold[3] = {{"comp", "COMPRESS"}, {"output", "OUTPUT"}, {"mix", "MIX"}};
  static constexpr float kGoldX = 225.0f, kGoldR = 52.0f, kGoldY[3] = {136.0f, 296.0f, 456.0f};
  static constexpr float kTrimX = 346.0f, kTrimR = 31.0f, kTrimY[2] = {246.0f, 344.0f}, kLampY = 452.0f;

  static juce::Rectangle<int> centred(float x, float y, float r) { return juce::Rectangle<float>(x - r, y - r, 2 * r, 2 * r).toNearestInt(); }
  static juce::Rectangle<float> strip() { return {55.0f, 176.0f, 12.0f, 288.0f}; }

  float level_ = 0.0f;
  juce::String typeText_;
};
