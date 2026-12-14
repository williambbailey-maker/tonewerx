// Voice pack DSP tests. Plain C++, no JUCE. Returns non-zero on failure.
// The voice is synthesised: a pulse train through formant resonators for sung vowels, and
// short noise / sweep bursts for beatbox kicks, snares and hats.
#include <cstdio>
#include <memory>
#include <vector>

#include "../dsp/VoiceMidi.h"
#include "Shell.h"

using pp::VoiceMidi;

static int failures = 0;
#define CHECK(cond, ...)                 \
  do {                                   \
    if (!(cond)) {                       \
      ++failures;                        \
      std::printf("FAIL  " __VA_ARGS__); \
      std::printf("\n");                 \
    }                                    \
  } while (0)

// ---- synthesised performances ------------------------------------------------------------

struct Resonator {
  double b0 = 0, a1 = 0, a2 = 0, y1 = 0, y2 = 0;
  void set(double f, double bw, double sr) {
    const double r = std::exp(-pp::kPi * bw / sr);
    a1 = -2 * r * std::cos(2 * pp::kPi * f / sr);
    a2 = r * r;
    b0 = 1 - r;
  }
  double tick(double x) {
    const double y = b0 * x - a1 * y1 - a2 * y2;
    y2 = y1;
    y1 = y;
    return y;
  }
};

enum Vowel { Ah, Ee, Oo, Hum };

/** A sung vowel: a band-limited sawtooth-ish pulse train through three formants. f0(t) in Hz. */
template <class F>
static void sing(std::vector<float>& out, double sr, double start, double len, Vowel v, F f0, double amp = 0.3) {
  static const double fm[4][3] = {{750, 1200, 2600}, {290, 2250, 3000}, {320, 850, 2400}, {250, 1800, 2600}};
  Resonator r[3];
  for (int k = 0; k < 3; ++k) r[k].set(fm[v][k], v == Hum ? 60 : 90 + 30 * k, sr);
  const int a = static_cast<int>(start * sr), n = static_cast<int>(len * sr);
  double phase = 0, peak = 1e-9;
  std::vector<double> y(n);
  for (int i = 0; i < n; ++i) {
    const double f = f0(i / sr);
    phase += f / sr;
    phase -= std::floor(phase);
    double src = 0;  // sum of harmonics under 5 kHz, falling 6 dB / octave
    for (int h = 1; h * f < 5000.0 && h <= 40; ++h) src += std::sin(2 * pp::kPi * h * phase) / h;
    double s = v == Hum ? 0.8 * std::sin(2 * pp::kPi * phase) + 0.2 * r[0].tick(src) : r[0].tick(src) + 0.6 * r[1].tick(src) + 0.3 * r[2].tick(src);
    y[i] = s;
    if (i > n / 4) peak = std::max(peak, std::abs(s));
  }
  const int ramp = static_cast<int>(0.010 * sr);
  for (int i = 0; i < n && a + i < static_cast<int>(out.size()); ++i) {
    const double env = std::min(1.0, std::min(i, n - 1 - i) / static_cast<double>(ramp));
    out[a + i] += static_cast<float>(amp * env * y[i] / peak);
  }
}

enum Drum { Kick, Snare, Hat, Clap };

static void hit(std::vector<float>& out, double sr, double start, Drum d, double amp = 0.6, uint32_t seed = 1) {
  pp::Rng rng;
  rng.seed(seed * 7919u + static_cast<uint32_t>(d));
  const int a = static_cast<int>(start * sr), n = static_cast<int>(0.25 * sr);
  double phase = 0, prev = 0, prev2 = 0;
  Resonator bp;
  bp.set(1400, 900, sr);
  for (int i = 0; i < n && a + i < static_cast<int>(out.size()); ++i) {
    const double t = i / sr;
    double s = 0;
    const double noise = rng.uni();
    switch (d) {
      case Kick: {  // a lip burst then a falling thump
        const double f = 50.0 + 110.0 * std::exp(-t / 0.030);
        phase += f / sr;
        s = std::sin(2 * pp::kPi * phase) * std::exp(-t / 0.060) + (t < 0.003 ? 0.3 * noise : 0.0);
        break;
      }
      case Snare:
        s = (0.8 * noise + 0.4 * std::sin(2 * pp::kPi * 190.0 * t)) * std::exp(-t / 0.070);
        break;
      case Hat: {  // twice-differenced noise: all top end
        const double hp = noise - 2 * prev + prev2;
        prev2 = prev;
        prev = noise;
        s = 0.35 * hp * std::exp(-t / 0.035);
        break;
      }
      case Clap: {  // three quick band-passed bursts
        const double tt = std::fmod(t, 0.011);
        const double env = t < 0.033 ? std::exp(-tt / 0.003) : std::exp(-(t - 0.033) / 0.080);
        s = 6.0 * bp.tick(noise) * env;
        break;
      }
    }
    out[a + i] += static_cast<float>(amp * s);
  }
}

// ---- running the plugin ------------------------------------------------------------------

struct Run {
  std::vector<pp::MidiEvent> events;
  std::vector<float> l, r;
  std::unique_ptr<pp::Shell<VoiceMidi>> shell;
};

static Run play(const char* settings, std::vector<float> input, double sr = 48000, int block = 256, const char* extra = nullptr, bool learnLast = false) {
  Run run;
  run.shell = std::make_unique<pp::Shell<VoiceMidi>>();
  double v[96];
  pp::parseSettings(VoiceMidi::info(), settings, v);
  if (extra) run.shell->dsp().loadExtra(extra);
  run.shell->setParams(v);
  run.shell->prepare(sr);
  run.l = input;
  run.r = input;
  pp::MidiEvent buf[2048];
  for (size_t i = 0; i < input.size(); i += block) {
    const int m = static_cast<int>(std::min<size_t>(block, input.size() - i));
    float* io[2] = {run.l.data() + i, run.r.data() + i};
    run.shell->process(io, 2, nullptr, 0, m, pp::HostInfo{});
    const int n = run.shell->dsp().takeMidi(buf, 2048);
    run.events.insert(run.events.end(), buf, buf + n);
    if (learnLast) {  // the host side of Learn: hand the buttons back when asked
      double w[96] = {};
      bool mask[96] = {};
      if (run.shell->dsp().takeParamWrites(w, mask))
        for (int k = 0; k < VoiceMidi::kNum; ++k)
          if (mask[k]) v[k] = w[k];
      run.shell->setParams(v);
    }
  }
  return run;
}

struct NoteOn {
  int chan, note, vel;
  double t;
};

static std::vector<NoteOn> noteOns(const Run& run, double sr) {
  std::vector<NoteOn> out;
  for (const auto& e : run.events)
    if ((e.b[0] & 0xF0) == 0x90 && e.b[2] > 0) out.push_back({e.b[0] & 15, e.b[1], e.b[2], e.frame / sr});
  return out;
}

static int count(const Run& run, int status, int d1 = -1) {
  int c = 0;
  for (const auto& e : run.events)
    if ((e.b[0] & 0xF0) == status && (d1 < 0 || e.b[1] == d1)) ++c;
  return c;
}

/** Every note-on has a note-off, and nothing is left held. */
static bool balanced(const Run& run) {
  int held[16][128] = {};
  for (const auto& e : run.events) {
    const int s = e.b[0] & 0xF0, c = e.b[0] & 15;
    if (s == 0x90 && e.b[2] > 0) ++held[c][e.b[1]];
    if (s == 0x80 || (s == 0x90 && e.b[2] == 0)) {
      if (held[c][e.b[1]] <= 0) return false;
      --held[c][e.b[1]];
    }
  }
  for (auto& c : held)
    for (int n : c)
      if (n != 0) return false;
  return true;
}

static uint64_t hashEvents(const Run& run) {
  uint64_t h = 1469598103934665603ull;
  for (const auto& e : run.events) {
    h = (h ^ static_cast<uint64_t>(e.frame)) * 1099511628211ull;
    for (uint8_t b : e.b) h = (h ^ b) * 1099511628211ull;
  }
  for (float f : run.l) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    h = (h ^ u) * 1099511628211ull;
  }
  return h;
}

/** A short performance with a bit of everything, for the generic checks. */
static std::vector<float> medley(double sr) {
  std::vector<float> x(static_cast<size_t>(sr * 3.0));
  sing(x, sr, 0.10, 0.60, Ah, [](double) { return 220.0; });
  sing(x, sr, 0.80, 0.50, Ee, [](double t) { return 196.0 * (1 + 0.01 * std::sin(2 * pp::kPi * 5.5 * t)); });
  hit(x, sr, 1.50, Kick);
  hit(x, sr, 1.80, Snare);
  hit(x, sr, 2.10, Hat);
  sing(x, sr, 2.30, 0.50, Oo, [](double t) { return 150.0 + 60.0 * t; });
  return x;
}

static void common() {
  const auto& info = VoiceMidi::info();
  for (int i = 0; i < info.numPresets; ++i) {
    int keys = 0;
    for (const char* p = info.presets[i].settings; *p; ++p) keys += (*p == '=');
    double v[96], w[96];
    CHECK(pp::parseSettings(info, info.presets[i].settings, v) == keys, "preset '%s' has unknown keys", info.presets[i].name);
    const std::string s = pp::formatSettings(info, v);
    pp::parseSettings(info, s.c_str(), w);
    bool same = true;
    for (int k = 0; k < info.numParams; ++k) same = same && std::abs(v[k] - w[k]) < 1e-6;
    CHECK(same, "preset '%s' does not round-trip", info.presets[i].name);
  }
  for (int a = 0; a < info.numParams; ++a)
    for (int b = a + 1; b < info.numParams; ++b) CHECK(std::strcmp(info.params[a].key, info.params[b].key) != 0, "duplicate key %s", info.params[a].key);

  for (int i = 0; i < info.numPresets; ++i) {
    const char* s = info.presets[i].settings;
    const auto x = medley(48000);
    const Run ref = play(s, x, 48000, 512);
    const uint64_t h = hashEvents(ref);
    for (int block : {1, 37, 128, 4096}) CHECK(hashEvents(play(s, x, 48000, block)) == h, "[%s] block size %d gives different MIDI or audio", info.presets[i].name, block);
    CHECK(balanced(ref), "[%s] notes left hanging", info.presets[i].name);
    for (double sr : {22050.0, 44100.0, 96000.0, 192000.0}) {
      const Run run = play(s, medley(sr), sr, 256);
      bool finite = true;
      for (float f : run.l) finite = finite && std::isfinite(f);
      CHECK(finite, "[%s] not finite at %.0f Hz", info.presets[i].name, sr);
      CHECK(balanced(run), "[%s] notes left hanging at %.0f Hz", info.presets[i].name, sr);
      if (std::strstr(s, "pit=0") == nullptr) CHECK(!noteOns(run, sr).empty(), "[%s] no notes at %.0f Hz", info.presets[i].name, sr);
    }
  }

  // audio passes through untouched with Thru on, and silent with it off
  {
    const auto x = medley(48000);
    const Run on = play("", x);
    CHECK(std::memcmp(on.l.data(), x.data(), x.size() * 4) == 0, "Thru changes the audio");
    const Run off = play("thr=0", x);
    float peak = 0;
    for (float f : off.l) peak = std::max(peak, std::abs(f));
    CHECK(peak < 1e-6f, "Thru off still passes audio (%g)", peak);
  }
  // master off: bit-transparent and no MIDI
  {
    auto shell = std::make_unique<pp::Shell<VoiceMidi>>();
    shell->setOn(false);
    shell->prepare(48000);
    auto x = medley(48000);
    const auto x0 = x;
    float* io[2] = {x.data(), x.data()};
    shell->process(io, 1, nullptr, 0, static_cast<int>(x.size()), pp::HostInfo{});
    pp::MidiEvent buf[16];
    CHECK(std::memcmp(x.data(), x0.data(), x.size() * 4) == 0, "off is not bit-transparent");
    CHECK(shell->dsp().takeMidi(buf, 16) == 0, "off still sends MIDI");
  }
  // silence: no MIDI at all
  {
    const Run run = play("", std::vector<float>(48000, 0.0f));
    CHECK(run.events.empty(), "silence sends %d MIDI events", static_cast<int>(run.events.size()));
  }
  CHECK(std::make_unique<pp::Shell<VoiceMidi>>()->latency() == 0, "reports latency");
  std::printf("ok    common: %d presets checked\n", info.numPresets);
}

// ---- the laws of this plugin ----------------------------------------------------------------

static void scales() {
  CHECK(VoiceMidi::snapToScale(60.4, 0, VoiceMidi::Chromatic) == 60, "chromatic 60.4");
  CHECK(VoiceMidi::snapToScale(60.6, 0, VoiceMidi::Chromatic) == 61, "chromatic 60.6");
  CHECK(VoiceMidi::snapToScale(61.4, 0, VoiceMidi::Major) == 62, "C major 61.4 -> D");
  CHECK(VoiceMidi::snapToScale(61.0, 0, VoiceMidi::Major) == 60, "C major tie goes down");
  CHECK(VoiceMidi::snapToScale(64.3, 9, VoiceMidi::MinorPent) == 64, "A minor pentatonic keeps E");
  CHECK(VoiceMidi::snapToScale(65.6, 9, VoiceMidi::MinorPent) == 67, "A minor pentatonic 65.6 -> G");
  CHECK(VoiceMidi::snapToScale(70.0, 2, VoiceMidi::Minor) == 70, "D minor keeps B flat");
  for (int s = 0; s < VoiceMidi::kScales; ++s)
    for (int key = 0; key < 12; ++key)
      for (double m = 30; m < 90; m += 0.37) {
        const int n = VoiceMidi::snapToScale(m, key, s);
        CHECK(VoiceMidi::scaleMask(s) & (1 << (((n - key) % 12 + 12) % 12)), "snap left the scale");
        CHECK(std::abs(n - m) <= 2.0, "snap went too far");
      }
  std::printf("ok    scales\n");
}

static void pitch() {
  for (double sr : {22050.0, 44100.0, 48000.0, 96000.0, 192000.0}) {
    for (double f0 : {82.41, 110.0, 220.0, 440.0, 659.26}) {  // E2 A2 A3 A4 E5
      for (Vowel v : {Ah, Ee, Oo, Hum}) {
        std::vector<float> x(static_cast<size_t>(sr * 1.2));
        sing(x, sr, 0.1, 0.8, v, [f0](double) { return f0; });
        const Run run = play("", x, sr);
        const auto ons = noteOns(run, sr);
        const int want = static_cast<int>(std::lround(69 + 12 * std::log2(f0 / 440.0)));
        CHECK(ons.size() == 1 && ons[0].note == want, "%.0f Hz, %.2f Hz vowel %d: %d notes, first %d (want %d)", sr, f0, v, static_cast<int>(ons.size()),
              ons.empty() ? -1 : ons[0].note, want);
        if (!ons.empty()) CHECK(ons[0].t > 0.1 && ons[0].t < 0.2, "%.0f Hz, %.2f Hz: note starts late (%.3f s)", sr, f0, ons[0].t);
        CHECK(balanced(run), "held note at %.0f Hz", sr);
      }
    }
  }
  // octave, key and channel
  {
    std::vector<float> x(48000);
    sing(x, 48000, 0.1, 0.6, Ah, [](double) { return 275.0; });  // a flat C#4
    auto ons = noteOns(play("oct=-2&scl=1&chn=3", x), 48000);
    CHECK(ons.size() == 1 && ons[0].note == 60 - 24 && ons[0].chan == 2, "octave / C major / channel 3: got %d on %d", ons.empty() ? -1 : ons[0].note, ons.empty() ? -1 : ons[0].chan);
    ons = noteOns(play("key=2&scl=1", x), 48000);  // D major has C#
    CHECK(ons.size() == 1 && ons[0].note == 61, "D major keeps C#");
  }
  // vibrato of +-0.3 semitones holds one note
  {
    std::vector<float> x(96000);
    sing(x, 48000, 0.1, 1.6, Ah, [](double t) { return 220.0 * std::pow(2.0, 0.3 / 12.0 * std::sin(2 * pp::kPi * 5.5 * t)); });
    const auto ons = noteOns(play("", x), 48000);
    CHECK(ons.size() == 1, "vibrato chatters: %d notes", static_cast<int>(ons.size()));
  }
  // a slow glide up a fifth climbs one note at a time
  {
    std::vector<float> x(48000 * 3);
    sing(x, 48000, 0.1, 2.6, Ah, [](double t) { return 220.0 * std::pow(1.5, std::min(1.0, t / 2.4)); });
    const auto ons = noteOns(play("", x), 48000);
    bool up = ons.size() >= 7 && ons.size() <= 9;
    for (size_t i = 1; i < ons.size(); ++i) up = up && ons[i].note == ons[i - 1].note + 1;
    CHECK(up, "glide: %d notes, not one step at a time", static_cast<int>(ons.size()));
    const auto maj = noteOns(play("scl=1&key=9", x), 48000);  // A major: A B C# D E
    CHECK(maj.size() == 5, "glide in A major: %d notes", static_cast<int>(maj.size()));
  }
  // two sung syllables on one pitch give two notes; Retrigger off gives one if they run together
  {
    std::vector<float> x(48000 * 2);
    sing(x, 48000, 0.10, 0.45, Ah, [](double) { return 196.0; });
    sing(x, 48000, 0.60, 0.45, Ah, [](double) { return 196.0; });
    CHECK(noteOns(play("", x), 48000).size() == 2, "two syllables");
  }
  // velocity follows the voice
  {
    std::vector<float> soft(48000), loud(48000);
    sing(soft, 48000, 0.1, 0.6, Ah, [](double) { return 220.0; }, 0.03);
    sing(loud, 48000, 0.1, 0.6, Ah, [](double) { return 220.0; }, 0.5);
    const auto s = noteOns(play("", soft), 48000), l = noteOns(play("", loud), 48000);
    CHECK(s.size() == 1 && l.size() == 1 && l[0].vel > s[0].vel + 20, "velocity: soft %d loud %d", s.empty() ? -1 : s[0].vel, l.empty() ? -1 : l[0].vel);
    const auto f = noteOns(play("vel=1&vfx=77", soft), 48000);
    CHECK(f.size() == 1 && f[0].vel == 77, "fixed velocity");
    const auto quiet = noteOns(play("sns=-20", soft), 48000);
    CHECK(quiet.empty(), "below the sensitivity still plays");
  }
  // pitch bend follows the voice off the snapped note
  {
    std::vector<float> x(48000);
    const double f0 = 440.0 * std::pow(2.0, (57.4 - 69.0) / 12.0);
    sing(x, 48000, 0.1, 0.6, Ah, [f0](double) { return f0; });
    const Run run = play("bnd=1&brg=2", x);
    int last = -1, sent = 0;
    for (const auto& e : run.events)
      if ((e.b[0] & 0xF0) == 0xE0) {
        ++sent;
        if (e.frame < 0.6 * 48000) last = e.b[1] | (e.b[2] << 7);
      }
    const int want = 8192 + static_cast<int>(0.4 / 2.0 * 8191);
    CHECK(sent > 0 && std::abs(last - want) < 300, "bend: %d sent, held at %d (want about %d)", sent, last, want);
    int end = -1;
    for (const auto& e : run.events)
      if ((e.b[0] & 0xF0) == 0xE0) end = e.b[1] | (e.b[2] << 7);
    CHECK(end == 8192, "bend not centred after the note (%d)", end);
    CHECK(count(play("", x), 0xE0) == 0, "bend sent with Bend off");
  }
  std::printf("ok    pitch\n");
}

static std::vector<float> drumLoop(double sr, Drum d, int hits, double gap = 0.3, double amp = 0.6) {
  std::vector<float> x(static_cast<size_t>(sr * (0.2 + gap * hits + 0.4)));
  for (int i = 0; i < hits; ++i) hit(x, sr, 0.2 + gap * i, d, amp * (0.8 + 0.05 * i), static_cast<uint32_t>(i + 3));
  return x;
}

static void pads() {
  const char* names[] = {"kick", "snare", "hat", "clap"};
  for (double sr : {44100.0, 48000.0, 96000.0}) {
    for (int d = Kick; d <= Hat; ++d) {
      for (const char* mode : {"pit=0", ""}) {
        const Run run = play(mode, drumLoop(sr, static_cast<Drum>(d), 6), sr);
        const int want = VoiceMidi::info().params[VoiceMidi::PN1 + d].def;
        const int got = count(run, 0x90, want);
        const auto ons = noteOns(run, sr);
        CHECK(got == 6 && ons.size() == 6, "%.0f Hz %s [%s]: %d of 6 on its pad, %d note-ons in all", sr, names[d], mode, got, static_cast<int>(ons.size()));
        for (const auto& o : ons) CHECK(o.chan == 9, "pads should be on channel 10");
        CHECK(balanced(run), "pad notes left hanging");
        const auto& h = run.shell->dsp().lastHit();
        if (sr == 48000 && *mode == 0)
          std::printf("      %-5s features %.2f %.2f %.2f %.2f %.2f\n", names[d], h.f[0], h.f[1], h.f[2], h.f[3], h.f[4]);
      }
    }
  }
  // singing does not fire pads, and Pads off fires nothing
  {
    std::vector<float> x(48000 * 3);
    sing(x, 48000, 0.1, 0.5, Ah, [](double) { return 220.0; });
    sing(x, 48000, 0.8, 0.5, Ee, [](double) { return 147.0; });
    sing(x, 48000, 1.5, 0.5, Oo, [](double) { return 330.0; });
    sing(x, 48000, 2.2, 0.5, Hum, [](double) { return 110.0; });
    const Run run = play("", x);
    CHECK(count(run, 0x90) == 4 && noteOns(run, 48000).size() == 4, "singing fires pads: %d note-ons", count(run, 0x90));
    for (const auto& o : noteOns(run, 48000)) CHECK(o.chan == 0, "singing fired a pad (note %d)", o.note);
    CHECK(count(play("drm=0&pit=0", drumLoop(48000, Snare, 4)), 0x90) == 0, "Pads off still fires");
  }
  // a kick on its own does not also play a note
  {
    const Run run = play("", drumLoop(48000, Kick, 4));
    for (const auto& o : noteOns(run, 48000)) CHECK(o.chan == 9, "a kick played note %d", o.note);
  }
  // Learn: five claps teach pad 4; then claps play pad 4 and the hand-back releases the button
  {
    auto x = drumLoop(48000, Clap, 5);
    const auto more = drumLoop(48000, Clap, 4);
    x.insert(x.end(), more.begin(), more.end());
    const Run run = play("ln4=1&pit=0", x, 48000, 256, nullptr, true);
    const auto& dsp = run.shell->dsp();
    CHECK(dsp.padLearned(3) && dsp.learningPad() < 0, "Learn did not finish");
    int during = 0, after = 0;
    for (const auto& o : noteOns(run, 48000)) (o.t < 0.2 + 0.3 * 5 + 0.4 ? during : after) += 1;
    CHECK(during == 0, "Learn played %d notes while listening", during);
    CHECK(count(run, 0x90, 39) == 4 && after == 4, "learned claps: %d on pad 4 of %d", count(run, 0x90, 39), after);
    // the session keeps it
    const std::string saved = dsp.saveExtra();
    const Run again = play("pit=0", more, 48000, 256, saved.c_str());
    CHECK(again.shell->dsp().padLearned(3) && count(again, 0x90, 39) == 4, "learned pad not restored: '%s'", saved.c_str());
    // and Forget brings back the guesses
    const Run forgot = play("pit=0&pclr=1", more, 48000, 256, saved.c_str(), true);
    CHECK(!forgot.shell->dsp().padLearned(3), "Forget left the learned pad");
  }
  std::printf("ok    pads\n");
}

static void dialsTest() {
  const Vowel vs[3] = {Ah, Ee, Oo};
  const char* names[3] = {"ah", "ee", "oo"};
  for (double f0 : {110.0, 165.0, 220.0}) {
    for (int v = 0; v < 3; ++v) {
      std::vector<float> x(48000);
      sing(x, 48000, 0.1, 0.8, vs[v], [f0](double) { return f0; });
      const Run run = play("pit=0&drm=0&dsm=20", x);
      // the CC values in the middle of the note
      int val[3] = {0, 0, 0};
      for (const auto& e : run.events)
        if ((e.b[0] & 0xF0) == 0xB0 && e.frame < 0.75 * 48000)
          for (int k = 0; k < 3; ++k)
            if (e.b[1] == 20 + k) val[k] = e.b[2];
      const bool best = val[v] > 60 && val[v] > val[(v + 1) % 3] + 20 && val[v] > val[(v + 2) % 3] + 20;
      CHECK(best, "%.0f Hz '%s': ah %d ee %d oo %d", f0, names[v], val[0], val[1], val[2]);
    }
  }
  // the level dial rises with the voice and returns to zero after it
  {
    std::vector<float> x(48000 * 2);
    sing(x, 48000, 0.1, 0.8, Ah, [](double) { return 220.0; }, 0.4);
    const Run run = play("", x);
    int top = 0, last = -1;
    for (const auto& e : run.events)
      if ((e.b[0] & 0xF0) == 0xB0 && e.b[1] == 11) top = std::max(top, static_cast<int>(e.b[2])), last = e.b[2];
    CHECK(top > 90 && last == 0, "level CC: top %d, last %d", top, last);
    CHECK(count(play("cce=0&cca=0&cci=0&ccu=0", x), 0xB0) == 0, "CC 0 should mean off");
  }
  std::printf("ok    dials\n");
}

static void notesOff() {
  std::vector<float> x(24000);
  sing(x, 48000, 0.1, 0.5, Ah, [](double) { return 220.0; });
  auto shell = std::make_unique<pp::Shell<VoiceMidi>>();
  double v[96];
  pp::parseSettings(VoiceMidi::info(), "bnd=1", v);
  shell->setParams(v);
  shell->prepare(48000);
  float* io[2] = {x.data(), x.data()};
  shell->process(io, 1, nullptr, 0, 14000, pp::HostInfo{});
  CHECK(shell->dsp().noteOut() == 57, "note not held mid-phrase (%d)", shell->dsp().noteOut());
  shell->dsp().allNotesOff();
  pp::MidiEvent buf[256];
  const int n = shell->dsp().takeMidi(buf, 256);
  bool off = false;
  for (int i = 0; i < n; ++i) off = off || ((buf[i].b[0] & 0xF0) == 0x80 && buf[i].b[1] == 57);
  CHECK(off && shell->dsp().noteOut() < 0, "allNotesOff did not release the note");
  std::printf("ok    all notes off\n");
}

int main() {
  scales();
  pitch();
  pads();
  dialsTest();
  notesOff();
  common();
  if (failures) {
    std::printf("%d failure(s)\n", failures);
    return 1;
  }
  std::printf("all voice tests passed\n");
  return 0;
}
