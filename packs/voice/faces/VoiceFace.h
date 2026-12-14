// Voice to MIDI's window: a charcoal panel in a mahogany box. Sensitivity and octave on the two big
// brushed-cap knobs; key and scale on the small ones; amber keys switch notes, pads, bend and thru.
// The teal glass window in the middle is the readout: key and scale, the note being played, how far
// the voice sits off it, the four dials as amber bars, and four pad keys under it that flash on each
// hit and learn a new sound when clicked.
#pragma once

#include "Wrapper.h"
#include "../dsp/VoiceMidi.h"

class VoiceFace final : public ppj::Face {
 public:
  static constexpr int W = 1000, H = 440;

  explicit VoiceFace(ppj::FaceHost& host) : ppj::Face(host) {
    using namespace ppj;
    if (auto* p = dynamic_cast<ppj::Processor<pp::VoiceMidi>*>(host.processor)) dsp_ = &p->dsp();

    knob("sns", [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { brushedKnob(g, r, a, true); }, circle(kBigL, kBigY, 58));
    knob("oct", [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { brushedKnob(g, r, a, true); }, circle(kBigR, kBigY, 58));
    knob("key", [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { brushedKnob(g, r, a, false); }, circle(kColL, 234, 25));
    knob("scl", [](juce::Graphics& g, juce::Rectangle<float> r, float a, float) { brushedKnob(g, r, a, false); }, circle(kColR, 234, 25));

    auto key = [](const char* label) {
      return [label](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { amberKey(g, r, label, l.on, l.down, l.over); };
    };
    button("pit", FaceButton::Toggle, key("NOTES"), keyRect(kColL, 150));
    button("bnd", FaceButton::Toggle, key("BEND"), keyRect(kColL, 322));
    button("drm", FaceButton::Toggle, key("PADS"), keyRect(kColR, 150));
    button("thr", FaceButton::Toggle, key("THRU"), keyRect(kColR, 322));

    static const char* nums[pp::VoiceMidi::kPads] = {"1", "2", "3", "4"};
    for (int p = 0; p < pp::VoiceMidi::kPads; ++p) {
      auto& b = button("ln" + juce::String(p + 1), FaceButton::Toggle,
                       [this, p](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) {
                         const bool learning = learnPad_ == p;
                         const bool lit = learning ? blink_ : flash_[p] > 0;
                         amberKey(g, r, nums[p], lit, l.down, l.over);
                         if (learned_[p]) {  // a learned pad carries a dot
                           g.setColour(lit ? juce::Colour(0xff2a1a08) : kAmber);
                           g.fillEllipse(r.getCentreX() + 8.0f, r.getY() + 5.0f, 3.5f, 3.5f);
                         }
                       },
                       padRect(p));
      b.setTooltip("Pad " + juce::String(p + 1) + ": click, then make the sound five times to teach it");
    }
  }

  juce::Point<int> designSize() const override { return {W, H}; }

  ppj::FaceColours colours() const override {
    ppj::FaceColours c;
    c.drawer = juce::Colour(0xff2b2d30);
    c.drawerInk = juce::Colour(0xffeeeae2);
    c.drawerSoft = juce::Colour(0xff9a9a96);
    c.accent = kAmber;
    c.knob = juce::Colour(0xff111111);
    return c;
  }

  void tick() override {
    ++frame_;
    if (dsp_ == nullptr) return;
    bool display = false;
    const int note = dsp_->noteOut();
    if (note != note_) note_ = note, display = true;
    float cents = 0.0f;
    const float hz = dsp_->pitchHz();
    if (note_ >= 0 && hz > 0.0f) {
      const float oct = state().getRawParameterValue("oct")->load();
      cents = 69.0f + 12.0f * std::log2(hz / 440.0f) - (static_cast<float>(note_) - 12.0f * oct);
    }
    if (std::abs(cents - cents_) > 0.01f) cents_ = cents, display = true;
    for (int d = 0; d < 4; ++d) {
      const int bars = juce::roundToInt(juce::jlimit(0.0f, 1.0f, dsp_->dial(d)) * kBars);
      if (bars != bars_[d]) bars_[d] = bars, display = true;
    }
    const int key = juce::roundToInt(state().getRawParameterValue("key")->load());
    const int scl = juce::roundToInt(state().getRawParameterValue("scl")->load());
    const bool pit = state().getRawParameterValue("pit")->load() > 0.5f;
    if (key != key_ || scl != scl_ || pit != pit_) key_ = key, scl_ = scl, pit_ = pit, display = true;
    const int lp = dsp_->learningPad(), hits = dsp_->learnHits();
    if (lp != learnPad_ || hits != learnHits_) learnPad_ = lp, learnHits_ = hits, display = true;
    if (display) repaint(rect(400, 116, 200, 214));

    const bool b = (frame_ / 8) % 2 == 0;
    bool pads = b != blink_ && learnPad_ >= 0;
    blink_ = b;
    for (int p = 0; p < pp::VoiceMidi::kPads; ++p) {
      const int h = dsp_->padHits(p);
      if (h != seen_[p]) seen_[p] = h, flash_[p] = 4, pads = true;
      else if (flash_[p] > 0 && --flash_[p] == 0) pads = true;
      const bool learned = dsp_->padLearned(p);
      if (learned != learned_[p]) learned_[p] = learned, pads = true;
    }
    if (pads) repaint(rect(400, 336, 200, 36));
  }

  void paint(juce::Graphics& g) override {
    using namespace ppj::fp;
    const auto all = getLocalBounds().toFloat();
    g.fillAll(juce::Colour(0xff121212));

    // the mahogany box
    const auto box = rounded(all, 22.0f);
    wood(g, box, juce::Colour(0xff9a4f30), 41, true);
    bevel(g, all, 22.0f, 3.0f, 0.30f, 0.55f);
    // the panel, sunk into the box
    const auto panelR = rectf(40, 34, 920, 372);
    dropShadow(g, rounded(panelR, 4.0f), 10.0f, {0, 2}, 0.75f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff45484c), panelR.getX(), panelR.getY(), juce::Colour(0xff34373a), panelR.getX(), panelR.getBottom(), false));
    const auto panel = rounded(panelR, 4.0f);
    g.fillPath(panel);
    mottle(g, panel, juce::Colours::black, 160, 1.5f, 6.0f, 0.06f, 9);
    grain(g, panel, 0.20f, 17, true);
    grain(g, panel, 0.10f, 18);
    bevel(g, panelR, 4.0f, 1.5f, 0.12f, 0.6f);
    for (auto p : {pt(62, 56), pt(938, 56), pt(62, 384), pt(938, 384)}) screw(g, p, 6.0f, juce::Colour(0xff2b2b2b), 0.4f + p.x * 0.01f);

    // name, drawn as an outline like the reference's lettering
    outlined(g, "VOICE TO MIDI", rectf(250, 44, 500, 40), 36.0f, juce::Colour(0xffeceae4));
    text(g, "TONEWERX", rectf(400, 84, 200, 14), 9.5f, juce::Colour(0xffcfcdc6), true, juce::Justification::centred, 0.30f);

    const juce::Colour ink(0xffe9e7e1), soft(0xffbdbbb4);
    // big knobs
    tickScale(g, pt(kBigL, kBigY), 72.0f, 79.0f, 21, 1.4f, ink, 5, 5.0f);
    text(g, "-70", rectf(kBigL - 92, kBigY + 62, 40, 14), 10.0f, soft, true);
    text(g, "-45", rectf(kBigL - 20, kBigY - 108, 40, 14), 10.0f, soft, true);
    text(g, "-20", rectf(kBigL + 52, kBigY + 62, 40, 14), 10.0f, soft, true);
    caption(g, "SENSITIVITY", kBigL, kBigY + 92);
    tickScale(g, pt(kBigR, kBigY), 72.0f, 80.0f, 7, 1.6f, ink, 1, 0.0f);
    scaleNumbers(g, pt(kBigR, kBigY), 96.0f, {"-3", "-2", "-1", "0", "+1", "+2", "+3"}, 10.0f, soft, kStart, kEnd, true);
    caption(g, "OCTAVE", kBigR, kBigY + 92);
    // small knobs
    tickScale(g, pt(kColL, 234), 32.0f, 37.0f, 12, 1.1f, ink, 0, 0.0f);
    caption(g, "KEY", kColL, 284, 11.0f);
    tickScale(g, pt(kColR, 234), 32.0f, 37.0f, pp::VoiceMidi::kScales, 1.1f, ink, 0, 0.0f);
    caption(g, "SCALE", kColR, 284, 11.0f);

    display(g);
    text(g, "PADS  -  CLICK ONE TO LEARN", rectf(380, 378, 240, 12), 8.0f, soft, true, juce::Justification::centred, 0.14f);
    // a small mark in the corner, where the reference has its badge
    micMark(g, pt(900, 368), 11.0f, soft);
  }

 private:
  static constexpr float kBigL = 172, kBigR = 828, kBigY = 214, kColL = 318, kColR = 682;
  static constexpr int kBars = 10;
  static inline const juce::Colour kAmber{0xfff0a53a};

  static juce::Point<float> pt(float x, float y) { return {x, y}; }
  static juce::Rectangle<float> rectf(float x, float y, float w, float h) { return {x, y, w, h}; }
  static juce::Rectangle<int> rect(float x, float y, float w, float h) { return rectf(x, y, w, h).toNearestInt(); }
  static juce::Rectangle<int> circle(float x, float y, float r) { return rect(x - r, y - r, 2 * r, 2 * r); }
  static juce::Rectangle<int> keyRect(float cx, float cy) { return rect(cx - 33, cy - 12, 66, 24); }
  static juce::Rectangle<int> padRect(int p) { return rect(422.0f + 52.0f * static_cast<float>(p) - 20.0f, 340, 40, 24); }

  static void caption(juce::Graphics& g, const juce::String& s, float cx, float y, float size = 13.0f) {
    ppj::fp::engraved(g, s, rectf(cx - 80, y, 160, size + 4), size, juce::Colour(0xffeeece6), juce::Colour(0x50000000), true, juce::Justification::centred, 0.06f);
  }

  /** Lettering drawn as a white outline. */
  static void outlined(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size, juce::Colour c) {
    juce::GlyphArrangement ga;
    ga.addLineOfText(ppj::fp::font(size, true, 0.08f), s, 0, 0);
    juce::Path p;
    ga.createPath(p);
    const auto b = p.getBounds();
    p.applyTransform(juce::AffineTransform::translation(r.getCentreX() - b.getCentreX(), r.getCentreY() - b.getCentreY()));
    g.setColour(juce::Colour(0x60000000));
    g.strokePath(p, juce::PathStrokeType(1.6f), juce::AffineTransform::translation(0, 1.2f));
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(1.5f));
  }

  /** The readout: teal glass capsule, amber lettering and bars inside. */
  void display(juce::Graphics& g) const {
    using namespace ppj::fp;
    const auto outer = rectf(400, 116, 200, 214);
    dropShadow(g, rounded(outer, 30.0f), 10.0f, {0, 4}, 0.7f);
    // the glass rim
    {
      juce::ColourGradient rim(juce::Colour(0xff5d9a95), outer.getX(), outer.getY(), juce::Colour(0xff163b3a), outer.getRight(), outer.getBottom(), false);
      rim.addColour(0.5, juce::Colour(0xff2c6662));
      g.setGradientFill(rim);
      g.fillRoundedRectangle(outer, 30.0f);
      g.setColour(juce::Colour(0x70bff4ee));
      g.drawRoundedRectangle(outer.reduced(1.0f), 29.0f, 1.2f);
      // the two little posts top and bottom, as on the reference's window
      for (float y : {outer.getY() + 7.0f, outer.getBottom() - 7.0f}) {
        g.setColour(juce::Colour(0xff0d2221));
        g.fillEllipse(outer.getCentreX() - 3.0f, y - 3.0f, 6.0f, 6.0f);
      }
    }
    const auto screen = outer.reduced(12.0f, 16.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff050707), screen.getX(), screen.getY(), juce::Colour(0xff101615), screen.getX(), screen.getBottom(), false));
    g.fillRoundedRectangle(screen, 20.0f);
    g.setColour(juce::Colour(0x90000000));
    g.drawRoundedRectangle(screen, 20.0f, 2.0f);

    const juce::Colour dim = kAmber.withAlpha(0.16f);
    auto glowText = [&](const juce::String& s, juce::Rectangle<float> r, float size, bool lit, float kern = 0.06f) {
      if (lit) {
        text(g, s, r.translated(0, 0.5f), size, kAmber.withAlpha(0.35f), true, juce::Justification::centred, kern);
        text(g, s, r.expanded(1.0f, 0).translated(-0.5f, 0), size, kAmber.withAlpha(0.25f), true, juce::Justification::centred, kern);
      }
      text(g, s, r, size, lit ? kAmber.brighter(0.15f) : dim, true, juce::Justification::centred, kern);
    };

    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const int k = juce::jlimit(0, 11, key_);
    glowText(juce::String(names[k]) + "  " + pp::VoiceMidi::scaleName(scl_), rectf(412, 134, 176, 14), 10.5f, true, 0.10f);

    // the big readout
    const auto big = rectf(412, 152, 176, 52);
    if (learnPad_ >= 0) {
      glowText("PAD " + juce::String(learnPad_ + 1), big.withHeight(30), 24.0f, true);
      glowText("HIT IT  " + juce::String(learnHits_) + " / " + juce::String(pp::VoiceMidi::kLearnHits), big.withY(big.getY() + 30).withHeight(18), 11.0f, blink_);
    } else if (!pit_) {
      glowText("PADS", big, 30.0f, true);
    } else if (note_ >= 0) {
      glowText(juce::String(names[note_ % 12]) + juce::String(note_ / 12 - 1), big, 42.0f, true, 0.02f);
    } else {
      text(g, "- -", big, 34.0f, kAmber.withAlpha(0.4f), true);
    }

    // how far the voice is off the note: one semitone each way
    const auto bar = rectf(430, 212, 140, 6);
    g.setColour(juce::Colour(0xff1b1f1e));
    g.fillRoundedRectangle(bar, 3.0f);
    g.setColour(dim);
    g.fillRect(bar.getCentreX() - 0.5f, bar.getY() - 3.0f, 1.0f, bar.getHeight() + 6.0f);
    if (note_ >= 0 && pit_) {
      const float x = bar.getCentreX() + juce::jlimit(-1.0f, 1.0f, cents_) * bar.getWidth() * 0.5f;
      g.setColour(kAmber.withAlpha(0.3f));
      g.fillEllipse(x - 6.0f, bar.getCentreY() - 6.0f, 12.0f, 12.0f);
      g.setColour(kAmber.brighter(0.2f));
      g.fillEllipse(x - 3.0f, bar.getCentreY() - 3.0f, 6.0f, 6.0f);
    }

    // the dials as stacks of amber bars, like the reference's window
    static const char* dialNames[4] = {"LVL", "AH", "EE", "OO"};
    for (int d = 0; d < 4; ++d) {
      const float cx = 436.0f + 42.67f * static_cast<float>(d);
      for (int i = 0; i < kBars; ++i) {
        const auto seg = rectf(cx - 13, 292.0f - 6.0f * static_cast<float>(i), 26, 3.6f);
        const bool lit = i < bars_[d];
        if (lit) {
          g.setColour(kAmber.withAlpha(0.25f));
          g.fillRoundedRectangle(seg.expanded(1.5f), 2.0f);
        }
        g.setColour(lit ? kAmber : dim);
        g.fillRoundedRectangle(seg, 1.2f);
      }
      text(g, dialNames[d], rectf(cx - 20, 300, 40, 10), 7.5f, kAmber.withAlpha(0.75f), true, juce::Justification::centred, 0.1f);
    }
    // glass glare
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x1effffff), screen.getX(), screen.getY(), juce::Colour(0x00ffffff), screen.getX() + 60, screen.getY() + 120, false));
    g.fillRoundedRectangle(screen, 20.0f);
  }

  /** An amber-edged key with its label; lit, it fills amber and glows. */
  static void amberKey(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, bool lit, bool down, bool over) {
    using namespace ppj::fp;
    r = r.reduced(1.0f);
    if (down) r = r.translated(0, 0.8f);
    if (lit) {
      for (float e : {8.0f, 5.0f, 2.5f}) {  // a soft halo that stays inside the control's own margin
        g.setColour(kAmber.withAlpha(0.10f));
        g.fillRoundedRectangle(r.expanded(e), 3.0f + e);
      }
    }
    g.setColour(juce::Colour(0x80000000));
    g.fillRoundedRectangle(r.translated(0, 1.5f), 3.0f);
    g.setGradientFill(juce::ColourGradient(lit ? kAmber.brighter(0.25f) : juce::Colour(0xff1f1e1c), r.getX(), r.getY(), lit ? kAmber.darker(0.35f) : juce::Colour(0xff0e0e0d), r.getX(),
                                           r.getBottom(), false));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(lit ? kAmber.brighter(0.4f) : (over ? kAmber.brighter(0.2f) : kAmber.withAlpha(0.85f)));
    g.drawRoundedRectangle(r.reduced(1.5f), 2.0f, 1.4f);
    text(g, label, r, label.length() > 1 ? 10.5f : 12.0f, lit ? juce::Colour(0xff2a1a08) : kAmber, true, juce::Justification::centred, 0.06f);
  }

  /** Black fluted knob with a brushed steel cap and a white line on the rim. */
  static void brushedKnob(juce::Graphics& g, juce::Rectangle<float> b, float angle, bool big) {
    using namespace ppj::fp;
    const auto c = b.getCentre();
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    knobShadow(g, c, r, 0.75f, 0.18f);
    juce::Path body;
    const int lobes = big ? 11 : 8, n = 240;
    for (int i = 0; i <= n; ++i) {
      const float a = 2 * kPi * static_cast<float>(i) / static_cast<float>(n);
      const float bump = std::pow(std::abs(std::cos(static_cast<float>(lobes) * (a - angle) * 0.5f)), 0.6f);
      const auto p = polar(c, r * (0.93f + 0.07f * bump), a);
      if (i == 0) body.startNewSubPath(p);
      else body.lineTo(p);
    }
    body.closeSubPath();
    juce::ColourGradient cg(juce::Colour(0xff4a4a4a), c.x - r * 0.6f, c.y - r * 0.8f, juce::Colour(0xff030303), c.x + r * 0.5f, c.y + r * 0.9f, false);
    cg.addColour(0.4, juce::Colour(0xff1a1a1a));
    g.setGradientFill(cg);
    g.fillPath(body);
    g.setColour(juce::Colour(0x28ffffff));
    g.strokePath(body, juce::PathStrokeType(0.8f));
    // a shoulder ring between the body and the cap
    const float sr = r * 0.74f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0a0a0a), c.x, c.y - sr, juce::Colour(0xff2e2e2e), c.x, c.y + sr, false));
    g.fillEllipse(c.x - sr, c.y - sr, 2 * sr, 2 * sr);
    // brushed steel cap: fine radial strokes whose brightness turns with the light
    const float cr = r * 0.64f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffd8d8d6), c.x - cr, c.y - cr, juce::Colour(0xff6e6e6c), c.x + cr, c.y + cr, false));
    g.fillEllipse(c.x - cr, c.y - cr, 2 * cr, 2 * cr);
    {
      juce::Graphics::ScopedSaveState s(g);
      juce::Path capClip;
      capClip.addEllipse(c.x - cr, c.y - cr, 2 * cr, 2 * cr);
      g.reduceClipRegion(capClip);
      const int strokes = big ? 180 : 90;
      for (int i = 0; i < strokes; ++i) {
        const float a = 2 * kPi * static_cast<float>(i) / static_cast<float>(strokes);
        const float lit = 0.5f + 0.5f * std::cos(2.0f * (a - 0.75f));
        g.setColour(juce::Colour::greyLevel(0.35f + 0.6f * lit).withAlpha(0.35f));
        const auto q = polar(c, cr, a);
        g.drawLine(c.x, c.y, q.x, q.y, 0.9f);
      }
      g.setGradientFill(juce::ColourGradient(juce::Colour(0x40ffffff), c.x, c.y - cr, juce::Colour(0x30000000), c.x, c.y + cr, false));
      g.fillEllipse(c.x - cr, c.y - cr, 2 * cr, 2 * cr);
    }
    g.setColour(juce::Colour(0x90000000));
    g.drawEllipse(c.x - cr, c.y - cr, 2 * cr, 2 * cr, 1.0f);
    // the pointer: a white line on the body, outside the cap
    const auto p0 = polar(c, r * 0.76f, angle), p1 = polar(c, r * 0.95f, angle);
    g.setColour(juce::Colour(0xfff6f4ee));
    g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(1.6f, r * 0.07f));
  }

  /** A small microphone outline. */
  static void micMark(juce::Graphics& g, juce::Point<float> c, float s, juce::Colour col) {
    g.setColour(col);
    g.drawRoundedRectangle(c.x - s * 0.28f, c.y - s * 0.8f, s * 0.56f, s * 0.95f, s * 0.28f, 1.3f);
    juce::Path cup;
    cup.addCentredArc(c.x, c.y - 0.05f * s, s * 0.48f, s * 0.48f, 0.0f, kPiF * 0.5f, kPiF * 1.5f, true);
    g.strokePath(cup, juce::PathStrokeType(1.3f));
    g.drawLine(c.x, c.y + s * 0.43f, c.x, c.y + s * 0.72f, 1.3f);
    g.drawLine(c.x - s * 0.25f, c.y + s * 0.72f, c.x + s * 0.25f, c.y + s * 0.72f, 1.3f);
  }
  static constexpr float kPiF = ppj::fp::kPi;

  pp::VoiceMidi* dsp_ = nullptr;
  int frame_ = 0, note_ = -1, key_ = 0, scl_ = 0, learnPad_ = -1, learnHits_ = 0;
  bool pit_ = true, blink_ = true;
  float cents_ = 0.0f;
  int bars_[4] = {}, seen_[pp::VoiceMidi::kPads] = {}, flash_[pp::VoiceMidi::kPads] = {};
  bool learned_[pp::VoiceMidi::kPads] = {};
};
