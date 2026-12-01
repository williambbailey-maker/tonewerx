// DrumGate: a noise gate for close drum mics that knows what it is gating.
//   - Pick the source (kick, snare, toms, hi-hat, overheads, room): its preset sets threshold, attack,
//     hold, release, range, hysteresis and the key filters to suit.
//   - Learn listens for a few bars, measures how loud the hits are against the bleed between them
//     and how long they ring, then sets threshold, hold and release. The source steers the result.
//   - Everything stays adjustable by hand.
// Zero latency: no lookahead, so the fastest attack opens within a sample of the key crossing.
#pragma once

#include <algorithm>
#include <atomic>

#include "Core.h"

namespace pp {

class DrumGate {
 public:
  enum { SRC, TH, RNG, ATT, HLD, REL, HYS, HPF, LPF, KEY, LSN, LRN, kNum };
  enum Source { Kick, Snare, RackTom, FloorTom, HiHat, Overheads, Room, AnySource, kSources };
  enum LearnState { Idle, Listening, Done, Taken };
  enum LearnResult { NoResult, Success, NoHits, NoContrast };

  static const PluginInfo& info() {
    static const ParamDef p[] = {
        {"src", "Source", "Main", kChoice, 0, kSources - 1, AnySource, 1, "", "Kick|Snare|Rack Tom|Floor Tom|Hi-Hat|Overheads|Room|Any Source", 0},
        {"th", "Threshold", "Main", kFloat, -80, 0, -30, 0.1, "dB", nullptr, kPrimary},
        {"rng", "Range", "Main", kFloat, 0, 80, 40, 0.1, "dB", nullptr, kPrimary},
        {"att", "Attack", "Time", kFloat, 0.01, 50, 0.5, 0, "ms", nullptr, kLog},
        {"hld", "Hold", "Time", kFloat, 1, 1000, 50, 0, "ms", nullptr, kLog},
        {"rel", "Release", "Time", kFloat, 5, 2000, 150, 0, "ms", nullptr, kLog},
        {"hys", "Hysteresis", "Time", kFloat, 0, 20, 4, 0.1, "dB", nullptr, 0},
        {"hpf", "High Pass", "Key", kFloat, 20, 4000, 20, 0, "Hz", nullptr, kLog},
        {"lpf", "Low Pass", "Key", kFloat, 500, 20000, 20000, 0, "Hz", nullptr, kLog},
        {"key", "Source", "Key", kChoice, 0, 1, 0, 1, "", "Internal|External", 0},
        {"lsn", "Listen", "Key", kBool, 0, 1, 0, 1, "", nullptr, kTopology},
        {"lrn", "Learn", "Main", kBool, 0, 1, 0, 1, "", nullptr, kMomentary},
    };
    // One preset per source, in Source order, so the face can load a source by index.
    static const Preset presets[] = {
        {"Kick", "src=0&th=-24&rng=40&att=0.05&hld=60&rel=150&hys=6&hpf=30&lpf=180"},
        {"Snare", "src=1&th=-24&rng=30&att=0.2&hld=40&rel=180&hys=5&hpf=160&lpf=6000"},
        {"Rack Tom", "src=2&th=-30&rng=40&att=0.5&hld=120&rel=400&hys=6&hpf=70&lpf=3500"},
        {"Floor Tom", "src=3&th=-30&rng=40&att=0.8&hld=180&rel=600&hys=6&hpf=50&lpf=2500"},
        {"Hi-Hat", "src=4&th=-30&rng=20&att=0.05&hld=20&rel=80&hys=4&hpf=2500"},
        {"Overheads", "src=5&th=-36&rng=12&att=1&hld=80&rel=500&hys=4&hpf=400"},
        {"Room", "src=6&th=-36&rng=15&att=2&hld=100&rel=700&hys=4&hpf=60&lpf=8000"},
        {"Any Source", ""},
    };
    static const PluginInfo i = {"Drum Gate", p, kNum, presets, static_cast<int>(sizeof presets / sizeof presets[0]), true, "Gate", 80.0};
    return i;
  }

  /** How Learn turns its measurements into settings for each source. */
  struct Steer {
    double bias;      // threshold sits this far from the loudest bleed (0) to the quietest hit (1), in dB
    double holdFrac;  // hold, as a share of the ring time
    double relFrac;   // release, as a share of the ring time
    double minHold, minRel;  // ms
  };
  static const Steer& steer(int source) {
    static const Steer s[kSources] = {
        {0.50, 0.40, 0.80, 20, 40},   // kick: tight, closes before the next beat
        {0.35, 0.35, 0.90, 15, 60},   // snare: sits low, so ghost notes still open it
        {0.50, 0.40, 1.00, 40, 120},  // rack tom: lets the shell ring
        {0.50, 0.40, 1.00, 60, 180},  // floor tom
        {0.40, 0.30, 0.70, 5, 30},    // hi-hat
        {0.40, 0.30, 1.00, 20, 150},  // overheads
        {0.40, 0.30, 1.20, 30, 200},  // room
        {0.45, 0.35, 0.90, 10, 40},   // any source
    };
    return s[static_cast<int>(clampd(source, 0, kSources - 1))];
  }

  void prepare(double sampleRate) {
    sr_ = sampleRate;
    const double cr = sr_ / kControlInterval;
    rangeSm_.setTime(cr, 20.0);
    envDecay_ = std::exp(-1.0 / (0.010 * sr_));
    envHoldN_ = static_cast<int>(0.015 * sr_);  // bridges the gaps between the peaks of a 33 Hz wave
    slowA_ = 1.0 - std::exp(-1.0 / (0.030 * sr_));
    meterDecay_ = std::exp(-1.0 / (0.25 * sr_));
  }

  void reset() {
    hp_.reset();
    lp_.reset();
    hp_.order = lp_.order = 0;
    hpF_ = lpF_ = -1;
    env_ = 0;
    envAge_ = 0;
    open_ = false;
    holdLeft_ = 0;
    gain_ = 0;
    phase_ = 0;
    snap_ = true;
    keyPeak_ = 0;
    meterGr_ = 0;
    keyDbOut_.store(-120.0f);
    gainDbOut_.store(-static_cast<float>(v_[RNG]));
    openOut_.store(false);
    if (learn_.load() == Listening) learn_.store(Idle);  // a learn that was cut off starts again
  }

  void setParams(const double* v) { std::memcpy(v_, v, sizeof v_); }
  void topologyChanged() {}
  int latency() const { return 0; }
  float meter() const { return static_cast<float>(meterGr_); }

  // ---- what the window reads (any thread)
  float keyDb() const { return keyDbOut_.load(std::memory_order_relaxed); }
  float gainDb() const { return gainDbOut_.load(std::memory_order_relaxed); }
  bool isOpen() const { return openOut_.load(std::memory_order_relaxed); }
  bool learning() const { return learn_.load(std::memory_order_relaxed) == Listening; }
  float learnProgress() const { return progress_.load(std::memory_order_relaxed); }
  /** Bumps every time a learn ends; result() says how. */
  int learnCount() const { return learnCount_.load(std::memory_order_acquire); }
  int result() const { return result_.load(std::memory_order_relaxed); }

  /** Learn hands its settings to the host here (message thread). Returns true when it wrote any.
      Learn's own switch is always handed back as off. */
  bool takeParamWrites(double* values, bool* mask) {
    int expected = Done;
    if (!learn_.compare_exchange_strong(expected, Taken, std::memory_order_acq_rel)) return false;
    if (learned_.ok) {
      values[TH] = learned_.th, mask[TH] = true;
      values[HLD] = learned_.hold, mask[HLD] = true;
      values[REL] = learned_.rel, mask[REL] = true;
    }
    values[LRN] = 0, mask[LRN] = true;
    return true;
  }

  struct Learned {
    bool ok = false;
    int why = NoResult;
    double th = 0, hold = 0, rel = 0;
    double floorDb = 0, bleedDb = 0, hitDb = 0, ringMs = 0;
  };
  /** The last learn's numbers (tests read them; valid after learnCount() changes). */
  const Learned& learned() const { return learned_; }

  void process(double* l, double* r, const double* scl, const double* scr, int n, const HostInfo&) {
    int i = 0;
    while (i < n) {
      if (phase_ == 0) control();
      const int m = std::min(n - i, kControlInterval - phase_);
      for (int k = i; k < i + m; ++k) {
        double a = l[k], b = r[k];
        if (external_ && scl) a = scl[k], b = scr[k];
        if (hpOn_) a = hp_.tick(0, a), b = hp_.tick(1, b);
        if (lpOn_) a = lp_.tick(0, a), b = lp_.tick(1, b);
        const double x = std::max(std::abs(a), std::abs(b));
        if (x >= env_) {
          env_ = x;
          envAge_ = 0;
        } else if (envAge_ < envHoldN_) {
          ++envAge_;
        } else {
          env_ *= envDecay_;
        }
        const double db = env_ > 1e-6 ? linToDb(env_) : -120.0;

        if (db >= thr_) {
          open_ = true;
          holdLeft_ = holdN_;
        } else if (open_) {
          if (db >= thr_ - hys_)
            holdLeft_ = holdN_;
          else if (holdLeft_ > 0)
            --holdLeft_;
          else
            open_ = false;
        }
        if (open_)
          gain_ = std::min(1.0, gain_ + attStep_);
        else
          gain_ = std::max(floor_, gain_ * relMul_);
        gain_ = std::max(gain_, floor_);

        if (listen_) {
          l[k] = a;
          r[k] = b;
        } else {
          l[k] *= gain_;
          r[k] *= gain_;
        }
        if (learnOn_) learnSample(db);
        keyPeak_ = std::max(env_, keyPeak_ * meterDecay_);
      }
      i += m;
      phase_ = (phase_ + m) % kControlInterval;
    }
    meterGr_ = -linToDb(std::max(gain_, 1e-6));
    keyDbOut_.store(static_cast<float>(keyPeak_ > 1e-6 ? linToDb(keyPeak_) : -120.0), std::memory_order_relaxed);
    gainDbOut_.store(static_cast<float>(-meterGr_), std::memory_order_relaxed);
    openOut_.store(open_, std::memory_order_relaxed);
  }

  // ---- Learn's analysis, public so the tests can drive it with made-up measurements

  static constexpr int kFalls = 10, kMaxHits = 256, kBins = 130;
  static constexpr double kFallStep = 6.0;

  struct Hit {
    double t = 0;     // onset, seconds since learning began
    double peak = 0;  // dB
    double fall[kFalls] = {};  // seconds from onset until the key fell kFallStep * (j + 1) dB below the peak; < 0 = not seen
    double last = 0;  // seconds from onset when tracking stopped
  };

  /** Threshold, hold and release from hit peaks, the level histogram (1 dB bins from -120 dB)
      and the source. Plain arithmetic on fixed arrays: safe on the audio thread. */
  static Learned analyse(const Hit* hits, int numHits, const double* hist, int source) {
    Learned out;
    const Steer& st = steer(source);
    double total = 0;
    for (int b = 0; b < kBins; ++b) total += hist[b];
    if (numHits < 3 || total <= 0) {
      out.why = NoHits;
      return out;
    }
    // the floor between hits: the level the key sits above 20 % of the time
    double acc = 0, floorDb = -120;
    for (int b = 0; b < kBins; ++b) {
      acc += hist[b];
      if (acc >= 0.2 * total) {
        floorDb = b - 120.0 + 0.5;
        break;
      }
    }
    floorDb = std::max(floorDb, -90.0);

    // split the hit peaks into the source's own hits and bleed: the cut with the most
    // between-group variance (Otsu), kept only if the groups are clearly apart
    double peaks[kMaxHits];
    const int nh = std::min(numHits, static_cast<int>(kMaxHits));
    for (int h = 0; h < nh; ++h) peaks[h] = hits[h].peak;
    std::sort(peaks, peaks + nh);
    double sum = 0;
    for (int h = 0; h < nh; ++h) sum += peaks[h];
    int cut = 0;  // peaks[0 .. cut-1] are bleed
    double best = -1, below = 0;
    for (int c = 1; c < nh; ++c) {
      below += peaks[c - 1];
      const double w0 = c, w1 = nh - c, m0 = below / w0, m1 = (sum - below) / w1;
      const double between = w0 * w1 * (m1 - m0) * (m1 - m0);
      if (between > best) best = between, cut = c;
    }
    if (cut > 0 && peaks[cut] - peaks[cut - 1] < 6.0) cut = 0;  // one group: everything is the source
    const double quietestHit = peaks[cut];
    const double loudestBleed = cut > 0 ? peaks[cut - 1] : floorDb;
    const double lower = std::max(loudestBleed, floorDb);
    if (quietestHit - floorDb < 6.0 || quietestHit - lower < 3.0) {
      out.why = NoContrast;
      return out;
    }
    double th = lower + st.bias * (quietestHit - lower);
    th = std::min(th, quietestHit - 3.0);
    th = std::max(th, floorDb + 3.0);
    th = clampd(std::round(th * 10.0) / 10.0, -80.0, 0.0);

    // ring time: how long the source's hits take to fall from their peak into the bleed
    const double into = lower + 3.0;
    double rings[kMaxHits], onsets[kMaxHits];
    int nr = 0;
    for (int h = 0; h < numHits && h < kMaxHits; ++h) {
      const Hit& x = hits[h];
      if (x.peak < quietestHit - 1e-9) continue;
      onsets[nr] = x.t;
      const double drop = x.peak - into;
      double t = x.last;
      if (drop <= 0) {
        t = 0;
      } else {
        double prevT = 0, prevD = 0;
        for (int j = 0; j < kFalls; ++j) {
          const double d = kFallStep * (j + 1);
          if (x.fall[j] < 0) break;
          if (d >= drop) {
            t = prevT + (x.fall[j] - prevT) * (drop - prevD) / (d - prevD);
            break;
          }
          prevT = x.fall[j];
          prevD = d;
          t = std::max(prevT, x.last);
        }
      }
      rings[nr++] = t;
    }
    std::sort(rings, rings + nr);
    const double ring = clampd(rings[nr / 2], 0.01, 2.0);
    double hold = std::max(st.minHold, 1000.0 * st.holdFrac * ring);
    double rel = std::max(st.minRel, 1000.0 * st.relFrac * ring);
    // the gate must be closed again before the next hit
    if (nr >= 3) {
      double gaps[kMaxHits];
      int ng = 0;
      std::sort(onsets, onsets + nr);
      for (int h = 1; h < nr; ++h)
        if (onsets[h] - onsets[h - 1] > 0.04) gaps[ng++] = onsets[h] - onsets[h - 1];
      if (ng > 0) {
        std::sort(gaps, gaps + ng);
        const double budget = 0.85 * 1000.0 * gaps[ng / 2];
        const double used = hold + 0.5 * rel;
        if (used > budget) {
          hold *= budget / used;
          rel *= budget / used;
        }
      }
    }
    out.ok = true;
    out.why = Success;
    out.th = th;
    out.hold = clampd(std::round(hold), 1.0, 1000.0);
    out.rel = clampd(std::round(rel), 5.0, 2000.0);
    out.floorDb = floorDb;
    out.bleedDb = loudestBleed;
    out.hitDb = quietestHit;
    out.ringMs = 1000.0 * ring;
    return out;
  }

 private:
  static constexpr double kMinListen = 4.0, kMaxListen = 10.0;  // seconds of signal
  static constexpr int kMinHits = 8;

  void control() {
    if (snap_)
      rangeSm_.snap(v_[RNG]);
    else
      rangeSm_.step(v_[RNG]);
    thr_ = v_[TH];
    hys_ = v_[HYS];
    floor_ = dbToLin(-rangeSm_.y);
    attStep_ = 1.0 / std::max(1.0, 0.001 * v_[ATT] * sr_);
    relMul_ = dbToLin(-std::max(rangeSm_.y, 1.0) / std::max(1.0, 0.001 * v_[REL] * sr_));
    holdN_ = static_cast<int>(0.001 * v_[HLD] * sr_);
    external_ = v_[KEY] > 0.5;
    listen_ = v_[LSN] > 0.5;
    const double hf = v_[HPF], lf = v_[LPF];
    hpOn_ = hf > 20.5;
    lpOn_ = lf < 19999.0;
    if (hpOn_ && hf != hpF_) hp_.design(4, hf, true, sr_), hpF_ = hf;
    if (lpOn_ && lf != lpF_) lp_.design(4, lf, false, sr_), lpF_ = lf;
    if (snap_) gain_ = floor_;
    snap_ = false;
    learnControl();
  }

  // ---- Learn

  void learnControl() {
    const bool wanted = v_[LRN] > 0.5;
    switch (learn_.load(std::memory_order_acquire)) {
      case Idle:
        if (wanted) startLearn();
        break;
      case Listening:
        if (!wanted) {
          learnOn_ = false;
          progress_.store(0.0f);
          learn_.store(Idle);
        } else if ((heard_ >= kMinListen * sr_ && numHits_ >= kMinHits) || heard_ >= kMaxListen * sr_) {
          finishLearn();
        } else {
          progress_.store(static_cast<float>(std::min(1.0, heard_ / (kMinListen * sr_))), std::memory_order_relaxed);
        }
        break;
      case Taken:
        if (!wanted) learn_.store(Idle);
        break;
      default:
        break;
    }
  }

  void startLearn() {
    std::fill(hist_, hist_ + kBins, 0.0);
    numHits_ = 0;
    clock_ = 0;
    heard_ = 0;
    slow_ = env_;
    sinceOnset_ = 1e9;
    tracking_ = false;
    progress_.store(0.0f);
    learnOn_ = true;
    learn_.store(Listening, std::memory_order_release);
  }

  void finishLearn() {
    learnOn_ = false;
    if (tracking_) hits_[numHits_ - 1].last = sinceOnset_ / sr_;
    learned_ = analyse(hits_, numHits_, hist_, static_cast<int>(v_[SRC]));
    result_.store(learned_.why, std::memory_order_relaxed);
    progress_.store(1.0f);
    learn_.store(Done, std::memory_order_release);
    learnCount_.fetch_add(1, std::memory_order_acq_rel);
  }

  /** One sample of the key level (dB) while listening. */
  void learnSample(double db) {
    ++clock_;
    if (db > -80.0) {
      ++heard_;
      if ((clock_ & 15) == 0) hist_[static_cast<int>(clampd(db + 120.0, 0, kBins - 1))] += 1.0;
    }
    // onsets: the key jumps well above a reference that rises slowly but falls with it
    slow_ = env_ < slow_ ? env_ : slow_ + slowA_ * (env_ - slow_);
    const double slowDb = slow_ > 1e-6 ? linToDb(slow_) : -120.0;
    ++sinceOnset_;
    const bool onset = db > -80.0 && db - slowDb > 9.0 && sinceOnset_ > 0.04 * sr_;
    if (onset) {
      if (tracking_) hits_[numHits_ - 1].last = sinceOnset_ / sr_;
      tracking_ = false;
      if (numHits_ < kMaxHits) {
        Hit& h = hits_[numHits_++];
        h.t = static_cast<double>(clock_) / sr_;
        h.peak = db;
        for (double& f : h.fall) f = -1.0;
        h.last = 0;
        tracking_ = true;
      }
      sinceOnset_ = 0;
      return;
    }
    if (!tracking_) return;
    Hit& h = hits_[numHits_ - 1];
    const double t = sinceOnset_ / sr_;
    if (t <= 0.03) {  // the peak can come a little after the onset
      if (db > h.peak) {
        h.peak = db;
        for (double& f : h.fall) f = -1.0;
      }
    }
    for (int j = 0; j < kFalls; ++j)
      if (h.fall[j] < 0 && db < h.peak - kFallStep * (j + 1)) h.fall[j] = t;
    if (t >= 2.0 || h.fall[kFalls - 1] >= 0) {
      h.last = t;
      tracking_ = false;
    }
  }

  double sr_ = 48000;
  double v_[kNum] = {};
  int phase_ = 0;
  bool snap_ = true;
  Smooth rangeSm_;
  Butter hp_, lp_;
  double hpF_ = -1, lpF_ = -1;
  bool hpOn_ = false, lpOn_ = false, external_ = false, listen_ = false;
  double env_ = 0, envDecay_ = 0.99, thr_ = -30, hys_ = 4, floor_ = 0.01, attStep_ = 1, relMul_ = 0.999, gain_ = 0;
  int holdN_ = 0, holdLeft_ = 0, envAge_ = 0, envHoldN_ = 720;
  bool open_ = false;
  double keyPeak_ = 0, meterDecay_ = 0.999, meterGr_ = 0;

  // Learn (audio thread while Listening; read by takeParamWrites once Done)
  bool learnOn_ = false, tracking_ = false;
  double hist_[kBins] = {};
  Hit hits_[kMaxHits];
  int numHits_ = 0;
  long long clock_ = 0;
  double heard_ = 0, slow_ = 0, slowA_ = 0.001, sinceOnset_ = 0;
  Learned learned_;

  std::atomic<int> learn_{Idle}, result_{NoResult}, learnCount_{0};
  std::atomic<float> progress_{0.0f}, keyDbOut_{-120.0f}, gainDbOut_{0.0f};
  std::atomic<bool> openOut_{false};
};

}  // namespace pp
