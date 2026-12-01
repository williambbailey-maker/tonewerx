// Tonewerx: the hardware-style windows. A plugin with a faceplate gets:
//   - a dark top bar (presets, copy / paste, "More" for the drawer, BYPASS),
//   - its own face, drawn in code at a fixed design size and scaled with the window,
//   - a drawer that slides up over the face and holds every parameter the face does not show.
// Faces bind controls to parameters by ID only, so the same kit serves the table-driven shell
// (Wrapper.h) and Booster's own processor.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <set>

namespace ppj::fp {

using juce::Colour;
using juce::Graphics;
using juce::Point;
using juce::Rectangle;

constexpr float kPi = juce::MathConstants<float>::pi;
constexpr float kStart = kPi * 1.25f, kEnd = kPi * 2.75f;  // knob travel, 7 o'clock to 5 o'clock

inline Point<float> polar(Point<float> c, float r, float angle) { return {c.x + std::sin(angle) * r, c.y - std::cos(angle) * r}; }
inline float travel(float pos, float start = kStart, float end = kEnd) { return start + pos * (end - start); }

// ---- text -----------------------------------------------------------------------------------

inline juce::Font font(float size, bool bold = false, float kerning = 0.0f) {
  juce::Font f(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
  if (kerning != 0.0f) f.setExtraKerningFactor(kerning);
  return f;
}

inline void text(Graphics& g, const juce::String& s, Rectangle<float> r, float size, Colour c, bool bold = false,
                 juce::Justification j = juce::Justification::centred, float kerning = 0.04f) {
  g.setColour(c);
  g.setFont(font(size, bold, kerning));
  g.drawText(s, r, j, false);
}

/** Lettering pressed into a panel: a light edge below, the ink on top. */
inline void engraved(Graphics& g, const juce::String& s, Rectangle<float> r, float size, Colour ink, Colour edge, bool bold = true,
                     juce::Justification j = juce::Justification::centred, float kerning = 0.06f) {
  text(g, s, r.translated(0.0f, 0.8f), size, edge, bold, j, kerning);
  text(g, s, r, size, ink, bold, j, kerning);
}

// ---- surfaces -------------------------------------------------------------------------------

/** A tile of fine grey noise, made once per seed. Laid over a surface at low opacity it reads as paint or metal grain. */
inline const juce::Image& noise(int seed, bool coarse = false) {
  static std::map<int, juce::Image> cache;
  const int key = seed * 2 + (coarse ? 1 : 0);
  auto it = cache.find(key);
  if (it != cache.end()) return it->second;
  juce::Image img(juce::Image::ARGB, 256, 256, true);
  juce::Random rng(seed);
  juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
  for (int y = 0; y < 256; ++y)
    for (int x = 0; x < 256; ++x) {
      const float n = rng.nextFloat();
      const auto v = static_cast<juce::uint8>(n > 0.5f ? 255 : 0);
      const auto a = static_cast<juce::uint8>(std::abs(n - 0.5f) * (coarse ? 150.0f : 90.0f));
      bd.setPixelColour(x, y, juce::Colour(v, v, v, a));
    }
  return cache.emplace(key, img).first->second;
}

inline void grain(Graphics& g, const juce::Path& clip, float opacity, int seed = 1, bool coarse = false) {
  Graphics::ScopedSaveState s(g);
  g.reduceClipRegion(clip);
  g.setTiledImageFill(noise(seed, coarse), 0, 0, opacity);
  g.fillPath(clip);
}

inline juce::Path rounded(Rectangle<float> r, float radius) {
  juce::Path p;
  p.addRoundedRectangle(r, radius);
  return p;
}

/** Soft blotches of a colour, for stone, worn paint and powder coat. */
inline void mottle(Graphics& g, const juce::Path& clip, Colour c, int count, float minR, float maxR, float alpha, int seed) {
  Graphics::ScopedSaveState s(g);
  g.reduceClipRegion(clip);
  const auto b = clip.getBounds();
  juce::Random rng(seed);
  for (int i = 0; i < count; ++i) {
    const float r = minR + rng.nextFloat() * (maxR - minR);
    const Point<float> p(b.getX() + rng.nextFloat() * b.getWidth(), b.getY() + rng.nextFloat() * b.getHeight());
    g.setGradientFill(juce::ColourGradient(c.withMultipliedAlpha(alpha * (0.4f + 0.6f * rng.nextFloat())), p, c.withAlpha(0.0f), p.translated(r, 0), true));
    g.fillEllipse(p.x - r, p.y - r, 2 * r, 2 * r);
  }
}

/** Fine scratches and scuffs. */
inline void scratches(Graphics& g, const juce::Path& clip, Colour c, int count, float alpha, int seed) {
  Graphics::ScopedSaveState s(g);
  g.reduceClipRegion(clip);
  const auto b = clip.getBounds();
  juce::Random rng(seed);
  for (int i = 0; i < count; ++i) {
    const Point<float> p(b.getX() + rng.nextFloat() * b.getWidth(), b.getY() + rng.nextFloat() * b.getHeight());
    const float len = 4.0f + rng.nextFloat() * 26.0f, a = rng.nextFloat() * kPi;
    g.setColour(c.withAlpha(alpha * rng.nextFloat()));
    g.drawLine(p.x, p.y, p.x + std::cos(a) * len, p.y + std::sin(a) * len, 0.5f + rng.nextFloat() * 0.6f);
  }
}

/** Wood: a base colour, long wavy grain lines and a varnish sheen. Grain runs along the longer side. */
inline void wood(Graphics& g, const juce::Path& clip, Colour base, int seed, bool horizontal = true) {
  Graphics::ScopedSaveState s(g);
  g.reduceClipRegion(clip);
  const auto b = clip.getBounds();
  g.setColour(base);
  g.fillRect(b);
  juce::Random rng(seed);
  const float span = horizontal ? b.getHeight() : b.getWidth();
  const float length = horizontal ? b.getWidth() : b.getHeight();
  const int lines = static_cast<int>(span * 1.3f) + 20;
  for (int i = 0; i < lines; ++i) {
    const float off = rng.nextFloat() * span;
    const float amp = 0.6f + rng.nextFloat() * 3.0f, freq = 0.004f + rng.nextFloat() * 0.02f, phase = rng.nextFloat() * 6.0f;
    juce::Path p;
    for (float t = -10.0f; t <= length + 10.0f; t += 6.0f) {
      const float w = off + amp * std::sin(t * freq + phase) + 0.6f * std::sin(t * freq * 3.7f + phase * 2.0f);
      const Point<float> q = horizontal ? Point<float>(b.getX() + t, b.getY() + w) : Point<float>(b.getX() + w, b.getY() + t);
      if (t < -9.0f) p.startNewSubPath(q);
      else p.lineTo(q);
    }
    const bool dark = rng.nextFloat() < 0.6f;
    g.setColour((dark ? base.darker(0.4f + rng.nextFloat() * 0.8f) : base.brighter(0.2f + rng.nextFloat() * 0.3f)).withAlpha(0.10f + rng.nextFloat() * 0.25f));
    g.strokePath(p, juce::PathStrokeType(0.4f + rng.nextFloat() * (dark ? 1.6f : 0.8f)));
  }
  grain(g, clip, 0.25f, seed + 7);
  // varnish: a broad soft highlight across the top
  g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.10f), b.getX(), b.getY(), juce::Colours::black.withAlpha(0.18f), b.getX(), b.getBottom(), false));
  g.fillRect(b);
}

/** A raised edge: light on top-left, dark on bottom-right. */
inline void bevel(Graphics& g, Rectangle<float> r, float radius, float width, float lightAlpha = 0.35f, float darkAlpha = 0.45f) {
  juce::ColourGradient cg(juce::Colours::white.withAlpha(lightAlpha), r.getX(), r.getY(), juce::Colours::black.withAlpha(darkAlpha), r.getRight(), r.getBottom(), false);
  g.setGradientFill(cg);
  g.drawRoundedRectangle(r.reduced(width * 0.5f), radius, width);
}

inline void dropShadow(Graphics& g, const juce::Path& p, float radius, Point<int> offset, float alpha = 0.6f) {
  juce::DropShadow(juce::Colours::black.withAlpha(alpha), static_cast<int>(radius), offset).drawForPath(g, p);
}

inline void screw(Graphics& g, Point<float> c, float r, Colour body = Colour(0xff2a2a2a), float slotAngle = 0.6f) {
  g.setColour(juce::Colours::black.withAlpha(0.35f));
  g.fillEllipse(c.x - r - 0.5f, c.y - r + 0.8f, 2 * r + 1, 2 * r + 1);
  g.setGradientFill(juce::ColourGradient(body.brighter(0.7f), c.x - r, c.y - r, body.darker(0.6f), c.x + r, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  g.setColour(body.darker(1.2f));
  const auto a = polar(c, r * 0.8f, slotAngle), b = polar(c, r * 0.8f, slotAngle + kPi);
  g.drawLine(a.x, a.y, b.x, b.y, juce::jmax(1.0f, r * 0.28f));
  const auto a2 = polar(c, r * 0.8f, slotAngle + kPi * 0.5f), b2 = polar(c, r * 0.8f, slotAngle + kPi * 1.5f);
  g.drawLine(a2.x, a2.y, b2.x, b2.y, juce::jmax(1.0f, r * 0.28f));
}

// ---- scales ---------------------------------------------------------------------------------

inline void dotScale(Graphics& g, Point<float> c, float r, int count, float dot, Colour col, float start = kStart, float end = kEnd) {
  g.setColour(col);
  for (int i = 0; i < count; ++i) {
    const auto p = polar(c, r, start + (end - start) * static_cast<float>(i) / static_cast<float>(count - 1));
    g.fillEllipse(p.x - dot, p.y - dot, dot * 2, dot * 2);
  }
}

inline void tickScale(Graphics& g, Point<float> c, float r0, float r1, int count, float width, Colour col, int majorEvery = 0, float majorExtra = 0.0f,
                      float start = kStart, float end = kEnd) {
  g.setColour(col);
  for (int i = 0; i < count; ++i) {
    const float a = start + (end - start) * static_cast<float>(i) / static_cast<float>(count - 1);
    const bool major = majorEvery > 0 && i % majorEvery == 0;
    const auto p = polar(c, r0, a), q = polar(c, r1 + (major ? majorExtra : 0.0f), a);
    g.drawLine(p.x, p.y, q.x, q.y, major ? width * 1.4f : width);
  }
}

inline void scaleNumbers(Graphics& g, Point<float> c, float r, const juce::StringArray& labels, float size, Colour col, float start = kStart, float end = kEnd,
                         bool bold = false) {
  for (int i = 0; i < labels.size(); ++i) {
    const float a = start + (end - start) * static_cast<float>(i) / static_cast<float>(juce::jmax(1, labels.size() - 1));
    const auto p = polar(c, r, a);
    text(g, labels[i], Rectangle<float>(p.x - 18, p.y - size * 0.6f, 36, size * 1.2f), size, col, bold, juce::Justification::centred, 0.0f);
  }
}

// ---- knobs ----------------------------------------------------------------------------------
// Each takes the knob's square bounds and its pointer angle.

inline void knobShadow(Graphics& g, Point<float> c, float r, float alpha = 0.55f, float drop = 0.18f) {
  const Point<float> sc(c.x + r * drop * 0.5f, c.y + r * drop);
  g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(alpha), sc, juce::Colours::transparentBlack, sc.translated(r * 1.25f, 0), true));
  g.fillEllipse(sc.x - r * 1.25f, sc.y - r * 1.25f, r * 2.5f, r * 2.5f);
}

/** Brass dome with a dark skirt and a pointer fin (the pedal's big knobs). */
inline void goldKnob(Graphics& g, Rectangle<float> b, float angle) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r * 0.95f, 0.6f, 0.15f);
  // dark skirt ring
  g.setGradientFill(juce::ColourGradient(Colour(0xff3a2a1c), c.x, c.y - r, Colour(0xff0d0907), c.x, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  g.setColour(Colour(0x40ffffff));
  g.drawEllipse(c.x - r + 0.5f, c.y - r + 0.5f, 2 * r - 1, 2 * r - 1, 0.8f);
  // fin (rotates with the knob)
  {
    juce::Path fin;
    const float fr = r * 0.80f;
    fin.startNewSubPath(-r * 0.17f, -fr * 0.82f);
    fin.quadraticTo(-r * 0.05f, -fr * 1.02f, 0.0f, -r * 1.04f);
    fin.quadraticTo(r * 0.05f, -fr * 1.02f, r * 0.17f, -fr * 0.82f);
    fin.closeSubPath();
    fin.applyTransform(juce::AffineTransform::rotation(angle).translated(c));
    g.setGradientFill(juce::ColourGradient(Colour(0xfff6d7a0), c.x - r * 0.2f, c.y - r, Colour(0xff8a5a24), c.x + r * 0.2f, c.y - r * 0.6f, false));
    g.fillPath(fin);
  }
  // gold body
  const float gr = r * 0.80f;
  juce::ColourGradient body(Colour(0xfff7d79c), c.x - gr * 0.6f, c.y - gr * 0.8f, Colour(0xff6e4416), c.x + gr * 0.7f, c.y + gr * 0.9f, false);
  body.addColour(0.35, Colour(0xffd9a560));
  body.addColour(0.7, Colour(0xff9a6528));
  g.setGradientFill(body);
  g.fillEllipse(c.x - gr, c.y - gr, 2 * gr, 2 * gr);
  // turned rings
  for (int i = 0; i < 4; ++i) {
    const float rr = gr * (0.93f - 0.07f * static_cast<float>(i));
    g.setColour((i % 2 == 0 ? Colour(0x55fff2d0) : Colour(0x40301a08)));
    g.drawEllipse(c.x - rr, c.y - rr, 2 * rr, 2 * rr, 0.9f);
  }
  // flat top
  const float tr = gr * 0.64f;
  juce::ColourGradient top(Colour(0xffe9b874), c.x - tr, c.y - tr, Colour(0xffa06a2c), c.x + tr, c.y + tr, false);
  g.setGradientFill(top);
  g.fillEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr);
  g.setColour(Colour(0x30ffffff));
  g.drawEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr, 0.8f);
  // pointer groove
  const auto p0 = polar(c, gr * 0.30f, angle), p1 = polar(c, gr * 0.86f, angle);
  g.setColour(Colour(0xff4a2c10));
  g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(1.6f, r * 0.07f));
  g.setColour(Colour(0x70ffe6b8));
  g.drawLine(p0.x + 1.0f, p0.y, p1.x + 1.0f, p1.y, 0.8f);
  // specular
  g.setGradientFill(juce::ColourGradient(Colour(0x70ffffff), c.x - gr * 0.35f, c.y - gr * 0.55f, Colour(0x00ffffff), c.x, c.y, true));
  g.fillEllipse(c.x - gr * 0.8f, c.y - gr * 0.9f, gr * 0.9f, gr * 0.7f);
}

/** Black scalloped knob in a bronze collar, with a white line (the pedal's trim knobs). */
inline void scallopKnob(Graphics& g, Rectangle<float> b, float angle, int lobes = 7) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r, 0.55f, 0.14f);
  g.setGradientFill(juce::ColourGradient(Colour(0xffb08a5a), c.x, c.y - r, Colour(0xff3c2812), c.x, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  g.setColour(Colour(0xff17110c));
  g.fillEllipse(c.x - r * 0.9f, c.y - r * 0.9f, r * 1.8f, r * 1.8f);
  juce::Path sc;
  const int n = lobes * 24;
  for (int i = 0; i <= n; ++i) {
    const float a = angle + 2 * kPi * static_cast<float>(i) / static_cast<float>(n);
    const float rr = r * (0.74f + 0.07f * std::cos(a * 0 + static_cast<float>(lobes) * (a - angle)));
    const auto p = polar(c, rr, a);
    if (i == 0) sc.startNewSubPath(p);
    else sc.lineTo(p);
  }
  sc.closeSubPath();
  g.setGradientFill(juce::ColourGradient(Colour(0xff4a4a4a), c.x - r * 0.5f, c.y - r * 0.7f, Colour(0xff050505), c.x + r * 0.4f, c.y + r * 0.8f, false));
  g.fillPath(sc);
  g.setColour(Colour(0x30ffffff));
  g.strokePath(sc, juce::PathStrokeType(0.7f));
  const float tr = r * 0.52f;
  g.setGradientFill(juce::ColourGradient(Colour(0xff2c2c2c), c.x, c.y - tr, Colour(0xff0a0a0a), c.x, c.y + tr, false));
  g.fillEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr);
  const auto p0 = polar(c, r * 0.12f, angle), p1 = polar(c, r * 0.66f, angle);
  g.setColour(Colour(0xfff4f0e6));
  g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(1.5f, r * 0.09f));
}

/** Glossy black bakelite with soft lobes (the teal EQ's knobs). */
inline void bakeliteKnob(Graphics& g, Rectangle<float> b, float angle, bool skirt = true) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r, 0.7f, 0.2f);
  if (skirt) {
    g.setGradientFill(juce::ColourGradient(Colour(0xff3a3a3a), c.x, c.y - r, Colour(0xff050505), c.x, c.y + r, false));
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  }
  juce::Path sc;
  const int lobes = 8, n = 192;
  const float body = skirt ? 0.84f : 0.96f;
  for (int i = 0; i <= n; ++i) {
    const float a = angle + 2 * kPi * static_cast<float>(i) / static_cast<float>(n);
    const float rr = r * body * (0.93f + 0.07f * std::cos(static_cast<float>(lobes) * (a - angle)));
    const auto p = polar(c, rr, a);
    if (i == 0) sc.startNewSubPath(p);
    else sc.lineTo(p);
  }
  sc.closeSubPath();
  juce::ColourGradient cg(Colour(0xff5a5a5e), c.x - r * 0.6f, c.y - r * 0.8f, Colour(0xff020203), c.x + r * 0.5f, c.y + r * 0.9f, false);
  cg.addColour(0.45, Colour(0xff17171a));
  g.setGradientFill(cg);
  g.fillPath(sc);
  // dome highlight
  const float dr = r * body * 0.72f;
  g.setGradientFill(juce::ColourGradient(Colour(0xff26262a), c.x, c.y - dr, Colour(0xff0a0a0c), c.x, c.y + dr, false));
  g.fillEllipse(c.x - dr, c.y - dr, 2 * dr, 2 * dr);
  g.setGradientFill(juce::ColourGradient(Colour(0x66ffffff), c.x - dr * 0.4f, c.y - dr * 0.6f, Colour(0x00ffffff), c.x - dr * 0.1f, c.y - dr * 0.1f, true));
  g.fillEllipse(c.x - dr * 0.9f, c.y - dr * 0.95f, dr * 1.1f, dr * 0.8f);
  const auto p0 = polar(c, dr * 0.55f, angle), p1 = polar(c, r * body * 0.97f, angle);
  g.setColour(Colour(0xffe8e8e8));
  g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(1.3f, r * 0.06f));
}

/** Coloured cap over a knurled chrome skirt (the rack's EQ knobs). */
inline void capKnob(Graphics& g, Rectangle<float> b, float angle, Colour cap) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r, 0.55f, 0.18f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff4a4a4a), c.x, c.y - r, Colour(0xff0e0e0e), c.x, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  // knurl
  const float kr = r * 0.95f;
  for (int i = 0; i < 48; ++i) {
    const float a = angle + 2 * kPi * static_cast<float>(i) / 48.0f;
    const auto p = polar(c, kr * 0.80f, a), q = polar(c, kr, a);
    const float lit = 0.5f + 0.5f * std::cos(a + 0.8f);
    g.setColour(Colour::greyLevel(0.15f + 0.6f * lit).withAlpha(0.9f));
    g.drawLine(p.x, p.y, q.x, q.y, 1.0f);
  }
  const float cr = r * 0.74f;
  juce::ColourGradient cg(cap.brighter(0.65f), c.x - cr * 0.5f, c.y - cr * 0.7f, cap.darker(0.9f), c.x + cr * 0.6f, c.y + cr * 0.8f, false);
  cg.addColour(0.45, cap);
  g.setGradientFill(cg);
  g.fillEllipse(c.x - cr, c.y - cr, 2 * cr, 2 * cr);
  g.setColour(cap.darker(1.2f).withAlpha(0.6f));
  g.drawEllipse(c.x - cr, c.y - cr, 2 * cr, 2 * cr, 1.0f);
  g.setGradientFill(juce::ColourGradient(Colour(0x88ffffff), c.x - cr * 0.35f, c.y - cr * 0.5f, Colour(0x00ffffff), c.x, c.y, true));
  g.fillEllipse(c.x - cr * 0.85f, c.y - cr * 0.9f, cr * 1.1f, cr * 0.8f);
  const auto p0 = polar(c, cr * 0.25f, angle), p1 = polar(c, cr * 0.95f, angle);
  g.setColour(Colour(0xfff6f6f2));
  g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(1.4f, r * 0.08f));
}

/** Plain black knob with a white dot near the rim (small knobs on the limiter). */
inline void dotKnob(Graphics& g, Rectangle<float> b, float angle, Colour body = Colour(0xff161616)) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r, 0.7f, 0.22f);
  g.setGradientFill(juce::ColourGradient(body.brighter(0.25f), c.x, c.y - r, body.darker(0.8f), c.x, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  const float tr = r * 0.86f;
  g.setGradientFill(juce::ColourGradient(body.brighter(0.5f), c.x - tr * 0.5f, c.y - tr * 0.7f, body.darker(0.4f), c.x + tr * 0.5f, c.y + tr * 0.8f, false));
  g.fillEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr);
  g.setGradientFill(juce::ColourGradient(Colour(0x40ffffff), c.x - tr * 0.3f, c.y - tr * 0.6f, Colour(0x00ffffff), c.x, c.y, true));
  g.fillEllipse(c.x - tr * 0.8f, c.y - tr * 0.9f, tr * 1.0f, tr * 0.7f);
  const auto d = polar(c, tr * 0.72f, angle);
  const float dr = juce::jmax(1.6f, r * 0.11f);
  g.setColour(Colour(0xfff2f2f2));
  g.fillEllipse(d.x - dr, d.y - dr, dr * 2, dr * 2);
}

/** The limiter's big two-tone knob inside a black bezel with white dashes. */
inline void bezelKnob(Graphics& g, Rectangle<float> b, float angle) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r, 0.6f, 0.08f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff1c1c1c), c.x, c.y - r, Colour(0xff050505), c.x, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  g.setColour(Colour(0x30ffffff));
  g.drawEllipse(c.x - r + 1, c.y - r + 1, 2 * r - 2, 2 * r - 2, 1.0f);
  // dashes around the bezel
  for (int i = 0; i <= 20; ++i) {
    const float a = kStart + (kEnd - kStart) * static_cast<float>(i) / 20.0f;
    const auto p = polar(c, r * 0.80f, a), q = polar(c, r * 0.90f, a);
    g.setColour(Colour(0xffe9ece6));
    g.drawLine(p.x, p.y, q.x, q.y, i % 5 == 0 ? 2.4f : 1.6f);
  }
  // knob body
  const float kr = r * 0.70f;
  knobShadow(g, c, kr, 0.8f, 0.16f);
  for (int i = 0; i < 64; ++i) {  // knurled rim
    const float a = angle + 2 * kPi * static_cast<float>(i) / 64.0f;
    const float lit = 0.5f + 0.5f * std::cos(a + 0.9f);
    juce::Path seg;
    seg.addCentredArc(c.x, c.y, kr, kr, 0.0f, a, a + 2 * kPi / 64.0f + 0.01f, true);
    seg.lineTo(c);
    seg.closeSubPath();
    g.setColour(Colour::greyLevel(0.05f + 0.20f * lit));
    g.fillPath(seg);
  }
  const float fr = kr * 0.86f;
  {
    // the face: lit half and shadow half, split along the pointer
    juce::Path lit, dark;
    lit.addPieSegment(c.x - fr, c.y - fr, 2 * fr, 2 * fr, kPi, 2 * kPi, 0.0f);
    dark.addPieSegment(c.x - fr, c.y - fr, 2 * fr, 2 * fr, 0.0f, kPi, 0.0f);
    g.setGradientFill(juce::ColourGradient(Colour(0xff4a4a4a), c.x - fr, c.y - fr, Colour(0xff1e1e1e), c.x, c.y, false));
    g.fillPath(lit);
    g.setGradientFill(juce::ColourGradient(Colour(0xff202020), c.x, c.y, Colour(0xff0c0c0c), c.x + fr, c.y + fr, false));
    g.fillPath(dark);
  }
  g.setColour(Colour(0x22ffffff));
  g.drawEllipse(c.x - fr, c.y - fr, 2 * fr, 2 * fr, 1.0f);
  // pointer: a small white triangle on the knob's rim
  juce::Path tri;
  tri.addTriangle(0.0f, -kr * 0.98f, -kr * 0.07f, -kr * 0.84f, kr * 0.07f, -kr * 0.84f);
  tri.applyTransform(juce::AffineTransform::rotation(angle).translated(c));
  g.setColour(Colour(0xfff4f4f0));
  g.fillPath(tri);
}

/** Large glossy black dome on a skirt, white line on top (the green box's big knobs). */
inline void domeKnob(Graphics& g, Rectangle<float> b, float angle) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r, 0.75f, 0.22f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff2a2a2a), c.x - r * 0.4f, c.y - r, Colour(0xff030303), c.x + r * 0.3f, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  for (int i = 0; i < 40; ++i) {  // skirt ribs
    const float a = 2 * kPi * static_cast<float>(i) / 40.0f + angle;
    const auto p = polar(c, r * 0.86f, a), q = polar(c, r * 0.98f, a);
    g.setColour(Colour(0x22ffffff).withMultipliedAlpha(0.5f + 0.5f * std::cos(a + 0.9f)));
    g.drawLine(p.x, p.y, q.x, q.y, 1.0f);
  }
  const float dr = r * 0.80f;
  juce::ColourGradient dome(Colour(0xff3c3c3c), c.x - dr * 0.5f, c.y - dr * 0.8f, Colour(0xff040404), c.x + dr * 0.4f, c.y + dr * 0.9f, false);
  dome.addColour(0.5, Colour(0xff111111));
  g.setGradientFill(dome);
  g.fillEllipse(c.x - dr, c.y - dr, 2 * dr, 2 * dr);
  g.setGradientFill(juce::ColourGradient(Colour(0x99ffffff), c.x - dr * 0.35f, c.y - dr * 0.55f, Colour(0x00ffffff), c.x - dr * 0.1f, c.y - dr * 0.15f, true));
  g.fillEllipse(c.x - dr * 0.75f, c.y - dr * 0.85f, dr * 0.8f, dr * 0.55f);
  const auto p0 = polar(c, dr * 0.15f, angle), p1 = polar(c, dr * 0.97f, angle);
  g.setColour(Colour(0xfff2f2ee));
  g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(2.0f, r * 0.08f));
}

/** Small chrome-capped knob on a black skirt (the green box's small knobs). */
inline void chromeKnob(Graphics& g, Rectangle<float> b, float angle) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
  knobShadow(g, c, r, 0.7f, 0.22f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff303030), c.x, c.y - r, Colour(0xff040404), c.x, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  const float cr = r * 0.62f;
  juce::ColourGradient chrome(Colour(0xffe6e2d8), c.x - cr, c.y - cr, Colour(0xff4a4640), c.x + cr, c.y + cr, false);
  chrome.addColour(0.35, Colour(0xff8c8478));
  chrome.addColour(0.55, Colour(0xffd8d0c0));
  chrome.addColour(0.8, Colour(0xff5c564c));
  g.setGradientFill(chrome);
  g.fillEllipse(c.x - cr, c.y - cr, 2 * cr, 2 * cr);
  // brushed cross on the cap
  for (int k = 0; k < 2; ++k) {
    const float a = angle + kPi * 0.25f + kPi * 0.5f * static_cast<float>(k);
    const auto p = polar(c, cr * 0.95f, a), q = polar(c, cr * 0.95f, a + kPi);
    g.setColour(Colour(0x55000000));
    g.drawLine(p.x, p.y, q.x, q.y, cr * 0.22f);
  }
  const auto p0 = polar(c, cr * 1.02f, angle), p1 = polar(c, r * 0.98f, angle);
  g.setColour(Colour(0xfff0f0ea));
  g.drawLine(p0.x, p0.y, p1.x, p1.y, juce::jmax(1.6f, r * 0.10f));
}

/** A plain ring knob for the drawer, in the face's colours. */
inline void drawerKnob(Graphics& g, Rectangle<float> b, float pos, Colour track, Colour fill, Colour cap, Colour mark) {
  const auto c = b.getCentre();
  const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f - 2.0f;
  const float a = travel(pos);
  juce::Path t, v;
  t.addCentredArc(c.x, c.y, r, r, 0.0f, kStart, kEnd, true);
  v.addCentredArc(c.x, c.y, r, r, 0.0f, kStart, a, true);
  g.setColour(track);
  g.strokePath(t, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
  g.setColour(fill);
  g.strokePath(v, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
  const float kr = r - 5.0f;
  g.setGradientFill(juce::ColourGradient(cap.brighter(0.3f), c.x, c.y - kr, cap.darker(0.5f), c.x, c.y + kr, false));
  g.fillEllipse(c.x - kr, c.y - kr, 2 * kr, 2 * kr);
  const auto p0 = polar(c, kr * 0.3f, a), p1 = polar(c, kr * 0.9f, a);
  g.setColour(mark);
  g.drawLine(p0.x, p0.y, p1.x, p1.y, 1.8f);
}

// ---- switches and lamps ----------------------------------------------------------------------

/** Chrome bat toggle in a nut. `on` throws the bat to the right (or up when vertical). */
inline void batToggle(Graphics& g, Point<float> c, float size, bool on, bool vertical = false) {
  const float nr = size * 0.42f;
  // hex nut
  juce::Path hex;
  for (int i = 0; i < 6; ++i) {
    const auto p = polar(c, nr, kPi / 6.0f + static_cast<float>(i) * kPi / 3.0f);
    if (i == 0) hex.startNewSubPath(p);
    else hex.lineTo(p);
  }
  hex.closeSubPath();
  dropShadow(g, hex, 4.0f, {1, 2}, 0.5f);
  g.setGradientFill(juce::ColourGradient(Colour(0xffe8e8e4), c.x - nr, c.y - nr, Colour(0xff55544f), c.x + nr, c.y + nr, false));
  g.fillPath(hex);
  g.setColour(Colour(0xff1a1a1a));
  g.fillEllipse(c.x - nr * 0.55f, c.y - nr * 0.55f, nr * 1.1f, nr * 1.1f);
  // bat
  const float len = size * 0.62f;
  const float dir = on ? 1.0f : -1.0f;
  const Point<float> tip = vertical ? Point<float>(c.x, c.y - dir * len) : Point<float>(c.x + dir * len, c.y - len * 0.12f);
  juce::Path bat;
  bat.startNewSubPath(c);
  bat.lineTo(tip);
  g.setColour(Colour(0x66000000));
  g.strokePath(bat, juce::PathStrokeType(size * 0.17f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation(1.5f, 2.5f));
  g.setGradientFill(juce::ColourGradient(Colour(0xfff6f6f2), c.x, c.y - size * 0.1f, Colour(0xff6a6a66), c.x, c.y + size * 0.12f, false));
  g.strokePath(bat, juce::PathStrokeType(size * 0.17f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
  g.setColour(Colour(0xfffafaf8));
  g.fillEllipse(tip.x - size * 0.11f, tip.y - size * 0.11f, size * 0.22f, size * 0.22f);
}

/** A jewel lamp: dark housing, coloured lens that glows when lit. */
inline void jewel(Graphics& g, Point<float> c, float r, Colour lens, bool lit) {
  g.setGradientFill(juce::ColourGradient(Colour(0xff3a3a3a), c.x, c.y - r, Colour(0xff070707), c.x, c.y + r, false));
  g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
  const float lr = r * 0.62f;
  if (lit) {
    g.setGradientFill(juce::ColourGradient(lens.withAlpha(0.55f), c, lens.withAlpha(0.0f), c.translated(r * 2.4f, 0), true));
    g.fillEllipse(c.x - r * 2.4f, c.y - r * 2.4f, r * 4.8f, r * 4.8f);
  }
  const Colour body = lit ? lens : lens.darker(1.6f).withSaturation(lens.getSaturation() * 0.5f);
  g.setGradientFill(juce::ColourGradient(lit ? Colour(0xfffffbe8) : body.brighter(0.4f), c.x - lr * 0.3f, c.y - lr * 0.4f, body.darker(0.6f), c.x + lr, c.y + lr, true));
  g.fillEllipse(c.x - lr, c.y - lr, 2 * lr, 2 * lr);
  g.setColour(Colour(0x99ffffff));
  g.fillEllipse(c.x - lr * 0.5f, c.y - lr * 0.6f, lr * 0.45f, lr * 0.35f);
}

/** A hex nut holding a small lamp (the limiter's two buttons). */
inline void hexLamp(Graphics& g, Point<float> c, float r, bool lit) {
  juce::Path hex;
  for (int i = 0; i < 6; ++i) {
    const auto p = polar(c, r, static_cast<float>(i) * kPi / 3.0f);
    if (i == 0) hex.startNewSubPath(p);
    else hex.lineTo(p);
  }
  hex.closeSubPath();
  dropShadow(g, hex, 5.0f, {1, 2}, 0.6f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff3a3a3a), c.x - r, c.y - r, Colour(0xff050505), c.x + r, c.y + r, false));
  g.fillPath(hex);
  g.setColour(Colour(0x30ffffff));
  g.strokePath(hex, juce::PathStrokeType(0.8f));
  jewel(g, c, r * 0.48f, Colour(0xfff0c060), lit);
}

/** A black square key with a letter (the rack's selector grid). */
inline void keyCap(Graphics& g, Rectangle<float> r, const juce::String& label, bool on, bool down) {
  auto k = r.reduced(1.0f);
  dropShadow(g, rounded(k, 3.0f), 3.0f, {0, down ? 1 : 2}, 0.55f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff2a2a2a), k.getX(), k.getY(), Colour(0xff080808), k.getX(), k.getBottom(), false));
  g.fillRoundedRectangle(k, 3.0f);
  auto face = k.reduced(k.getWidth() * 0.16f);
  if (down) face = face.translated(0, 0.8f);
  g.setGradientFill(juce::ColourGradient(on ? Colour(0xff3d3a33) : Colour(0xff1d1d1d), face.getX(), face.getY(), on ? Colour(0xff26241f) : Colour(0xff0e0e0e), face.getX(), face.getBottom(), false));
  g.fillRoundedRectangle(face, 2.0f);
  g.setColour(on ? Colour(0xfff6c35a) : Colour(0xffd8d8d4));
  g.drawRoundedRectangle(face.reduced(0.5f), 2.0f, 0.9f);
  if (label.isNotEmpty()) text(g, label, face, face.getHeight() * 0.62f, on ? Colour(0xfffbd78a) : Colour(0xffe6e6e2), true, juce::Justification::centred, 0.0f);
  if (on) {
    g.setGradientFill(juce::ColourGradient(Colour(0x40f6c35a), face.getCentre(), Colour(0x00f6c35a), face.getCentre().translated(face.getWidth(), 0), true));
    g.fillRect(k.expanded(4));
  }
}

/** Small square power key with the power symbol. */
inline void powerKey(Graphics& g, Rectangle<float> r, bool on, Colour panel) {
  dropShadow(g, rounded(r, 2.0f), 3.0f, {0, 1}, 0.5f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff2a2a2c), r.getX(), r.getY(), Colour(0xff0b0b0c), r.getX(), r.getBottom(), false));
  g.fillRoundedRectangle(r, 2.0f);
  g.setColour(panel.withAlpha(0.6f));
  g.drawRoundedRectangle(r, 2.0f, 0.8f);
  const auto c = r.getCentre();
  const float s = r.getWidth() * 0.26f;
  juce::Path p;
  p.addCentredArc(c.x, c.y, s, s, 0.0f, kPi * 0.2f, kPi * 1.8f, true);
  p.startNewSubPath(c.x, c.y - s * 1.25f);
  p.lineTo(c.x, c.y - s * 0.1f);
  const Colour ink = on ? Colour(0xfff2f6ff) : Colour(0xff6a6a6e);
  if (on) {
    g.setColour(Colour(0x5599ccff));
    g.strokePath(p, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
  }
  g.setColour(ink);
  g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** A tiny slide switch in a black slot (the teal EQ's curve switches). */
inline void miniSlide(Graphics& g, Rectangle<float> r, bool right) {
  g.setColour(Colour(0x66000000));
  g.fillRoundedRectangle(r.translated(0, 1), 2.0f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff050505), r.getX(), r.getY(), Colour(0xff1e1e1e), r.getX(), r.getBottom(), false));
  g.fillRoundedRectangle(r, 2.0f);
  const float d = r.getHeight() * 0.5f;
  const Point<float> c(right ? r.getRight() - r.getHeight() * 0.6f : r.getX() + r.getHeight() * 0.6f, r.getCentreY());
  g.setGradientFill(juce::ColourGradient(Colour(0xfff4f4f0), c.x - d * 0.3f, c.y - d * 0.3f, Colour(0xff8a8a86), c.x + d, c.y + d, false));
  g.fillEllipse(c.x - d * 0.55f, c.y - d * 0.55f, d * 1.1f, d * 1.1f);
}

// ---- meters ---------------------------------------------------------------------------------

/** Classic VU: arc scale, red zone, needle. `pos` 0..1 is the needle travel. `lit` warms the face. */
inline void vuMeter(Graphics& g, Rectangle<float> r, float pos, bool lit, Colour faceTop, Colour faceBottom, Colour ink, Colour red, const juce::String& caption,
                    const juce::String& subcaption) {
  // bezel
  dropShadow(g, rounded(r, 6.0f), 8.0f, {0, 3}, 0.7f);
  g.setGradientFill(juce::ColourGradient(Colour(0xff2c2c2c), r.getX(), r.getY(), Colour(0xff050505), r.getX(), r.getBottom(), false));
  g.fillRoundedRectangle(r, 6.0f);
  auto face = r.reduced(r.getHeight() * 0.09f);
  g.setGradientFill(juce::ColourGradient(faceTop, face.getCentreX(), face.getY() + face.getHeight() * 0.9f, faceBottom, face.getX(), face.getY(), true));
  g.fillRoundedRectangle(face, 3.0f);
  if (lit) {
    g.setGradientFill(juce::ColourGradient(Colour(0x66ffd060), face.getCentreX(), face.getBottom(), Colour(0x00ffd060), face.getCentreX(), face.getY(), true));
    g.fillRoundedRectangle(face, 3.0f);
  }
  Graphics::ScopedSaveState s(g);
  g.reduceClipRegion(face.toNearestInt());
  const Point<float> pivot(face.getCentreX(), face.getBottom() + face.getHeight() * 0.30f);
  const float rad = face.getHeight() * 0.95f;
  const float a0 = -0.80f, a1 = 0.80f, redFrom = 0.80f;
  // arcs
  juce::Path arc, redArc;
  arc.addCentredArc(pivot.x, pivot.y, rad * 0.80f, rad * 0.80f, 0.0f, a0, a0 + (a1 - a0) * redFrom, true);
  redArc.addCentredArc(pivot.x, pivot.y, rad * 0.80f, rad * 0.80f, 0.0f, a0 + (a1 - a0) * redFrom, a1, true);
  g.setColour(ink);
  g.strokePath(arc, juce::PathStrokeType(1.0f));
  g.setColour(red);
  g.strokePath(redArc, juce::PathStrokeType(3.0f));
  const char* labels[] = {"20", "10", "7", "5", "3", "1", "0", "1", "2", "3"};
  const float at[] = {0.0f, 0.25f, 0.37f, 0.47f, 0.60f, 0.73f, 0.80f, 0.86f, 0.93f, 1.0f};
  const float fs = face.getHeight() * 0.12f;
  for (int i = 0; i < 10; ++i) {
    const float a = a0 + (a1 - a0) * at[i];
    const auto p = polar(pivot, rad * 0.80f, a), q = polar(pivot, rad * 0.87f, a);
    const Colour c = at[i] >= redFrom && i > 6 ? red : ink;
    g.setColour(c);
    g.drawLine(p.x, p.y, q.x, q.y, 1.2f);
    const auto t = polar(pivot, rad * 0.95f, a);
    text(g, (i > 6 ? "+" : (i < 6 ? "-" : "")) + juce::String(labels[i]), Rectangle<float>(t.x - fs * 1.2f, t.y - fs * 0.6f, fs * 2.4f, fs * 1.2f), fs * (i == 0 ? 0.85f : 1.0f), c,
         true, juce::Justification::centred, -0.02f);
  }
  for (int i = 0; i <= 20; ++i) {  // minor ticks
    const float a = a0 + (a1 - a0) * static_cast<float>(i) / 20.0f;
    const auto p = polar(pivot, rad * 0.80f, a), q = polar(pivot, rad * 0.835f, a);
    g.setColour(static_cast<float>(i) / 20.0f > redFrom ? red : ink);
    g.drawLine(p.x, p.y, q.x, q.y, 0.7f);
  }
  text(g, "VU", Rectangle<float>(face.getCentreX() - 20, face.getY() + face.getHeight() * 0.50f, 40, fs * 1.3f), fs * 1.15f, ink, true);
  if (caption.isNotEmpty())
    text(g, caption, Rectangle<float>(face.getX(), face.getY() + face.getHeight() * 0.66f, face.getWidth(), fs * 1.1f), face.getHeight() * 0.10f, ink, true);
  if (subcaption.isNotEmpty())
    text(g, subcaption, Rectangle<float>(face.getX(), face.getY() + face.getHeight() * 0.78f, face.getWidth(), fs), face.getHeight() * 0.07f, ink, false);
  // needle
  const float a = a0 + (a1 - a0) * juce::jlimit(-0.03f, 1.03f, pos);
  const auto tip = polar(pivot, rad * 0.88f, a);
  const auto base = polar(pivot, rad * 0.40f, a);
  g.setColour(Colour(0x44000000));
  g.drawLine(base.x + 1.5f, base.y + 1.5f, tip.x + 1.5f, tip.y + 1.5f, 1.4f);
  g.setColour(Colour(0xff151515));
  g.drawLine(base.x, base.y, tip.x, tip.y, 1.4f);
  // glass
  g.setGradientFill(juce::ColourGradient(Colour(0x30ffffff), face.getX(), face.getY(), Colour(0x00ffffff), face.getX(), face.getCentreY(), false));
  g.fillRect(face);
}

}  // namespace ppj::fp

namespace ppj {

// ---- controls ---------------------------------------------------------------------------------

/** A rotary knob that draws itself with any of the fp:: knob painters. */
class FaceKnob : public juce::Slider {
 public:
  using Painter = std::function<void(juce::Graphics&, juce::Rectangle<float>, float angle, float pos)>;

  FaceKnob(juce::AudioProcessorValueTreeState& state, const juce::String& id, Painter painter, float start = fp::kStart, float end = fp::kEnd)
      : juce::Slider(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox), painter_(std::move(painter)), start_(start), end_(end) {
    setRotaryParameters(start, end, true);
    attach_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, id, *this);
    if (auto* p = state.getParameter(id)) {
      setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
      setTooltip(p->getName(64));
    }
    setPopupDisplayEnabled(true, false, nullptr);
    setVelocityBasedMode(false);
    setMouseDragSensitivity(220);
  }

  /** Room around the knob for its shadow, so the shadow is not cut off at the component's edge. */
  void setPad(float pad) { pad_ = pad; }

  void paint(juce::Graphics& g) override {
    const auto pos = static_cast<float>(valueToProportionOfLength(getValue()));
    painter_(g, getLocalBounds().toFloat().reduced(pad_), start_ + pos * (end_ - start_), pos);
  }

  bool hitTest(int x, int y) override {
    const auto r = getLocalBounds().toFloat().reduced(pad_);
    return r.getCentre().getDistanceFrom({static_cast<float>(x), static_cast<float>(y)}) <= juce::jmin(r.getWidth(), r.getHeight()) * 0.5f + 2.0f;
  }

 private:
  float pad_ = 0.0f;
  Painter painter_;
  float start_, end_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach_;
};

/** A clickable parameter control drawn by a face: toggles a bool, cycles or selects a choice, or holds a momentary bool. */
class FaceButton : public juce::Component, public juce::SettableTooltipClient {
 public:
  enum Mode { Toggle, Cycle, Select, Momentary };
  struct Look {
    float value;      // the parameter's real value
    bool on;          // toggled on, or the selected choice
    bool over, down;
    juce::String text;  // the current choice's name, for Cycle
  };
  using Painter = std::function<void(juce::Graphics&, juce::Rectangle<float>, const Look&)>;

  FaceButton(juce::AudioProcessorValueTreeState& state, const juce::String& id, Mode mode, Painter painter, int selectIndex = 0)
      : mode_(mode), index_(selectIndex), painter_(std::move(painter)) {
    param_ = state.getParameter(id);
    jassert(param_ != nullptr);
    attach_ = std::make_unique<juce::ParameterAttachment>(*param_, [this](float v) {
      value_ = v;
      repaint();
    });
    attach_->sendInitialUpdate();
    setTooltip(param_->getName(64));
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
  }

  void setPad(float pad) { pad_ = pad; }

  void paint(juce::Graphics& g) override {
    Look l{value_, isOn(), over_, down_, param_->getCurrentValueAsText()};
    painter_(g, getLocalBounds().toFloat().reduced(pad_), l);
  }

  bool hitTest(int x, int y) override { return getLocalBounds().toFloat().reduced(pad_).contains(static_cast<float>(x), static_cast<float>(y)); }

  void mouseEnter(const juce::MouseEvent&) override { over_ = true, repaint(); }
  void mouseExit(const juce::MouseEvent&) override { over_ = false, repaint(); }
  void mouseDown(const juce::MouseEvent& e) override {
    down_ = true;
    const int steps = param_->getNumSteps();
    switch (mode_) {
      case Toggle: attach_->setValueAsCompleteGesture(value_ > 0.5f ? 0.0f : 1.0f); break;
      case Momentary: attach_->beginGesture(), attach_->setValueAsPartOfGesture(1.0f); break;
      case Select: attach_->setValueAsCompleteGesture(static_cast<float>(index_)); break;
      case Cycle: {
        const int n = juce::jmax(2, steps);
        const int now = juce::roundToInt(value_);
        const int next = e.mods.isRightButtonDown() || e.mods.isShiftDown() ? (now + n - 1) % n : (now + 1) % n;
        attach_->setValueAsCompleteGesture(static_cast<float>(next));
        break;
      }
    }
    repaint();
  }
  void mouseUp(const juce::MouseEvent&) override {
    down_ = false;
    if (mode_ == Momentary) attach_->setValueAsPartOfGesture(0.0f), attach_->endGesture();
    repaint();
  }

 private:
  bool isOn() const { return mode_ == Select ? juce::roundToInt(value_) == index_ : value_ > 0.5f; }

  Mode mode_;
  int index_;
  Painter painter_;
  juce::RangedAudioParameter* param_ = nullptr;
  std::unique_ptr<juce::ParameterAttachment> attach_;
  float value_ = 0.0f, pad_ = 0.0f;
  bool over_ = false, down_ = false;
};

/** What the window needs from a processor, so faces work with any of ours. */
struct FaceHost {
  juce::AudioProcessor* processor = nullptr;
  juce::AudioProcessorValueTreeState* state = nullptr;
  juce::String productName;
  juce::StringArray presetNames;
  std::function<int()> currentPreset;      // matching preset, or -1
  std::function<void(int)> loadPreset;
  std::function<juce::String()> copySettings;        // optional
  std::function<void(const juce::String&)> pasteSettings;  // optional
  std::function<float()> meter;            // the plugin's own meter, normalised 0..1, optional
  std::function<float()> level;            // output peak, linear, optional
  juce::String bypassId;                   // the parameter the bar's BYPASS button drives
  bool bypassIsOn = false;                 // true when that parameter is an "On" switch (bypassed = off)
};

/** Colours the bar and drawer take from the face. */
struct FaceColours {
  juce::Colour drawer{0xff1e1e1e}, drawerInk{0xffe8e4dc}, drawerSoft{0xff9a958c}, accent{0xffe0a040}, knob{0xff2a2a2a};
};

/** A face: a component drawn at a fixed design size. */
class Face : public juce::Component {
 public:
  explicit Face(FaceHost& host) : host_(host) {}
  virtual juce::Point<int> designSize() const = 0;
  virtual FaceColours colours() const { return {}; }
  /** Called ~30 times a second for meters and lamps. */
  virtual void tick() {}

  /** Every parameter ID a face control is bound to; the drawer shows the rest. */
  const std::set<juce::String>& used() const { return used_; }

 protected:
  juce::AudioProcessorValueTreeState& state() { return *host_.state; }

  FaceKnob& knob(const juce::String& id, FaceKnob::Painter painter, juce::Rectangle<int> bounds, float start = fp::kStart, float end = fp::kEnd) {
    used_.insert(id);
    knobs_.push_back(std::make_unique<FaceKnob>(state(), id, std::move(painter), start, end));
    addAndMakeVisible(*knobs_.back());
    const int pad = juce::roundToInt(bounds.getWidth() * 0.4f) + 4;
    knobs_.back()->setPad(static_cast<float>(pad));
    knobs_.back()->setBounds(bounds.expanded(pad));
    return *knobs_.back();
  }

  FaceButton& button(const juce::String& id, FaceButton::Mode mode, FaceButton::Painter painter, juce::Rectangle<int> bounds, int selectIndex = 0) {
    used_.insert(id);
    buttons_.push_back(std::make_unique<FaceButton>(state(), id, mode, std::move(painter), selectIndex));
    addAndMakeVisible(*buttons_.back());
    const int pad = 10;
    buttons_.back()->setPad(static_cast<float>(pad));
    buttons_.back()->setBounds(bounds.expanded(pad));
    return *buttons_.back();
  }

  /** Smoothed meter reading: fast attack, slow fall, like a needle. */
  static float ballistics(float current, float target, float up = 0.5f, float down = 0.12f) { return current + (target - current) * (target > current ? up : down); }

  /** Output peak as a 0..1 position over a dB window. */
  float levelPos(float floorDb = -48.0f, float topDb = 3.0f) const {
    if (!host_.level) return 0.0f;
    const float db = juce::Decibels::gainToDecibels(host_.level(), -100.0f);
    return juce::jlimit(0.0f, 1.0f, (db - floorDb) / (topDb - floorDb));
  }

  FaceHost& host_;

 private:
  std::set<juce::String> used_;
  std::vector<std::unique_ptr<FaceKnob>> knobs_;
  std::vector<std::unique_ptr<FaceButton>> buttons_;
};

// ---- the drawer --------------------------------------------------------------------------------

/** Every parameter the face leaves out, grouped by the "Section: " prefix of its name. */
class Drawer : public juce::Component {
 public:
  static constexpr int kCell = 78, kCellH = 92, kHeader = 22, kPad = 14;

  Drawer(FaceHost& host, const std::set<juce::String>& skip, FaceColours colours) : colours_(colours) {
    auto& st = *host.state;
    for (auto* p : host.processor->getParameters()) {
      auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p);
      if (rp == nullptr || skip.count(rp->getParameterID()) > 0) continue;
      const juce::String full = rp->getName(128);
      const int colon = full.indexOf(": ");
      const juce::String section = colon > 0 ? full.substring(0, colon) : juce::String("Main");
      const juce::String name = colon > 0 ? full.substring(colon + 2) : full;
      Group* grp = nullptr;
      for (auto& gp : groups_)
        if (gp->name == section) grp = gp.get();
      if (grp == nullptr) {
        groups_.push_back(std::make_unique<Group>());
        grp = groups_.back().get();
        grp->name = section;
      }
      auto cell = std::make_unique<Cell>();
      cell->name = name;
      const FaceColours c = colours_;
      if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(rp)) {
        juce::ignoreUnused(choice);
        cell->button = std::make_unique<FaceButton>(st, rp->getParameterID(), FaceButton::Cycle, [c](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) {
          pill(g, r, l.text, true, l.over, c);
        });
        cell->tall = false;
      } else if (dynamic_cast<juce::AudioParameterBool*>(rp) != nullptr) {
        const bool momentary = rp->getParameterID().length() > 0 && isMomentaryName(name);
        cell->button = std::make_unique<FaceButton>(st, rp->getParameterID(), momentary ? FaceButton::Momentary : FaceButton::Toggle,
                                                    [c, name](juce::Graphics& g, juce::Rectangle<float> r, const FaceButton::Look& l) { pill(g, r, name, l.on || l.down, l.over, c); });
        cell->tall = false;
        cell->labelled = false;
      } else {
        cell->knob = std::make_unique<FaceKnob>(st, rp->getParameterID(), [c](juce::Graphics& g, juce::Rectangle<float> r, float, float pos) {
          fp::drawerKnob(g, r, pos, c.drawerSoft.withAlpha(0.35f), c.accent, c.knob, c.drawerInk);
        });
        cell->value = rp;
      }
      if (cell->knob) addAndMakeVisible(*cell->knob);
      if (cell->button) addAndMakeVisible(*cell->button);
      grp->cells.push_back(std::move(cell));
    }
  }

  bool isEmpty() const { return groups_.empty(); }

  /** Lays the groups out for a width; returns the height they need. */
  int layout(int width) {
    int y = kPad;
    for (auto& gp : groups_) {
      gp->title = {kPad, y, width - 2 * kPad, kHeader};
      y += kHeader + 2;
      int x = kPad, rowH = 0;
      for (auto& c : gp->cells) {
        const int w = c->tall ? kCell : kCell + 22, h = c->tall ? kCellH : 46;
        if (x + w > width - kPad) {
          x = kPad;
          y += rowH + 6;
          rowH = 0;
        }
        c->area = {x, y, w, h};
        if (c->knob) c->knob->setBounds(c->area.withTrimmedTop(16).withHeight(52).withSizeKeepingCentre(52, 52));
        if (c->button) c->button->setBounds(c->area.withTrimmedTop(c->labelled ? 18 : 10).withHeight(24).reduced(4, 0));
        x += w + 6;
        rowH = juce::jmax(rowH, h);
      }
      y += rowH + 10;
    }
    return y + kPad;
  }

  void paint(juce::Graphics& g) override {
    g.fillAll(colours_.drawer);
    for (auto& gp : groups_) {
      fp::text(g, gp->name.toUpperCase(), gp->title.toFloat(), 11.0f, colours_.accent, true, juce::Justification::centredLeft, 0.12f);
      g.setColour(colours_.drawerSoft.withAlpha(0.25f));
      g.fillRect(gp->title.getX(), gp->title.getBottom() - 2, gp->title.getWidth(), 1);
      for (auto& c : gp->cells) {
        if (c->labelled) fp::text(g, c->name, c->area.toFloat().withHeight(15), 10.5f, colours_.drawerInk, false, juce::Justification::centred, 0.02f);
        if (c->value) fp::text(g, c->value->getCurrentValueAsText(), c->area.toFloat().withTrimmedTop(70).withHeight(16), 10.0f, colours_.drawerSoft, false, juce::Justification::centred, 0.0f);
      }
    }
  }

  void refreshValues() {
    // value text under knobs changes as the knobs move
    for (auto& gp : groups_)
      for (auto& c : gp->cells)
        if (c->value) {
          const auto t = c->value->getCurrentValueAsText();
          if (t != c->shown) {
            c->shown = t;
            repaint(c->area);
          }
        }
  }

 private:
  static bool isMomentaryName(const juce::String& n) { return n.startsWith("Kill") || n.contains("Hold"); }

  static void pill(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, bool on, bool over, const FaceColours& c) {
    g.setColour(on ? c.accent : (over ? c.drawerSoft.withAlpha(0.25f) : c.drawerSoft.withAlpha(0.12f)));
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    g.setColour(on ? c.accent.brighter(0.3f) : c.drawerSoft.withAlpha(0.5f));
    g.drawRoundedRectangle(r.reduced(0.5f), r.getHeight() * 0.5f, 1.0f);
    fp::text(g, label, r, 10.5f, on ? c.drawer : c.drawerInk, true, juce::Justification::centred, 0.02f);
  }

  struct Cell {
    juce::String name, shown;
    juce::Rectangle<int> area;
    bool tall = true, labelled = true;
    std::unique_ptr<FaceKnob> knob;
    std::unique_ptr<FaceButton> button;
    juce::RangedAudioParameter* value = nullptr;
  };
  struct Group {
    juce::String name;
    juce::Rectangle<int> title;
    std::vector<std::unique_ptr<Cell>> cells;
  };
  FaceColours colours_;
  std::vector<std::unique_ptr<Group>> groups_;
};

// ---- the window -------------------------------------------------------------------------------

class BarLook : public juce::LookAndFeel_V4 {
 public:
  BarLook() {
    const juce::Colour bg(0xff161616), ink(0xffdedad2), soft(0xff8a867e), line(0xff3a3a3a);
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff0c0c0c));
    setColour(juce::ComboBox::textColourId, ink);
    setColour(juce::ComboBox::outlineColourId, line);
    setColour(juce::ComboBox::arrowColourId, soft);
    setColour(juce::PopupMenu::backgroundColourId, bg);
    setColour(juce::PopupMenu::textColourId, ink);
    setColour(juce::PopupMenu::headerTextColourId, soft);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff3a3226));
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xfff2c46a));
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xff0c0c0c));
    setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3a3226));
    setColour(juce::TextButton::textColourOffId, ink);
    setColour(juce::TextButton::textColourOnId, juce::Colour(0xfff2c46a));
    setColour(juce::BubbleComponent::backgroundColourId, juce::Colour(0xf0141414));
    setColour(juce::BubbleComponent::outlineColourId, line);
    setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xf0141414));
    setColour(juce::TooltipWindow::textColourId, ink);
    setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff4a4a4a));
  }
  juce::Font getComboBoxFont(juce::ComboBox&) override { return fp::font(12.5f); }
  juce::Font getPopupMenuFont() override { return fp::font(13.0f); }
  juce::Font getTextButtonFont(juce::TextButton&, int) override { return fp::font(11.5f, true, 0.04f); }
  juce::Font getSliderPopupFont(juce::Slider&) override { return fp::font(12.5f, true); }
  int getSliderPopupPlacement(juce::Slider&) override { return juce::BubbleComponent::above; }
  void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool lit = b.getToggleState() || down;
    g.setColour(lit ? juce::Colour(0xff3a3226) : (over ? juce::Colour(0xff202020) : juce::Colour(0xff0c0c0c)));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(lit ? juce::Colour(0xff8a6a32) : juce::Colour(0xff333333));
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
  }
};

/** Bar + face + drawer, scaled together. */
class FaceEditor : public juce::AudioProcessorEditor, private juce::Timer {
 public:
  static constexpr int kBar = 38;

  FaceEditor(FaceHost host, std::function<std::unique_ptr<Face>(FaceHost&)> makeFace)
      : juce::AudioProcessorEditor(host.processor), host_(std::move(host)) {
    setLookAndFeel(&look_);
    face_ = makeFace(host_);
    design_ = face_->designSize();
    const auto colours = face_->colours();

    root_.addAndMakeVisible(*face_);
    face_->setBounds(0, kBar, design_.x, design_.y);

    // ---- bar
    root_.addAndMakeVisible(bar_);
    bar_.setBounds(0, 0, design_.x, kBar);
    bar_.name = host_.productName;
    for (int i = 0; i < host_.presetNames.size(); ++i) presets_.addItem(host_.presetNames[i], i + 1);
    presets_.setTextWhenNothingSelected("Custom");
    presets_.onChange = [this] {
      const int id = presets_.getSelectedId();
      if (id > 0 && host_.currentPreset && id - 1 != host_.currentPreset()) host_.loadPreset(id - 1);
    };
    bar_.addAndMakeVisible(presets_);
    prev_.setButtonText("<");
    next_.setButtonText(">");
    prev_.onClick = [this] { step(-1); };
    next_.onClick = [this] { step(1); };
    bar_.addAndMakeVisible(prev_);
    bar_.addAndMakeVisible(next_);
    if (host_.copySettings) {
      copy_.setButtonText("COPY");
      copy_.setTooltip("Copy settings to the clipboard");
      copy_.onClick = [this] { juce::SystemClipboard::copyTextToClipboard(host_.copySettings()); };
      bar_.addAndMakeVisible(copy_);
    }
    if (host_.pasteSettings) {
      paste_.setButtonText("PASTE");
      paste_.setTooltip("Paste settings from the clipboard");
      paste_.onClick = [this] {
        const auto t = juce::SystemClipboard::getTextFromClipboard().trim();
        if (t.isNotEmpty() && t.length() < 4000) host_.pasteSettings(t);
      };
      bar_.addAndMakeVisible(paste_);
    }

    if (host_.bypassId.isNotEmpty())
      if (auto* p = host_.state->getParameter(host_.bypassId)) {
        // One BYPASS key in the same place on every plugin; it drives the same switch as any
        // power key drawn on the panel, so the two always agree.
        bypass_.setButtonText("BYPASS");
        bypass_.setTooltip("Bypass: pass the audio through untouched");
        bypass_.setClickingTogglesState(false);
        bypassAttach_ = std::make_unique<juce::ParameterAttachment>(*p, [this](float v) {
          const bool bypassed = host_.bypassIsOn ? v < 0.5f : v > 0.5f;
          bypass_.setToggleState(bypassed, juce::dontSendNotification);
          face_->setAlpha(bypassed ? 0.55f : 1.0f);
        });
        bypass_.onClick = [this] {
          const bool bypassNow = !bypass_.getToggleState();
          bypassAttach_->setValueAsCompleteGesture(host_.bypassIsOn == bypassNow ? 0.0f : 1.0f);
        };
        bypassAttach_->sendInitialUpdate();
        bar_.addAndMakeVisible(bypass_);
      }

    // ---- drawer
    auto skip = face_->used();
    if (host_.bypassId.isNotEmpty()) skip.insert(host_.bypassId);
    drawer_ = std::make_unique<Drawer>(host_, skip, colours);
    if (!drawer_->isEmpty()) {
      more_.setButtonText("MORE");
      more_.setClickingTogglesState(true);
      more_.setTooltip("Every other control");
      more_.onClick = [this] { showDrawer(more_.getToggleState()); };
      bar_.addAndMakeVisible(more_);
      drawerView_.setViewedComponent(drawer_.get(), false);
      drawerView_.setScrollBarsShown(true, false);
      drawerView_.setScrollBarThickness(8);
      drawerFrame_.colour = colours.drawer;
      drawerFrame_.accent = colours.accent;
      drawerFrame_.addAndMakeVisible(drawerView_);
      root_.addChildComponent(drawerFrame_);
    }
    layoutBar();

    // value bubbles belong to this window, not the desktop (hosts dislike stray top-level windows)
    for (auto* parent : {static_cast<juce::Component*>(face_.get()), static_cast<juce::Component*>(drawer_.get())})
      for (auto* c : parent->getChildren())
        if (auto* s = dynamic_cast<juce::Slider*>(c)) s->setPopupDisplayEnabled(true, false, this);

    addAndMakeVisible(root_);
    root_.setBounds(0, 0, design_.x, design_.y + kBar);

    const double aspect = static_cast<double>(design_.x) / static_cast<double>(design_.y + kBar);
    setResizable(true, true);
    setResizeLimits(juce::roundToInt(design_.x * 0.6), juce::roundToInt((design_.y + kBar) * 0.6), juce::roundToInt(design_.x * 2.0), juce::roundToInt((design_.y + kBar) * 2.0));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(aspect);
    setSize(design_.x, design_.y + kBar);
    tooltips_.setMillisecondsBeforeTipAppears(900);
    startTimerHz(30);
  }

  ~FaceEditor() override {
    stopTimer();
    bypassAttach_.reset();
    setLookAndFeel(nullptr);
  }

  void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::black); }

  void resized() override {
    const float scale = static_cast<float>(getWidth()) / static_cast<float>(design_.x);
    root_.setTransform(juce::AffineTransform::scale(scale));
  }

 private:
  struct Bar : juce::Component {
    juce::String name;
    int nameWidth = 170;  // what the bar's controls leave free on the left
    void paint(juce::Graphics& g) override {
      auto r = getLocalBounds().toFloat();
      g.setGradientFill(juce::ColourGradient(juce::Colour(0xff222222), 0, 0, juce::Colour(0xff111111), 0, r.getBottom(), false));
      g.fillRect(r);
      g.setColour(juce::Colour(0xff050505));
      g.fillRect(r.removeFromBottom(1.0f));
      auto left = getLocalBounds().toFloat().reduced(12, 6).removeFromLeft(static_cast<float>(nameWidth - 6));
      fp::text(g, "TONEWERX", left.removeFromTop(11), 9.0f, juce::Colour(0xff8a867e), true, juce::Justification::centredLeft, 0.25f);
      g.setColour(juce::Colour(0xffe8e4dc));
      g.setFont(fp::font(12.5f, true, 0.05f));
      g.drawFittedText(name.toUpperCase(), left.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
  };
  struct DrawerFrame : juce::Component {
    juce::Colour colour, accent;
    void paint(juce::Graphics& g) override {
      g.setColour(colour);
      g.fillRect(getLocalBounds());
      g.setColour(accent.withAlpha(0.8f));
      g.fillRect(0, 0, getWidth(), 2);
    }
    void resized() override {
      if (getNumChildComponents() > 0) getChildComponent(0)->setBounds(getLocalBounds().withTrimmedTop(2));
    }
  };

  void layoutBar() {
    auto r = juce::Rectangle<int>(0, 0, design_.x, kBar).reduced(10, 7);
    bar_.nameWidth = juce::jmin(170, design_.x / 4);
    r.removeFromLeft(bar_.nameWidth);
    if (bypassAttach_ != nullptr) {
      bypass_.setBounds(r.removeFromRight(68));
      r.removeFromRight(8);
    }
    if (!drawer_->isEmpty()) {
      more_.setBounds(r.removeFromRight(58));
      r.removeFromRight(8);
    }
    if (host_.pasteSettings) {
      paste_.setBounds(r.removeFromRight(54));
      r.removeFromRight(4);
    }
    if (host_.copySettings) {
      copy_.setBounds(r.removeFromRight(50));
      r.removeFromRight(10);
    }
    next_.setBounds(r.removeFromRight(24));
    r.removeFromRight(3);
    const int w = juce::jmin(220, r.getWidth() - 27);
    presets_.setBounds(r.removeFromRight(w));
    r.removeFromRight(3);
    prev_.setBounds(r.removeFromRight(24));
  }

  void showDrawer(bool show) {
    const int h = juce::roundToInt(design_.y * 0.62f);
    const int contentH = drawer_->layout(design_.x - 10);
    drawer_->setSize(design_.x - 10, contentH);
    const juce::Rectangle<int> open(0, kBar + design_.y - juce::jmin(h, contentH + 2), design_.x, juce::jmin(h, contentH + 2));
    const juce::Rectangle<int> closed = open.withY(kBar + design_.y);
    auto& anim = juce::Desktop::getInstance().getAnimator();
    if (show) {
      drawerFrame_.setBounds(closed);
      drawerFrame_.setVisible(true);
      drawerFrame_.toFront(false);
      anim.animateComponent(&drawerFrame_, open, 1.0f, 180, false, 0.0, 0.0);
    } else {
      anim.animateComponent(&drawerFrame_, closed, 1.0f, 160, true, 0.0, 0.0);
    }
    bar_.toFront(false);
  }

  void step(int dir) {
    const int n = host_.presetNames.size();
    if (n == 0) return;
    const int now = host_.currentPreset ? host_.currentPreset() : -1;
    const int next = now < 0 ? (dir > 0 ? 0 : n - 1) : (now + dir + n) % n;
    host_.loadPreset(next);
  }

  void timerCallback() override {
    face_->tick();
    if (++tick_ % 6 == 0) {
      const int match = host_.currentPreset ? host_.currentPreset() : -1;
      if (match + 1 != presets_.getSelectedId()) presets_.setSelectedId(match + 1, juce::dontSendNotification);
    }
    if (drawerFrame_.isVisible() && tick_ % 3 == 0) drawer_->refreshValues();
  }

  FaceHost host_;
  BarLook look_;
  juce::Point<int> design_;
  juce::Component root_;
  Bar bar_;
  std::unique_ptr<Face> face_;
  juce::ComboBox presets_;
  juce::TextButton prev_, next_, copy_, paste_, more_, bypass_;
  std::unique_ptr<juce::ParameterAttachment> bypassAttach_;
  std::unique_ptr<Drawer> drawer_;
  DrawerFrame drawerFrame_;
  juce::Viewport drawerView_;
  juce::TooltipWindow tooltips_{this};
  int tick_ = 0;
};

}  // namespace ppj
