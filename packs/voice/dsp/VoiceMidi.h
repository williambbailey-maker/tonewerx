// VoiceMidi: sing, hum or beatbox into it and it plays MIDI.
//   - Pitch: a YIN pitch tracker on a ~12 kHz copy of the input. The sung pitch snaps to a key and
//     scale, with hysteresis and a hold time so a wobbly voice does not chatter between notes. The
//     octave knob moves the result. Optional pitch bend follows the voice between the snapped notes.
//   - Pads: an onset detector catches percussive sounds. 20 ms after each onset five features
//     (low / mid / high band shares, zero-crossing rate, periodicity) pick the nearest of four pads,
//     each a drum note. The pads start as kick, snare and hi-hat guesses; Learn replaces a pad with
//     the average of the next five hits you make.
//   - Dials: the voice's level and how close it is to "ah", "ee" and "oo" (formants from LPC) are
//     sent as four MIDI CCs.
// Audio passes through unchanged (or muted with Thru off). MIDI events carry their sample position,
// so any block size gives identical MIDI. The JUCE shell sends them to the host and to a virtual port.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <string>

#include "Core.h"

namespace pp {

class VoiceMidi {
 public:
  enum {
    SNS, OCT, KEY, SCL, PIT, BND, DRM, THR, LN1, LN2, LN3, LN4,  // front panel
    STB, HYS, RLS, RTG, VEL, VFX, BRG, BSM, CHN,                  // pitch
    PN1, PN2, PN3, PN4, PSN, PMT, PCH, PCLR,                      // pads
    CCE, CCA, CCI, CCU, DSM,                                      // dials
    PRT,                                                          // output (read by the JUCE shell)
    kNum
  };
  enum Scale { Chromatic, Major, Minor, MajorPent, MinorPent, Blues, Dorian, Mixolydian, HarmonicMinor, kScales };
  static constexpr int kPads = 4, kFeatures = 5, kLearnHits = 5;

  static const PluginInfo& info() {
    static const ParamDef p[] = {
        {"sns", "Sensitivity", "Main", kFloat, -70, -20, -45, 0.5, "dB", nullptr, kPrimary},
        {"oct", "Octave", "Main", kFloat, -3, 3, 0, 1, "", nullptr, kPrimary},
        {"key", "Key", "Main", kChoice, 0, 11, 0, 1, "", "C|C#|D|D#|E|F|F#|G|G#|A|A#|B", 0},
        {"scl", "Scale", "Main", kChoice, 0, kScales - 1, Chromatic, 1, "",
         "Chromatic|Major|Minor|Major Pentatonic|Minor Pentatonic|Blues|Dorian|Mixolydian|Harmonic Minor", 0},
        {"pit", "Notes", "Main", kBool, 0, 1, 1, 1, "", nullptr, 0},
        {"bnd", "Bend", "Main", kBool, 0, 1, 0, 1, "", nullptr, 0},
        {"drm", "Pads", "Main", kBool, 0, 1, 1, 1, "", nullptr, 0},
        {"thr", "Thru", "Main", kBool, 0, 1, 1, 1, "", nullptr, kTopology},
        {"ln1", "Learn Pad 1", "Main", kBool, 0, 1, 0, 1, "", nullptr, kMomentary},
        {"ln2", "Learn Pad 2", "Main", kBool, 0, 1, 0, 1, "", nullptr, kMomentary},
        {"ln3", "Learn Pad 3", "Main", kBool, 0, 1, 0, 1, "", nullptr, kMomentary},
        {"ln4", "Learn Pad 4", "Main", kBool, 0, 1, 0, 1, "", nullptr, kMomentary},

        {"stb", "Settle Time", "Pitch", kFloat, 0, 150, 30, 1, "ms", nullptr, 0},
        {"hys", "Stickiness", "Pitch", kFloat, 0, 0.5, 0.2, 0.01, "st", nullptr, 0},
        {"rls", "Release", "Pitch", kFloat, 10, 400, 60, 1, "ms", nullptr, 0},
        {"rtg", "Retrigger", "Pitch", kBool, 0, 1, 1, 1, "", nullptr, 0},
        {"vel", "Velocity", "Pitch", kChoice, 0, 1, 0, 1, "", "Voice|Fixed", 0},
        {"vfx", "Fixed Velocity", "Pitch", kFloat, 1, 127, 100, 1, "", nullptr, 0},
        {"brg", "Bend Range", "Pitch", kFloat, 1, 24, 2, 1, "st", nullptr, 0},
        {"bsm", "Bend Smoothing", "Pitch", kFloat, 0, 100, 10, 1, "ms", nullptr, 0},
        {"chn", "Note Channel", "Pitch", kFloat, 1, 16, 1, 1, "", nullptr, 0},

        {"pn1", "Pad 1 Note", "Pads", kFloat, 0, 127, 36, 1, "", nullptr, 0},
        {"pn2", "Pad 2 Note", "Pads", kFloat, 0, 127, 38, 1, "", nullptr, 0},
        {"pn3", "Pad 3 Note", "Pads", kFloat, 0, 127, 42, 1, "", nullptr, 0},
        {"pn4", "Pad 4 Note", "Pads", kFloat, 0, 127, 39, 1, "", nullptr, 0},
        {"psn", "Pad Threshold", "Pads", kFloat, 3, 24, 9, 0.5, "dB", nullptr, 0},
        {"pmt", "Pad Match", "Pads", kFloat, 0.2, 2, 0.8, 0.01, "", nullptr, 0},
        {"pch", "Pad Channel", "Pads", kFloat, 1, 16, 10, 1, "", nullptr, 0},
        {"pclr", "Forget Learned Pads", "Pads", kBool, 0, 1, 0, 1, "", nullptr, kMomentary},

        {"cce", "Level CC", "Dials", kFloat, 0, 119, 11, 1, "", nullptr, 0},
        {"cca", "Ah CC", "Dials", kFloat, 0, 119, 20, 1, "", nullptr, 0},
        {"cci", "Ee CC", "Dials", kFloat, 0, 119, 21, 1, "", nullptr, 0},
        {"ccu", "Oo CC", "Dials", kFloat, 0, 119, 22, 1, "", nullptr, 0},
        {"dsm", "Dial Smoothing", "Dials", kFloat, 5, 500, 60, 1, "ms", nullptr, 0},

        {"prt", "Virtual Port", "Output", kBool, 0, 1, 1, 1, "", nullptr, 0},
    };
    static const Preset presets[] = {
        {"Default", ""},
        {"Hum a Bass Line", "oct=-1&scl=2&drm=0&stb=40"},
        {"Lead With Bend", "bnd=1&drm=0&brg=2&stb=20"},
        {"Pentatonic Safe", "scl=4&drm=0&hys=0.3"},
        {"Beatbox Only", "pit=0&drm=1"},
        {"Beatbox and Bass", "oct=-1&scl=2&pmt=0.6"},
        {"Vowel Filter", "pit=0&drm=0&dsm=40"},
        {"Silent Thru", "thr=0"},
    };
    static const PluginInfo i = {"Voice to MIDI", p, kNum, presets, static_cast<int>(sizeof presets / sizeof presets[0]), false, nullptr, 0};
    return i;
  }

  static const char* scaleName(int s) {
    static const char* n[kScales] = {"CHROMATIC", "MAJOR", "MINOR", "MAJ PENTA", "MIN PENTA", "BLUES", "DORIAN", "MIXOLYDIAN", "HARM MINOR"};
    return n[static_cast<int>(clampd(s, 0, kScales - 1))];
  }

  /** Pitch classes in each scale, bit n = n semitones above the key. */
  static int scaleMask(int s) {
    static const int m[kScales] = {
        0xFFF,
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),
        (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),
        (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),
    };
    return m[static_cast<int>(clampd(s, 0, kScales - 1))];
  }

  /** The note in the key and scale nearest to a fractional MIDI pitch (ties go down). */
  static int snapToScale(double midi, int key, int scale) {
    const int mask = scaleMask(scale);
    const int base = static_cast<int>(std::floor(midi));
    int best = base;
    double bestD = 1e9;
    for (int n = base - 4; n <= base + 5; ++n) {
      const int pc = ((n - key) % 12 + 12) % 12;
      if (!(mask & (1 << pc))) continue;
      const double d = std::abs(n - midi);
      if (d < bestD - 1e-9) bestD = d, best = n;
    }
    return best;
  }

  /** The guesses the pads start with: kick, snare, closed hi-hat, and an unused fourth.
      Features: low, mid and high band shares (dB / 20), zero crossings per second below 6 kHz / 6000,
      periodicity. Measured on synthesised beatbox sounds (tests/unit.cpp). */
  static void defaultTemplate(int pad, float* f, bool* active) {
    static const float t[kPads][kFeatures] = {
        {-0.12f, -0.70f, -1.10f, 0.08f, 0.90f},  // kick: mostly below 150 Hz, a click on top
        {-0.55f, -0.50f, -0.15f, 0.80f, 0.70f},  // snare: broad and noisy
        {-2.90f, -1.60f, -0.02f, 2.80f, 0.25f},  // hi-hat: all top, very noisy
        {0, 0, 0, 0, 0},
    };
    for (int k = 0; k < kFeatures; ++k) f[k] = t[pad][k];
    *active = pad < 3;
  }

  VoiceMidi() { forgetPads(); }

  void prepare(double sampleRate) {
    sr_ = sampleRate;
    dec_ = std::max(1, static_cast<int>(std::floor(sr_ / 11000.0)));
    er_ = sr_ / dec_;
    aa_.design(8, 0.40 * er_, false, sr_);
    win_ = static_cast<int>(std::lround(0.025 * er_));
    maxLag_ = std::min(kMaxLag - 1, static_cast<int>(er_ / 55.0));
    minLag_ = std::max(2, static_cast<int>(er_ / 1100.0));
    hop_ = std::max(8, static_cast<int>(std::lround(0.004 * er_)));
    hopMs_ = 1000.0 * hop_ / er_;

    hp_ = highpass2(60.0, 0.707, sr_);
    bLow_ = lowpass2(150.0, 0.707, sr_);
    bMidH_ = highpass2(300.0, 0.707, sr_);
    bMidL_ = lowpass2(std::min(2500.0, 0.45 * sr_), 0.707, sr_);
    bHigh_ = highpass2(std::min(5000.0, 0.40 * sr_), 0.707, sr_);
    zcLp_ = lowpass2(std::min(6000.0, 0.45 * sr_), 0.707, sr_);  // zero crossings counted below 6 kHz, so the rate does not depend on the sample rate
    levelA_ = 1.0 - std::exp(-1.0 / (0.010 * sr_));
    fastAtt_ = 1.0 - std::exp(-1.0 / (0.0003 * sr_));
    fastRel_ = 1.0 - std::exp(-1.0 / (0.020 * sr_));
    slowA_ = 1.0 - std::exp(-1.0 / (0.060 * sr_));
    capLen_ = static_cast<int>(std::lround(0.020 * sr_));
    refractory_ = static_cast<int>(std::lround(0.070 * sr_));
    padLen_ = static_cast<int>(std::lround(0.050 * sr_));
  }

  void reset() {
    allNotesOff();
    hpS_.reset();
    lowS_.reset();
    midHS_.reset();
    midLS_.reset();
    highS_.reset();
    zcS_.reset();
    aa_.reset();
    std::fill(std::begin(ring_), std::end(ring_), 0.0f);
    written_ = 0;
    decPhase_ = 0;
    hopPhase_ = 0;
    ms_ = 0;
    fast_ = slow_ = 0;
    sinceOnset_ = refractory_;
    capturing_ = false;
    for (auto& c : padOff_) c = 0;
    note_ = sung_ = -1;
    candidate_ = -1;
    candHops_ = 0;
    unvoicedMs_ = 1e9;
    gateOpen_ = false;
    numRaw_ = 0;
    suppressMs_ = 0;
    dipped_ = false;
    sinceNoteMs_ = 0;
    bend_ = 0;
    bendSent_ = 8192;
    for (int d = 0; d < 4; ++d) dial_[d] = 0, dialSent_[d] = 0;
    pitchHz_.store(0.0f, std::memory_order_relaxed);
    noteOut_.store(-1, std::memory_order_relaxed);
  }

  void setParams(const double* v) { std::memcpy(v_, v, sizeof v_); }
  void topologyChanged() {}
  int latency() const { return 0; }
  float meter() const { return 0; }

  void process(double* l, double* r, const double*, const double*, int n, const HostInfo&) {
    syncTemplates();
    learnControl();
    const double thru = v_[THR] > 0.5 ? 1.0 : 0.0;
    for (int i = 0; i < n; ++i) {
      sample(0.5 * (l[i] + r[i]));
      l[i] *= thru;
      r[i] *= thru;
      ++frames_;
    }
  }

  // ---- MIDI out

  /** Running sample count; event frames are on this clock. */
  int64_t frames() const { return frames_; }

  /** Moves the waiting events into out (oldest first) and returns how many. */
  int takeMidi(MidiEvent* out, int max) {
    const int n = std::min(max, numEvents_);
    std::copy(events_, events_ + n, out);
    std::copy(events_ + n, events_ + numEvents_, events_);
    numEvents_ -= n;
    return n;
  }

  /** Releases every note this plugin is holding, now. Safe to call while not processing. */
  void allNotesOff() {
    if (note_ >= 0) {
      emit(0x80 | noteChan_, note_, 0);
      note_ = -1;
    }
    if (bendSent_ != 8192) {
      emit(0xE0 | noteChan_, 0, 64);
      bendSent_ = 8192;
    }
    for (int p = 0; p < kPads; ++p)
      if (padOff_[p] > 0) {
        emit(0x80 | padChan_[p], padNote_[p], 0);
        padOff_[p] = 0;
      }
    noteOut_.store(-1, std::memory_order_relaxed);
  }

  // ---- for the window (message thread)

  int noteOut() const { return noteOut_.load(std::memory_order_relaxed); }
  float pitchHz() const { return pitchHz_.load(std::memory_order_relaxed); }
  float levelDb() const { return levelDbOut_.load(std::memory_order_relaxed); }
  float dial(int d) const { return dialOut_[d].load(std::memory_order_relaxed); }
  /** Bumps each time pad p fires. */
  int padHits(int p) const { return padHits_[p].load(std::memory_order_relaxed); }
  bool padActive(int p) const { return tplActive_[p].load(std::memory_order_relaxed); }
  bool padLearned(int p) const { return tplLearned_[p].load(std::memory_order_relaxed); }
  /** Pad being learned (0-3) or -1, and how many hits it has so far. */
  int learningPad() const { return learnPadOut_.load(std::memory_order_relaxed); }
  int learnHits() const { return learnHitsOut_.load(std::memory_order_relaxed); }

  /** Learn and Forget hand their buttons back to the host here (message thread). */
  bool takeParamWrites(double* values, bool* mask) {
    bool any = false;
    if (handBack_.exchange(false, std::memory_order_acq_rel)) {
      for (int k = LN1; k <= LN4; ++k) values[k] = 0, mask[k] = true;
      any = true;
    }
    if (clearBack_.exchange(false, std::memory_order_acq_rel)) {
      values[PCLR] = 0, mask[PCLR] = true;
      any = true;
    }
    return any;
  }

  /** The learned pads, for the session (message thread). */
  std::string saveExtra() const {
    std::string s;
    char buf[64];
    for (int p = 0; p < kPads; ++p) {
      if (!tplLearned_[p].load()) continue;
      std::snprintf(buf, sizeof buf, "%sp%d", s.empty() ? "" : ";", p);
      s += buf;
      for (int k = 0; k < kFeatures; ++k) {
        std::snprintf(buf, sizeof buf, ",%.5g", static_cast<double>(tpl_[p][k].load()));
        s += buf;
      }
    }
    return s;
  }

  void loadExtra(const char* s) {
    forgetPads();
    const char* p = s;
    while (p && *p) {
      while (*p == ';' || *p == ' ') ++p;
      if (*p != 'p') break;
      char* end = nullptr;
      const long pad = std::strtol(p + 1, &end, 10);
      p = end;
      float f[kFeatures];
      int got = 0;
      while (got < kFeatures && p && *p == ',') {
        f[got++] = static_cast<float>(std::strtod(p + 1, &end));
        p = end;
      }
      if (pad >= 0 && pad < kPads && got == kFeatures) {
        for (int k = 0; k < kFeatures; ++k) tpl_[pad][k].store(f[k]);
        tplActive_[pad].store(true);
        tplLearned_[pad].store(true);
      }
      while (p && *p && *p != ';') ++p;
    }
    tplVersion_.fetch_add(1, std::memory_order_acq_rel);
  }

  // ---- analysis pieces, public so the tests can reach them

  struct Pitch {
    double hz = 0, clarity = 0;
  };

  /** YIN on x[0..n): the last `win` samples against earlier ones, lags minLag..maxLag. */
  static Pitch yin(const float* x, int n, int win, int minLag, int maxLag, double rate, double* d) {
    Pitch out;
    if (n < win + maxLag + 1) return out;
    const float* ref = x + n - win;
    d[0] = 0;
    for (int tau = 1; tau <= maxLag; ++tau) {
      const float* o = ref - tau;
      double s = 0;
      for (int j = 0; j < win; ++j) {
        const double e = ref[j] - o[j];
        s += e * e;
      }
      d[tau] = s;
    }
    // cumulative mean normalised difference
    double run = 0;
    for (int tau = 1; tau <= maxLag; ++tau) {
      run += d[tau];
      d[tau] = run > 0 ? d[tau] * tau / run : 1.0;
    }
    int best = -1;
    for (int tau = minLag; tau <= maxLag; ++tau)
      if (d[tau] < 0.15) {
        while (tau + 1 <= maxLag && d[tau + 1] < d[tau]) ++tau;
        best = tau;
        break;
      }
    if (best < 0) {
      double m = 1e9;
      for (int tau = minLag; tau <= maxLag; ++tau)
        if (d[tau] < m) m = d[tau], best = tau;
    }
    double t = best;
    if (best > minLag && best < maxLag) {
      const double a = d[best - 1], b = d[best], c = d[best + 1];
      const double den = a - 2 * b + c;
      if (den > 1e-12) t = best + 0.5 * (a - c) / den;
    }
    out.hz = rate / t;
    out.clarity = clampd(1.0 - d[best], 0.0, 1.0);
    return out;
  }

  struct Formants {
    double f1 = 0, f2 = 0;
  };

  /** First two formants from an order-12 LPC envelope of x[0..n), sampled at rate. */
  static Formants formants(const float* x, int n, double rate) {
    constexpr int kOrder = 12, kPoints = 72;
    Formants out;
    if (n < 64) return out;
    double ac[kOrder + 1] = {};
    // pre-emphasis and a Hann window, then autocorrelation
    double w[1024];
    n = std::min(n, 1024);
    for (int i = 0; i < n; ++i) {
      const double pre = x[i] - (i > 0 ? 0.9 * x[i - 1] : 0.0);
      w[i] = pre * (0.5 - 0.5 * std::cos(2 * kPi * (i + 0.5) / n));
    }
    for (int k = 0; k <= kOrder; ++k) {
      double s = 0;
      for (int i = k; i < n; ++i) s += w[i] * w[i - k];
      ac[k] = s;
    }
    if (ac[0] <= 1e-12) return out;
    ac[0] *= 1.0001;  // a little white noise keeps it stable
    // Levinson-Durbin
    double a[kOrder + 1] = {1}, tmp[kOrder + 1];
    double err = ac[0];
    for (int i = 1; i <= kOrder; ++i) {
      double acc = ac[i];
      for (int j = 1; j < i; ++j) acc += a[j] * ac[i - j];
      const double k = -acc / err;
      std::copy(a, a + kOrder + 1, tmp);
      for (int j = 1; j < i; ++j) a[j] = tmp[j] + k * tmp[i - j];
      a[i] = k;
      err *= (1 - k * k);
      if (err <= 0) return out;
    }
    double f[kPoints], m[kPoints];
    for (int p = 0; p < kPoints; ++p) {
      f[p] = 200.0 * std::pow(3200.0 / 200.0, p / (kPoints - 1.0));
      const double wv = 2 * kPi * std::min(f[p], 0.48 * rate) / rate;
      double re = 0, im = 0;
      for (int j = 0; j <= kOrder; ++j) {
        re += a[j] * std::cos(wv * j);
        im -= a[j] * std::sin(wv * j);
      }
      m[p] = -10.0 * std::log10(re * re + im * im + 1e-20);
    }
    auto bestPeak = [&](double lo, double hi) {
      int b = -1;
      for (int p = 1; p < kPoints - 1; ++p)
        if (f[p] >= lo && f[p] <= hi && m[p] >= m[p - 1] && m[p] >= m[p + 1] && (b < 0 || m[p] > m[b])) b = p;
      return b;
    };
    const int p1 = bestPeak(200.0, 1000.0);
    if (p1 < 0) return out;
    out.f1 = f[p1];
    const int p2 = bestPeak(std::max(out.f1 * 1.35, 650.0), 3000.0);
    out.f2 = p2 >= 0 ? f[p2] : 0.0;
    return out;
  }

  /** How close formants are to "ah", "ee" and "oo", each 0..1. */
  static void vowelScores(const Formants& fm, double* s) {
    s[0] = s[1] = s[2] = 0;
    if (fm.f1 <= 0 || fm.f2 <= 0) return;
    static const double ref[3][2] = {{750, 1200}, {290, 2250}, {320, 850}};
    const double l1 = std::log2(fm.f1), l2 = std::log2(fm.f2);
    for (int v = 0; v < 3; ++v) {
      const double d1 = (l1 - std::log2(ref[v][0])) / 0.45, d2 = (l2 - std::log2(ref[v][1])) / 0.40;
      s[v] = std::exp(-0.5 * (d1 * d1 + d2 * d2));
    }
  }

  struct Hit {
    float f[kFeatures] = {};
    double peakDb = -120;
  };

  /** The last measured hit (tests read it). */
  const Hit& lastHit() const { return lastHit_; }
  /** Pad the last hit chose, -1 for none. */
  int lastPad() const { return lastPad_; }

 private:
  static constexpr double kSuppressMs = 400.0;
  static constexpr int kRing = 4096, kRingMask = kRing - 1, kMaxLag = 512, kMaxEvents = 1024;

  void emit(int status, int d1, int d2) {
    if (numEvents_ >= kMaxEvents) return;
    MidiEvent& e = events_[numEvents_++];
    e.frame = frames_;
    e.b[0] = static_cast<uint8_t>(status);
    e.b[1] = static_cast<uint8_t>(clampd(d1, 0, 127));
    e.b[2] = static_cast<uint8_t>(clampd(d2, 0, 127));
  }

  int chan(int idx) const { return static_cast<int>(clampd(v_[idx], 1, 16)) - 1; }

  // ---- per sample

  void sample(double xin) {
    const double x = hpS_.tick(hp_, xin);
    ms_ += levelA_ * (x * x - ms_);
    const double ax = std::abs(x);
    fast_ += (ax > fast_ ? fastAtt_ : fastRel_) * (ax - fast_);
    slow_ += slowA_ * (fast_ - slow_);
    if (sinceOnset_ < refractory_) ++sinceOnset_;

    // onsets: the fast envelope jumps well above the slow one
    const double gateLin = dbToLin(v_[SNS] + 3.0);
    if (!capturing_ && sinceOnset_ >= refractory_ && fast_ > gateLin && fast_ > slow_ * dbToLin(v_[PSN])) {
      sinceOnset_ = 0;
      capturing_ = true;
      capN_ = 0;
      eLow_ = eMid_ = eHigh_ = eAll_ = 0;
      zc_ = 0;
      peak_ = 0;
      lastSign_ = zcS_.z1 >= 0;
    }
    if (capturing_) {
      const double lo = lowS_.tick(bLow_, x);
      const double mid = midLS_.tick(bMidL_, midHS_.tick(bMidH_, x));
      const double hi = highS_.tick(bHigh_, x);
      eLow_ += lo * lo;
      eMid_ += mid * mid;
      eHigh_ += hi * hi;
      eAll_ += x * x;
      const bool sgn = zcS_.tick(zcLp_, x) >= 0;
      if (sgn != lastSign_) ++zc_;
      lastSign_ = sgn;
      peak_ = std::max(peak_, ax);
      if (++capN_ >= capLen_) {
        capturing_ = false;
        finishHit();
      }
    } else {
      // keep the band filters warm so a capture starts from settled state
      lowS_.tick(bLow_, x);
      midLS_.tick(bMidL_, midHS_.tick(bMidH_, x));
      highS_.tick(bHigh_, x);
      zcS_.tick(zcLp_, x);
    }

    for (int p = 0; p < kPads; ++p)
      if (padOff_[p] > 0 && --padOff_[p] == 0) emit(0x80 | padChan_[p], padNote_[p], 0);

    // the decimated copy for pitch and formants
    const double y = aa_.tick(0, x);
    if (++decPhase_ >= dec_) {
      decPhase_ = 0;
      ring_[written_ & kRingMask] = static_cast<float>(y);
      ++written_;
      if (++hopPhase_ >= hop_) {
        hopPhase_ = 0;
        analyse();
      }
    }
  }

  // ---- pads

  void finishHit() {
    Hit h;
    const double all = std::max(eAll_, 1e-20);
    auto share = [&](double e) { return static_cast<float>(clampd(10.0 * std::log10(std::max(e, 1e-20) / all) / 20.0, -3.0, 0.0)); };
    h.f[0] = share(eLow_);
    h.f[1] = share(eMid_);
    h.f[2] = share(eHigh_);
    h.f[3] = static_cast<float>(clampd(zc_ * sr_ / capLen_ / 6000.0, 0.0, 3.0));
    h.f[4] = static_cast<float>(captureClarity());
    h.peakDb = linToDb(peak_);
    lastHit_ = h;
    lastPad_ = -1;

    if (learnPad_ >= 0) {  // learning: the hit is a lesson, not a performance
      for (int k = 0; k < kFeatures; ++k) learnSum_[k] += h.f[k];
      ++learnHits_;
      learnHitsOut_.store(learnHits_, std::memory_order_relaxed);
      if (learnHits_ >= kLearnHits) finishLearn();
      return;
    }
    const bool notesOn = v_[PIT] > 0.5;
    if (v_[DRM] < 0.5) return;
    // while a note is sounding, a new attack is a syllable, not a drum
    if (notesOn && note_ >= 0 && unvoicedMs_ < 50.0) return;

    int best = -1;
    double bestD = 1e9;
    for (int p = 0; p < kPads; ++p) {
      if (!active_[p]) continue;
      double d = 0;
      for (int k = 0; k < kFeatures; ++k) {
        const double e = h.f[k] - tplLocal_[p][k];
        d += e * e;
      }
      d = std::sqrt(d);
      if (d < bestD) bestD = d, best = p;
    }
    if (best < 0) return;
    // with notes on as well, only sounds close to a pad are drums; the rest may be singing
    if (notesOn && bestD > v_[PMT]) return;
    firePad(best, h.peakDb);
    if (notesOn) suppressMs_ = kSuppressMs, padPeakDb_ = h.peakDb;
  }

  /** Periodicity of the capture: the best normalised autocorrelation for 70 Hz to 1 kHz. */
  double captureClarity() const {
    const int n = std::min(static_cast<int>(capLen_ / dec_), 600);
    if (n < 32 || written_ < static_cast<uint64_t>(n)) return 0;
    float x[600];
    for (int i = 0; i < n; ++i) x[i] = ring_[(written_ - n + i) & kRingMask];
    const int lo = std::max(2, static_cast<int>(er_ / 1000.0)), hi = std::min(n / 2, static_cast<int>(er_ / 70.0));
    double best = 0;
    for (int tau = lo; tau <= hi; ++tau) {
      double xy = 0, xx = 0, yy = 0;
      for (int i = 0; i + tau < n; ++i) {
        xy += x[i] * x[i + tau];
        xx += x[i] * x[i];
        yy += x[i + tau] * x[i + tau];
      }
      if (xx > 1e-12 && yy > 1e-12) best = std::max(best, xy / std::sqrt(xx * yy));
    }
    return clampd(best, 0.0, 1.0);
  }

  void firePad(int p, double peakDb) {
    if (padOff_[p] > 0) emit(0x80 | padChan_[p], padNote_[p], 0);
    padNote_[p] = static_cast<int>(clampd(v_[PN1 + p], 0, 127));
    padChan_[p] = chan(PCH);
    emit(0x90 | padChan_[p], padNote_[p], velocityFor(peakDb - 3.0));
    padOff_[p] = padLen_;
    lastPad_ = p;
    padHits_[p].fetch_add(1, std::memory_order_relaxed);
  }

  int velocityFor(double db) const {
    const double gate = v_[SNS];
    const double t = clampd((db - gate) / (-6.0 - gate), 0.0, 1.0);
    return static_cast<int>(std::lround(clampd(1.0 + 126.0 * std::pow(t, 0.8), 1, 127)));
  }

  // ---- pitch, every hop (~4 ms)

  void analyse() {
    const int n = win_ + maxLag_ + 1;
    if (written_ < static_cast<uint64_t>(n)) return;
    float x[kMaxLag + 1024];
    for (int i = 0; i < n; ++i) x[i] = ring_[(written_ - n + i) & kRingMask];
    const double levelDb = 10.0 * std::log10(ms_ + 1e-20);
    levelDbOut_.store(static_cast<float>(levelDb), std::memory_order_relaxed);
    const double gate = v_[SNS];
    if (levelDb > gate)
      gateOpen_ = true;
    else if (levelDb < gate - 4.0)
      gateOpen_ = false;

    Pitch pt;
    if (gateOpen_) pt = yin(x, n, win_, minLag_, maxLag_, er_, yinWork_);
    const bool voiced = gateOpen_ && pt.clarity > 0.80;
    pitchHz_.store(voiced ? static_cast<float>(pt.hz) : 0.0f, std::memory_order_relaxed);

    sinceNoteMs_ += hopMs_;
    if (suppressMs_ > 0) suppressMs_ -= hopMs_;

    double raw = 0;
    if (voiced) {
      unvoicedMs_ = 0;
      // median of the last three estimates throws out single octave slips
      raws_[numRaw_ % 3] = 69.0 + 12.0 * std::log2(pt.hz / 440.0);
      ++numRaw_;
      if (numRaw_ >= 3) {
        double a = raws_[0], b = raws_[1], c = raws_[2];
        raw = std::max(std::min(a, b), std::min(std::max(a, b), c));
      } else {
        raw = raws_[(numRaw_ - 1) % 3];
      }
    } else {
      unvoicedMs_ += hopMs_;
      numRaw_ = 0;
    }

    notes(voiced, raw, levelDb);
    dials(voiced, levelDb, x, n);
  }

  void notes(bool voiced, double raw, double levelDb) {
    const bool on = v_[PIT] > 0.5;
    if (!on) {
      if (note_ >= 0) noteOff();
      candidate_ = -1;
      return;
    }
    if (note_ >= 0 && (unvoicedMs_ >= v_[RLS] || !gateOpen_)) noteOff();
    if (note_ >= 0) {  // a dip of 12 dB below the note's peak marks the gap between two syllables
      notePeakDb_ = std::max(levelDb, notePeakDb_ - 0.02 * hopMs_);
      if (levelDb < notePeakDb_ - 12.0) dipped_ = true;
    }
    if (!voiced) {
      candidate_ = -1;
      candHops_ = 0;
      return;
    }
    const int key = static_cast<int>(v_[KEY]), scale = static_cast<int>(v_[SCL]);
    int c = snapToScale(raw, key, scale);
    if (note_ >= 0 && c != sung_) {
      // stay on the current note until the voice is clearly past the halfway point
      if (std::abs(raw - sung_) <= 0.5 * std::abs(c - sung_) + v_[HYS]) c = sung_;
    }
    if (c == candidate_)
      ++candHops_;
    else
      candidate_ = c, candHops_ = 1;
    const int needHops = std::max(1, static_cast<int>(std::ceil(v_[STB] / hopMs_)));
    const bool stable = candHops_ >= needHops;

    if (note_ < 0) {
      // just after a pad, only a sound that keeps going (not a decaying drum tail) becomes a note
      const bool held = suppressMs_ > 0 && (kSuppressMs - suppressMs_ < 120.0 || levelDb + 3.0 < padPeakDb_ - 9.0);
      if (stable && !held) noteOn(c, raw, levelDb);
    } else if (c != sung_ && stable) {
      noteOff();
      noteOn(c, raw, levelDb);
    } else if (dipped_ && levelDb > notePeakDb_ - 6.0 && v_[RTG] > 0.5 && c == sung_) {
      noteOff();  // a new syllable on the same pitch
      noteOn(c, raw, levelDb);
    }
    if (note_ >= 0) bendTo(raw - sung_, false);
  }

  void noteOn(int sung, double raw, double levelDb) {
    sung_ = sung;
    noteChan_ = chan(CHN);
    note_ = static_cast<int>(clampd(sung + 12.0 * v_[OCT], 0, 127));
    if (v_[BND] > 0.5) bendTo(raw - sung, true);
    const int vel = v_[VEL] > 0.5 ? static_cast<int>(v_[VFX]) : velocityFor(levelDb + 3.0);
    emit(0x90 | noteChan_, note_, vel);
    sinceNoteMs_ = 0;
    notePeakDb_ = levelDb;
    dipped_ = false;
    noteOut_.store(note_, std::memory_order_relaxed);
  }

  void noteOff() {
    if (note_ < 0) return;
    emit(0x80 | noteChan_, note_, 0);
    note_ = -1;
    noteOut_.store(-1, std::memory_order_relaxed);
    if (bendSent_ != 8192) {
      emit(0xE0 | noteChan_, 0, 64);
      bendSent_ = 8192;
    }
    bend_ = 0;
  }

  void bendTo(double semis, bool snap) {
    if (v_[BND] < 0.5) {
      if (bendSent_ != 8192) {
        emit(0xE0 | noteChan_, 0, 64);
        bendSent_ = 8192;
      }
      return;
    }
    const double target = clampd(semis / v_[BRG], -1.0, 1.0);
    const double a = v_[BSM] <= 0 ? 1.0 : 1.0 - std::exp(-hopMs_ / v_[BSM]);
    bend_ = snap ? target : bend_ + a * (target - bend_);
    const int value = static_cast<int>(clampd(8192.0 + std::lround(bend_ * 8191.0), 0, 16383));
    if (std::abs(value - bendSent_) >= 8 || (snap && value != bendSent_)) {
      emit(0xE0 | noteChan_, value & 127, value >> 7);
      bendSent_ = value;
    }
  }

  // ---- dials

  void dials(bool voiced, double levelDb, const float* x, int n) {
    double target[4] = {0, 0, 0, 0};
    if (gateOpen_) target[0] = clampd((levelDb - v_[SNS]) / (-6.0 - v_[SNS]), 0.0, 1.0);
    if (voiced) {
      const int len = std::min(n, static_cast<int>(0.030 * er_));
      vowelScores(formants(x + n - len, len, er_), target + 1);
    }
    const double a = 1.0 - std::exp(-hopMs_ / v_[DSM]);
    for (int d = 0; d < 4; ++d) {
      dial_[d] += a * (target[d] - dial_[d]);
      dialOut_[d].store(static_cast<float>(dial_[d]), std::memory_order_relaxed);
      const int cc = static_cast<int>(v_[CCE + d]);
      if (cc <= 0) continue;
      const int value = static_cast<int>(std::lround(clampd(dial_[d] * 127.0, 0, 127)));
      if (value != dialSent_[d] || (dialCc_[d] >= 0 && cc != dialCc_[d])) {
        emit(0xB0 | chan(CHN), cc, value);
        dialSent_[d] = value;
      }
      dialCc_[d] = cc;
    }
  }

  // ---- learning

  void forgetPads() {
    for (int p = 0; p < kPads; ++p) {
      float f[kFeatures];
      bool active = false;
      defaultTemplate(p, f, &active);
      for (int k = 0; k < kFeatures; ++k) tpl_[p][k].store(f[k]);
      tplActive_[p].store(active);
      tplLearned_[p].store(false);
    }
    tplVersion_.fetch_add(1, std::memory_order_acq_rel);
  }

  void syncTemplates() {
    const int v = tplVersion_.load(std::memory_order_acquire);
    if (v == tplSeen_) return;
    tplSeen_ = v;
    for (int p = 0; p < kPads; ++p) {
      for (int k = 0; k < kFeatures; ++k) tplLocal_[p][k] = tpl_[p][k].load(std::memory_order_relaxed);
      active_[p] = tplActive_[p].load(std::memory_order_relaxed);
    }
  }

  void learnControl() {
    if (v_[PCLR] > 0.5 && !clearing_) {
      clearing_ = true;
      forgetPads();
      syncTemplates();
      clearBack_.store(true, std::memory_order_release);
    } else if (v_[PCLR] < 0.5) {
      clearing_ = false;
    }
    int wanted = -1;
    for (int p = 0; p < kPads; ++p)
      if (v_[LN1 + p] > 0.5) {
        wanted = p;
        break;
      }
    if (learnPad_ < 0) {
      if (wanted >= 0 && !learnDone_) {
        learnPad_ = wanted;
        learnHits_ = 0;
        for (auto& s : learnSum_) s = 0;
        learnPadOut_.store(wanted, std::memory_order_relaxed);
        learnHitsOut_.store(0, std::memory_order_relaxed);
      } else if (wanted < 0) {
        learnDone_ = false;  // the buttons are back off: ready for the next one
      }
    } else if (wanted != learnPad_) {
      if (learnHits_ > 0)
        finishLearn();
      else
        stopLearn();
    }
  }

  void finishLearn() {
    const int p = learnPad_;
    for (int k = 0; k < kFeatures; ++k) tpl_[p][k].store(static_cast<float>(learnSum_[k] / learnHits_));
    tplActive_[p].store(true);
    tplLearned_[p].store(true);
    tplVersion_.fetch_add(1, std::memory_order_acq_rel);
    syncTemplates();
    stopLearn();
  }

  void stopLearn() {
    learnPad_ = -1;
    learnDone_ = true;
    learnPadOut_.store(-1, std::memory_order_relaxed);
    handBack_.store(true, std::memory_order_release);
  }

  // settings
  double v_[kNum] = {};
  double sr_ = 48000, er_ = 12000, hopMs_ = 4;
  int dec_ = 4, win_ = 300, maxLag_ = 218, minLag_ = 10, hop_ = 48;
  int64_t frames_ = 0;

  // conditioning and level
  BiCoef hp_, bLow_, bMidH_, bMidL_, bHigh_, zcLp_;
  BiState hpS_, lowS_, midHS_, midLS_, highS_, zcS_;
  Butter aa_;
  double ms_ = 0, levelA_ = 0.01;

  // onsets and hit capture
  double fast_ = 0, slow_ = 0, fastAtt_ = 0.1, fastRel_ = 0.001, slowA_ = 0.001;
  int sinceOnset_ = 0, refractory_ = 3000, capLen_ = 960, capN_ = 0, padLen_ = 2400;
  bool capturing_ = false, lastSign_ = true;
  double eLow_ = 0, eMid_ = 0, eHigh_ = 0, eAll_ = 0, peak_ = 0;
  int zc_ = 0;
  Hit lastHit_;
  int lastPad_ = -1;
  int padOff_[kPads] = {}, padNote_[kPads] = {36, 38, 42, 39}, padChan_[kPads] = {9, 9, 9, 9};

  // decimated ring for pitch
  float ring_[kRing] = {};
  uint64_t written_ = 0;
  int decPhase_ = 0, hopPhase_ = 0;
  double yinWork_[kMaxLag + 1] = {};

  // notes
  bool gateOpen_ = false, dipped_ = false;
  int note_ = -1, sung_ = -1, noteChan_ = 0, candidate_ = -1, candHops_ = 0, numRaw_ = 0;
  double raws_[3] = {}, unvoicedMs_ = 1e9, suppressMs_ = 0, padPeakDb_ = -120, sinceNoteMs_ = 0, notePeakDb_ = -120;
  double bend_ = 0;
  int bendSent_ = 8192;

  // dials
  double dial_[4] = {};
  int dialSent_[4] = {0, 0, 0, 0}, dialCc_[4] = {-1, -1, -1, -1};

  // pads and learning
  std::atomic<float> tpl_[kPads][kFeatures];
  std::atomic<bool> tplActive_[kPads], tplLearned_[kPads];
  std::atomic<int> tplVersion_{0};
  int tplSeen_ = -1;
  float tplLocal_[kPads][kFeatures] = {};
  bool active_[kPads] = {};
  int learnPad_ = -1, learnHits_ = 0;
  bool learnDone_ = false, clearing_ = false;
  double learnSum_[kFeatures] = {};
  std::atomic<bool> handBack_{false}, clearBack_{false};

  // events
  MidiEvent events_[kMaxEvents];
  int numEvents_ = 0;

  // for the window
  std::atomic<int> noteOut_{-1}, learnPadOut_{-1}, learnHitsOut_{0};
  std::atomic<int> padHits_[kPads] = {};
  std::atomic<float> pitchHz_{0}, levelDbOut_{-120}, dialOut_[4] = {};
};

}  // namespace pp
