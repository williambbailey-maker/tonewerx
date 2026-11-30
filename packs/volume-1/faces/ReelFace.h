// Tube Tape's window: a green dynamic tone shaper in a teak case. Compression on the left with a
// big dome knob and four small chrome knobs, a lit VU and a model plate in the middle, saturation
// on the right.
#pragma once

#include "Faceplate.h"

class ReelFace final : public ppj::Face {
 public:
  static constexpr int W = 1000, H = 430;

  explicit ReelFace(ppj::FaceHost& host) : ppj::Face(host) {
    using namespace ppj;
    auto dome = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::domeKnob(g, r, a); };
    auto chrome = [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { fp::chromeKnob(g, r, a); };
    knob("oa", dome, circle(kCompX, kBigY, kBigR));
    knob("drv", dome, circle(kSatX, kBigY, kBigR));
    for (const auto& s : kSmall) knob(s.id, chrome, circle(s.x, s.y, kSmallR));

    auto toggle = [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { fp::batToggle(g, r.getCentre(), r.getHeight(), l.on); };
    button("om", FaceButton::Toggle, toggle, circle(200, kToggleY, 17));
    button("tto", FaceButton::Toggle, toggle, circle(610, kToggleY, 17));
    button("emoo", FaceButton::Toggle, toggle, circle(840, kToggleY, 17));
    button("opoo", FaceButton::Toggle,
           [](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { fp::jewel(g, r.getCentre(), r.getWidth() * 0.5f, juce::Colour(0xff3cff6a), l.on); },
           circle(112, kToggleY, 10));
    button("vumm", FaceButton::Cycle, [](juce::Graphics&, juce::Rectangle<float>, const FaceButton::Look&) {}, juce::Rectangle<int>(538, 66, 144, 128));
  }

  juce::Point<int> designSize() const override { return {W, H}; }

  ppj::FaceColours colours() const override {
    ppj::FaceColours c;
    c.drawer = juce::Colour(0xff1e2616);
    c.drawerInk = juce::Colour(0xffeef0e4);
    c.drawerSoft = juce::Colour(0xffa6b296);
    c.accent = juce::Colour(0xffe8a560);
    c.knob = juce::Colour(0xff121212);
    return c;
  }

  void tick() override {
    const float target = host_.meter ? host_.meter() : 0.0f;
    const float next = ballistics(needle_, target, 0.25f, 0.12f);
    if (std::abs(next - needle_) > 0.001f) {
      needle_ = next;
      repaint(juce::Rectangle<int>(530, 60, 160, 140));
    }
    const auto mode = state().getParameter("vumm")->getCurrentValueAsText();
    if (mode != meterMode_) {
      meterMode_ = mode;
      repaint(juce::Rectangle<int>(530, 60, 160, 140));
    }
  }

  void paint(juce::Graphics& g) override {
    using namespace ppj::fp;
    const auto all = getLocalBounds().toFloat();
    // teak case
    wood(g, rounded(all, 8.0f), juce::Colour(0xff8a4422), 77, true);
    bevel(g, all.reduced(1.0f), 8.0f, 3.0f, 0.25f, 0.55f);
    const auto opening = juce::Rectangle<float>(40, 32, 920, 370);
    g.setColour(juce::Colour(0xff0c0a08));
    g.fillRect(opening);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x90000000), opening.getX(), opening.getY(), juce::Colour(0x00000000), opening.getX(), opening.getY() + 20, false));
    g.fillRect(opening);

    // the green panel
    const auto panelR = juce::Rectangle<float>(58, 42, 884, 350);
    const auto panel = rounded(panelR, 3.0f);
    const juce::Colour green(0xff4e6a36);
    g.setGradientFill(juce::ColourGradient(green.brighter(0.15f), panelR.getX(), panelR.getY(), green.darker(0.3f), panelR.getRight(), panelR.getBottom(), false));
    g.fillPath(panel);
    mottle(g, panel, juce::Colour(0xff2c3d1e), 90, 14.0f, 70.0f, 0.35f, 31);
    mottle(g, panel, juce::Colour(0xff8aa060), 50, 8.0f, 40.0f, 0.18f, 32);
    grain(g, panel, 0.20f, 33, true);
    scratches(g, panel, juce::Colour(0xffe0e8c8), 160, 0.28f, 34);
    // section seams
    for (float x : {520.0f, 700.0f}) {
      g.setColour(juce::Colour(0xff1a2210));
      g.fillRect(x - 1.5f, panelR.getY(), 3.0f, panelR.getHeight());
      g.setColour(juce::Colour(0x30ffffff));
      g.fillRect(x + 1.5f, panelR.getY(), 1.0f, panelR.getHeight());
    }
    bevel(g, panelR, 3.0f, 2.0f, 0.3f, 0.5f);
    for (auto p : {juce::Point<float>(70, 54), juce::Point<float>(508, 54), juce::Point<float>(70, 380), juce::Point<float>(508, 380), juce::Point<float>(532, 54),
                   juce::Point<float>(688, 54), juce::Point<float>(532, 380), juce::Point<float>(688, 380), juce::Point<float>(712, 54), juce::Point<float>(930, 54),
                   juce::Point<float>(712, 380), juce::Point<float>(930, 380)})
      screw(g, p, 4.0f, juce::Colour(0xff2a2a26), p.x * 0.03f);
    // handles
    for (float x : {46.0f, 942.0f}) {
      const juce::Rectangle<float> h(x, 120, 12, 190);
      dropShadow(g, rounded(h, 6.0f), 6.0f, {2, 3}, 0.6f);
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3a3a), h.getX(), 0, juce::Colour(0xff050505), h.getRight(), 0, false));
      g.fillRoundedRectangle(h, 6.0f);
    }

    const juce::Colour title(0xfff2efe2), label(0xffeba864), tick(0xfff2efe2), dim(0x60000000);
    engraved(g, "COMPRESSION", {120, 58, 200, 22}, 19.0f, title, dim, false, juce::Justification::centred, 0.10f);
    engraved(g, "SATURATION", {715, 58, 200, 22}, 19.0f, label, dim, false, juce::Justification::centred, 0.10f);

    for (float x : {kCompX, kSatX}) {
      tickScale(g, {x, kBigY}, kBigR + 12.0f, kBigR + 22.0f, 21, 1.4f, x == kCompX ? tick : label, 5, 4.0f);
      scaleNumbers(g, {x, kBigY}, kBigR + 38.0f, x == kCompX ? juce::StringArray{"0", "", "100", "", "200"} : juce::StringArray{"-100", "", "0", "", "100"}, 12.5f,
                   x == kCompX ? tick : label, kStart, kEnd, false);
    }
    for (const auto& s : kSmall) {
      dotScale(g, {s.x, s.y}, kSmallR + 9.0f, 11, 1.3f, tick);
      scaleNumbers(g, {s.x, s.y}, kSmallR + 19.0f, juce::StringArray::fromTokens(s.marks, "|", ""), 9.5f, tick, kStart, kEnd, false);
      engraved(g, s.label, {s.x - 50.0f, s.y + kSmallR + 18.0f, 100.0f, 16.0f}, 13.0f, label, dim, false, juce::Justification::centred, 0.08f);
    }

    engraved(g, "COMP", {150, kToggleY + 18.0f, 44, 14}, 12.5f, title, dim, false, juce::Justification::centred, 0.06f);
    engraved(g, "LIMIT", {206, kToggleY + 18.0f, 50, 14}, 12.5f, title, dim, false, juce::Justification::centred, 0.06f);
    engraved(g, "OPTO", {92, kToggleY + 18.0f, 40, 14}, 10.0f, title, dim, false, juce::Justification::centred, 0.06f);
    engraved(g, "TUBE 1ST", {528, kToggleY + 18.0f, 80, 14}, 12.5f, title, dim, false, juce::Justification::centred, 0.06f);
    engraved(g, "TAPE 1ST", {614, kToggleY + 18.0f, 80, 14}, 12.5f, title, dim, false, juce::Justification::centred, 0.06f);
    engraved(g, "FLAT", {770, kToggleY + 18.0f, 64, 14}, 12.5f, title, dim, false, juce::Justification::centred, 0.06f);
    engraved(g, "EMPH", {846, kToggleY + 18.0f, 64, 14}, 12.5f, title, dim, false, juce::Justification::centred, 0.06f);

    // VU and model plate
    vuMeter(g, {538, 66, 144, 128}, needle_, true, juce::Colour(0xfff8d880), juce::Colour(0xffb88a38), juce::Colour(0xff2a2010), juce::Colour(0xffc82a1a), "", "");
    text(g, meterMode_, {548, 160, 124, 12}, 9.0f, juce::Colour(0xff3a2c14), true, juce::Justification::centred, 0.2f);
    {
      const juce::Rectangle<float> plate(548, 210, 124, 74);
      dropShadow(g, rounded(plate, 5.0f), 5.0f, {0, 2}, 0.6f);
      g.setColour(juce::Colour(0xffe08a4a));
      g.fillRoundedRectangle(plate, 5.0f);
      const auto in = plate.reduced(4.0f);
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1c1c1c), in.getX(), in.getY(), juce::Colour(0xff0a0a0a), in.getX(), in.getBottom(), false));
      g.fillRoundedRectangle(in, 3.0f);
      const juce::Colour o(0xffeea56a);
      text(g, "TONEWERX", {in.getX(), in.getY() + 6, in.getWidth(), 14}, 12.0f, o, true, juce::Justification::centred, 0.10f);
      text(g, "MODEL : TT 1", {in.getX(), in.getY() + 22, in.getWidth(), 11}, 9.5f, o, true, juce::Justification::centred, 0.06f);
      text(g, "TUBE TAPE SHAPER", {in.getX(), in.getY() + 34, in.getWidth(), 11}, 8.5f, o, true, juce::Justification::centred, 0.06f);
      text(g, "SERIAL NO", {in.getX() + 8, in.getY() + 48, 50, 11}, 8.0f, o, true, juce::Justification::centredLeft, 0.06f);
      g.setColour(o);
      g.fillRect(in.getX() + 62, in.getY() + 49, 40.0f, 10.0f);
      text(g, "0042", {in.getX() + 62, in.getY() + 49, 40, 10}, 8.0f, juce::Colour(0xff141414), true, juce::Justification::centred, 0.1f);
    }
  }

 private:
  struct Small {
    const char* id;
    float x, y;
    const char* label;
    const char* marks;
  };
  static constexpr float kCompX = 210.0f, kSatX = 815.0f, kBigY = 205.0f, kBigR = 66.0f, kSmallR = 22.0f, kToggleY = 345.0f;
  static constexpr Small kSmall[4] = {{"op", 365, 135, "POSITION", "PRE|BTW|POST|SAT"},
                                      {"og", 460, 135, "OUTPUT", "-24||0||24"},
                                      {"tb", 365, 255, "TUBE", "0||100||200"},
                                      {"tp", 460, 255, "TAPE", "0||100||200"}};

  static juce::Rectangle<int> circle(float x, float y, float r) { return juce::Rectangle<float>(x - r, y - r, 2 * r, 2 * r).toNearestInt(); }

  float needle_ = 0.0f;
  juce::String meterMode_;
};
