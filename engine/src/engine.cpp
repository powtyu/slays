#include "slays/engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

namespace slays {
namespace {

// ---------------------------------------------------------------------------
// Scales
// ---------------------------------------------------------------------------

constexpr ScaleInfo kScales[] = {
    {"minor", "Минор", {0, 2, 3, 5, 7, 8, 10}},
    {"major", "Мажор", {0, 2, 4, 5, 7, 9, 11}},
    {"harmonic_minor", "Гармонический минор", {0, 2, 3, 5, 7, 8, 11}},
    {"melodic_minor", "Мелодический минор", {0, 2, 3, 5, 7, 9, 11}},
    {"dorian", "Дорийский", {0, 2, 3, 5, 7, 9, 10}},
    {"phrygian", "Фригийский", {0, 1, 3, 5, 7, 8, 10}},
    {"mixolydian", "Миксолидийский", {0, 2, 4, 5, 7, 9, 10}},
    {"lydian", "Лидийский", {0, 2, 4, 6, 7, 9, 11}},
    {"phrygian_dominant", "Фригийский доминантный", {0, 1, 4, 5, 7, 8, 10}},
    {"ukrainian_dorian", "Украинский дорийский", {0, 2, 3, 6, 7, 9, 10}},
};

// ---------------------------------------------------------------------------
// Small utilities
// ---------------------------------------------------------------------------

int floorDiv(int a, int b) {
  int q = a / b;
  if ((a % b) != 0 && ((a < 0) != (b < 0))) --q;
  return q;
}

struct Rng {
  std::mt19937_64 gen;
  explicit Rng(std::uint64_t s) : gen(s ? s : 0x9E3779B97F4A7C15ull) {}
  double d() { return std::generate_canonical<double, 53>(gen); }
  int ri(int a, int b) {  // inclusive
    if (b <= a) return a;
    return a + static_cast<int>(gen() % static_cast<std::uint64_t>(b - a + 1));
  }
  bool chance(double p) { return d() < p; }
  int pick(const std::vector<int>& v) { return v[ri(0, static_cast<int>(v.size()) - 1)]; }
};

int degreeToPc(const ScaleInfo& sc, int degree) {
  int oct = floorDiv(degree, 7);
  int i = degree - oct * 7;
  return oct * 12 + sc.intervals[i];
}

int noteAt(const Key& k, int degree, int octave) {
  const ScaleInfo& sc = scaleInfo(k.scale);
  int n = 12 * (octave + 1) + k.root + degreeToPc(sc, degree);
  return std::clamp(n, 0, 127);
}

// ---------------------------------------------------------------------------
// Style definitions
// ---------------------------------------------------------------------------

struct DrumPat {
  std::vector<int> kick, snare, snareGhost, clap, hhc, hho, rim, crash;
};

enum class BassMode { FollowKick, Steps };
struct BassDef {
  BassMode mode = BassMode::Steps;
  std::vector<int> steps;    // native grid of the style (used when mode == Steps)
  double durSteps = 1.0;     // <= 0 means "until next hit / bar end"
  bool fifthOnEnd = false;   // last hit of the bar plays the fifth of the chord
  bool octHop = false;       // alternate octave up on even hits
  int oct = 1;
  int vel = 110;
};

enum class LeadId {
  None,
  VocalChop,
  StutterArp,
  CowbellRiff,
  NightcoreHook,
  WaveArp,
  RageArp,
  LiquidTop,
  JerseyVox,
  DarkRiff,
  JungleStab,
  GlitchHop
};

enum class ChordId { None, Stabs, Offbeat, Sustained, Long8 };
struct ChordDef {
  ChordId id = ChordId::None;
  std::vector<int> steps;
  double durSteps = 1.5;  // <= 0 means whole bar
  int vel = 85;
  bool add7 = false;
};

struct StyleDef {
  const char* id;
  const char* label;
  double bpm;
  int steps;     // grid steps per bar (16 = 16ths, 32 = 32nds, 12 = 8th triplets)
  double swing;  // extra delay applied to odd steps (fraction of a step)
  DrumPat drums;
  bool fill = true;
  int fillLevel = 1;       // 0 = off, 1 = light, 2 = heavy
  bool crashOnStart = true;
  std::vector<int> prog;   // scale degrees, one per bar, cycled
  BassDef bass;
  LeadId lead = LeadId::None;
  ChordDef chords;
};

std::vector<StyleDef> makeStyles() {
  std::vector<StyleDef> v;

  // ---- 2K26 TRENDY: bouncy pop-club hybrid -------------------------------
  {
    StyleDef s;
    s.id = "trendy2k26";
    s.label = "2K26 TRENDY";
    s.bpm = 140;
    s.steps = 16;
    s.swing = 0.06;
    s.drums.kick = {0, 7, 10};
    s.drums.clap = {4, 12};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.drums.hho = {6, 14};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 5, 2, 4};
    s.bass.mode = BassMode::FollowKick;
    s.bass.durSteps = 1.6;
    s.bass.oct = 1;
    s.bass.vel = 112;
    s.lead = LeadId::VocalChop;
    s.chords.id = ChordId::Stabs;
    s.chords.steps = {0, 10};
    s.chords.durSteps = 1.4;
    v.push_back(std::move(s));
  }

  // ---- DARIACORE: manic32nd breakbeat, stutter arps ---------------------
  {
    StyleDef s;
    s.id = "dariacore";
    s.label = "DARIACORE";
    s.bpm = 175;
    s.steps = 32;
    s.swing = 0;
    s.drums.kick = {0, 6, 16, 26};
    s.drums.snare = {8, 24};
    s.drums.snareGhost = {15, 31};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30};
    s.drums.hho = {12, 28};
    s.drums.clap = {};
    s.fill = true;
    s.fillLevel = 2;
    s.prog = {0, 5, 2, 4};
    s.bass.mode = BassMode::Steps;
    s.bass.steps = {0, 4, 8, 12, 16, 20, 24, 28};
    s.bass.durSteps = 0.9;
    s.bass.oct = 1;
    s.bass.vel = 114;
    s.lead = LeadId::StutterArp;
    s.chords.id = ChordId::Stabs;
    s.chords.steps = {0, 8, 16, 24};
    s.chords.durSteps = 1.4;
    s.chords.vel = 80;
    v.push_back(std::move(s));
  }

  // ---- DRIFT PHONK: cowbell riff, half-time 808s ------------------------
  {
    StyleDef s;
    s.id = "driftphonk";
    s.label = "DRIFT PHONK";
    s.bpm = 132;
    s.steps = 16;
    s.swing = 0;
    s.drums.kick = {0, 6, 10};
    s.drums.snare = {8};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.drums.hho = {};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 0, 5, 4};
    s.bass.mode = BassMode::FollowKick;
    s.bass.durSteps = 0;  // full 808s
    s.bass.oct = 1;
    s.bass.vel = 118;
    s.lead = LeadId::CowbellRiff;
    s.chords.id = ChordId::None;
    v.push_back(std::move(s));
  }

  // ---- BRAZILIAN PHONK: funk carioca syncopation ------------------------
  {
    StyleDef s;
    s.id = "brazilphonk";
    s.label = "BRAZILIAN PHONK";
    s.bpm = 140;
    s.steps = 16;
    s.swing = 0;
    s.drums.kick = {0, 3, 6, 10, 14};
    s.drums.clap = {4, 12};
    s.drums.snare = {};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.drums.hho = {2, 10};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 0, 5, 4};
    s.bass.mode = BassMode::FollowKick;
    s.bass.durSteps = 1.1;
    s.bass.oct = 1;
    s.bass.vel = 115;
    s.lead = LeadId::DarkRiff;
    s.chords.id = ChordId::Stabs;
    s.chords.steps = {0, 10};
    s.chords.durSteps = 1.3;
    s.chords.vel = 78;
    v.push_back(std::move(s));
  }

  // ---- JERSEY CLUB: triplet kicks, chopped vox --------------------------
  {
    StyleDef s;
    s.id = "jersey";
    s.label = "JERSEY CLUB";
    s.bpm = 142;
    s.steps = 12;  // eighth-note triplets
    s.swing = 0;
    s.drums.kick = {0, 4, 5, 8, 10};
    s.drums.clap = {3, 9};
    s.drums.hhc = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    s.drums.hho = {};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 3, 5, 4};
    s.bass.mode = BassMode::FollowKick;
    s.bass.durSteps = 1.0;
    s.bass.octHop = true;
    s.bass.oct = 1;
    s.bass.vel = 112;
    s.lead = LeadId::JerseyVox;
    s.chords.id = ChordId::Stabs;
    s.chords.steps = {0, 6};
    s.chords.durSteps = 1.2;
    v.push_back(std::move(s));
  }

  // ---- HYPERPOP: glitchy bursts, dense hats -----------------------------
  {
    StyleDef s;
    s.id = "hyperpop";
    s.label = "HYPERPOP";
    s.bpm = 168;
    s.steps = 16;
    s.swing = 0;
    s.drums.kick = {0, 6, 8, 14};
    s.drums.clap = {4, 12};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.drums.hho = {2, 10};
    s.drums.rim = {15};
    s.fill = true;
    s.fillLevel = 2;
    s.prog = {0, 3, 4, 5};
    s.bass.mode = BassMode::Steps;
    s.bass.steps = {0, 2, 4, 6, 8, 10, 12, 14};
    s.bass.durSteps = 0.85;
    s.bass.oct = 1;
    s.bass.vel = 112;
    s.lead = LeadId::GlitchHop;
    s.chords.id = ChordId::Offbeat;
    s.chords.steps = {2, 6, 10, 14};
    s.chords.durSteps = 0.9;
    s.chords.vel = 82;
    v.push_back(std::move(s));
  }

  // ---- NIGHTCORE: eurodance four-on-floor -------------------------------
  {
    StyleDef s;
    s.id = "nightcore";
    s.label = "NIGHTCORE";
    s.bpm = 172;
    s.steps = 16;
    s.swing = 0;
    s.drums.kick = {0, 4, 8, 12};
    s.drums.clap = {4, 12};
    s.drums.hhc = {0, 4, 8, 12};
    s.drums.hho = {2, 6, 10, 14};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 5, 3, 4};
    s.bass.mode = BassMode::Steps;
    s.bass.steps = {2, 6, 10, 14};  // classic offbeat pump
    s.bass.durSteps = 1.7;
    s.bass.oct = 1;
    s.bass.vel = 108;
    s.lead = LeadId::NightcoreHook;
    s.chords.id = ChordId::Offbeat;
    s.chords.steps = {2, 6, 10, 14};
    s.chords.durSteps = 1.6;
    s.chords.vel = 84;
    v.push_back(std::move(s));
  }

  // ---- SIGILKORE: sparse dark loop --------------------------------------
  {
    StyleDef s;
    s.id = "sigilkore";
    s.label = "SIGILKORE";
    s.bpm = 155;
    s.steps = 16;
    s.swing = 0;
    s.drums.kick = {0, 10};
    s.drums.snare = {8};
    s.drums.hhc = {0, 4, 8, 12};
    s.drums.rim = {6, 14};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 0, 5, 6};
    s.bass.mode = BassMode::FollowKick;
    s.bass.durSteps = 0;
    s.bass.oct = 1;
    s.bass.vel = 118;
    s.lead = LeadId::DarkRiff;
    s.chords.id = ChordId::Sustained;
    s.chords.durSteps = 0;
    s.chords.vel = 68;
    v.push_back(std::move(s));
  }

  // ---- BREAKCORE: amen chaos over dark pads -----------------------------
  {
    StyleDef s;
    s.id = "breakcore";
    s.label = "BREAKCORE";
    s.bpm = 190;
    s.steps = 32;
    s.swing = 0;
    s.drums.kick = {0, 7, 11, 16, 23, 27};
    s.drums.snare = {8, 14, 24, 30};
    s.drums.snareGhost = {5, 17, 21};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30};
    s.fill = true;
    s.fillLevel = 2;
    s.prog = {0, 4, 0, 5};
    s.bass.mode = BassMode::Steps;
    s.bass.steps = {0, 16};
    s.bass.durSteps = 0;
    s.bass.oct = 1;
    s.bass.vel = 116;
    s.lead = LeadId::JungleStab;
    s.chords.id = ChordId::Sustained;
    s.chords.durSteps = 0;
    s.chords.vel = 60;
    v.push_back(std::move(s));
  }

  // ---- LIQUID DNB: jazzy chords, rolling bass ---------------------------
  {
    StyleDef s;
    s.id = "liquiddnb";
    s.label = "LIQUID DNB";
    s.bpm = 174;
    s.steps = 16;
    s.swing = 0.08;
    s.drums.kick = {0, 10};
    s.drums.snare = {4, 12};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 3, 4, 2};
    s.bass.mode = BassMode::Steps;
    s.bass.steps = {0, 3, 6, 8, 10, 13};
    s.bass.durSteps = 0.7;
    s.bass.fifthOnEnd = true;
    s.bass.oct = 1;
    s.bass.vel = 110;
    s.lead = LeadId::LiquidTop;
    s.chords.id = ChordId::Long8;
    s.chords.steps = {0, 8};
    s.chords.durSteps = 3.8;
    s.chords.vel = 76;
    s.chords.add7 = true;
    v.push_back(std::move(s));
  }

  // ---- WAVE: ethereal half-time ----------------------------------------
  {
    StyleDef s;
    s.id = "wave";
    s.label = "WAVE";
    s.bpm = 145;
    s.steps = 16;
    s.swing = 0;
    s.drums.kick = {0, 11};
    s.drums.clap = {8};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 4, 5, 3};
    s.bass.mode = BassMode::Steps;
    s.bass.steps = {0};
    s.bass.durSteps = 0;  // whole-bar sub
    s.bass.oct = 1;
    s.bass.vel = 108;
    s.lead = LeadId::WaveArp;
    s.chords.id = ChordId::Sustained;
    s.chords.durSteps = 0;
    s.chords.vel = 64;
    v.push_back(std::move(s));
  }

  // ---- RAGE / PLUGG: octave arps, open hats -----------------------------
  {
    StyleDef s;
    s.id = "rage";
    s.label = "RAGE / PLUGG";
    s.bpm = 140;
    s.steps = 16;
    s.swing = 0;
    s.drums.kick = {0, 6, 10, 14};
    s.drums.clap = {4, 12};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.drums.hho = {2, 10};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {0, 0, 0, 5};
    s.bass.mode = BassMode::FollowKick;
    s.bass.durSteps = 0;
    s.bass.oct = 1;
    s.bass.vel = 116;
    s.lead = LeadId::RageArp;
    s.chords.id = ChordId::Stabs;
    s.chords.steps = {0, 8};
    s.chords.durSteps = 3.4;
    s.chords.vel = 80;
    v.push_back(std::move(s));
  }

  // ---- UK GARAGE: shuffled 2-step ---------------------------------------
  {
    StyleDef s;
    s.id = "ukg";
    s.label = "UK GARAGE";
    s.bpm = 132;
    s.steps = 16;
    s.swing = 0.22;
    s.drums.kick = {0, 7};
    s.drums.snare = {4, 12};
    s.drums.hhc = {0, 2, 4, 6, 8, 10, 12, 14};
    s.drums.rim = {14};
    s.fill = true;
    s.fillLevel = 1;
    s.prog = {5, 3, 0, 4};
    s.bass.mode = BassMode::Steps;
    s.bass.steps = {0, 6, 10};
    s.bass.durSteps = 1.9;
    s.bass.oct = 1;
    s.bass.vel = 112;
    s.lead = LeadId::VocalChop;
    s.chords.id = ChordId::Stabs;
    s.chords.steps = {0, 10};
    s.chords.durSteps = 1.2;
    s.chords.vel = 80;
    v.push_back(std::move(s));
  }

  return v;
}

const std::vector<StyleDef>& styleDefs() {
  static const std::vector<StyleDef> defs = makeStyles();
  return defs;
}

// GM drum notes
constexpr int kKick = 36, kSnare = 38, kClap = 39, kHHc = 42, kHHo = 46,
              kRim = 37, kCrash = 49;

// ---------------------------------------------------------------------------
// Generation context
// ---------------------------------------------------------------------------

struct Ctx {
  const StyleDef& st;
  const Key& key;
  Rng rng;
  double stepTicks;  // ticks per grid step (may be fractional only for odd grids)
  int barTicks = kBarTicks;
  std::vector<NoteEvent> ev;

  Ctx(const StyleDef& s, const Key& k, std::uint64_t seed)
      : st(s), key(k), rng(seed), stepTicks(double(kBarTicks) / s.steps) {}

  double stepTick(int step) const {
    double t = step * stepTicks;
    if (st.swing > 0 && (step % 2) == 1) t += st.swing * stepTicks;
    return t;
  }

  void add(double tick, double dur, int note, int vel, Track tr) {
    if (note < 0 || note > 127) return;
    int t = static_cast<int>(std::lround(tick));
    int d = static_cast<int>(std::lround(dur));
    if (t < 0) t = 0;
    if (d < 15) d = 15;
    vel = std::clamp(vel + rng.ri(-4, 4), 1, 127);
    ev.push_back(NoteEvent{t, d, note, vel, tr});
  }
};

// ---------------------------------------------------------------------------
// Lead generators
// ---------------------------------------------------------------------------

void leadVocalChop(Ctx& c, int bar, int deg, double barBase) {
  // cells in 16-step grid
  static const int cellA[] = {0, 3, 6, 8, 11, 14};
  static const int cellB[] = {0, 2, 4, 7, 10, 12, 14};
  const int* cell = (bar % 2 == 0) ? cellA : cellB;
  const int n = (bar % 2 == 0) ? 6 : 7;
  int top = deg + 4;
  for (int i = 0; i < n; ++i) {
    int s = cell[i];
    int d;
    if (s == 0) d = deg + 4;
    else if (s == 8) d = deg + 2;
    else d = top + c.rng.ri(-2, 1);
    int oct = 5;
    if (c.rng.chance(0.15)) oct = 6;
    double tick = barBase + c.stepTick(s);
    int vel = 95 + (s == 0 ? 12 : 0) + c.rng.ri(0, 8);
    c.add(tick, c.stepTicks * 1.3, noteAt(c.key, d, oct), vel, Track::Lead);
  }
}

void leadStutterArp(Ctx& c, int bar, int deg, double barBase) {
  int chord[4] = {deg, deg + 2, deg + 4, deg + 7};
  int lastIdx = 0;
  for (int s = 0; s < c.st.steps; ++s) {
    bool stutter = false;
    if (s > 0 && (s % 8) == 7 && c.rng.chance(0.55)) {
      stutter = true;
    }
    int idx = stutter ? lastIdx : ((s + bar) % 4);
    if (!stutter) lastIdx = idx;
    if (c.rng.chance(0.06)) continue;  // occasional gap
    int oct = 5;
    if (c.rng.chance(0.3)) oct = 6;
    int vel = 88 + (s % (c.st.steps / 4) == 0 ? 18 : 0) + c.rng.ri(0, 10);
    double tick = barBase + c.stepTick(s);
    c.add(tick, c.stepTicks * 0.9, noteAt(c.key, chord[idx], oct), vel, Track::Lead);
  }
}

void leadCowbellRiff(Ctx& c, int bar, int deg, double barBase) {
  static const int riffSteps[7] = {0, 3, 6, 7, 10, 12, 14};
  static const int riffDegr[7] = {0, 0, 1, 0, 4, 0, 1};
  int base = deg;
  for (int i = 0; i < 7; ++i) {
    if (i == 6 && bar % 2 == 1) continue;  // vary bars
    int s = riffSteps[i];
    int d = base + riffDegr[i];
    int oct = 4;
    if (i == 4 && bar % 4 == 3) oct = 5;
    int vel = 100 + (s == 0 ? 14 : 0) + c.rng.ri(0, 8);
    c.add(barBase + c.stepTick(s), c.stepTicks * 1.1, noteAt(c.key, d, oct), vel,
          Track::Lead);
  }
}

void leadNightcoreHook(Ctx& c, int bar, int deg, double barBase) {
  static const int strong[4] = {0, 4, 8, 12};
  int tones[3] = {deg, deg + 2, deg + 4};
  int rot = bar % 3;
  int oct = (bar % 4 == 3) ? 4 : 5;
  for (int b = 0; b < 4; ++b) {
    int s = strong[b];
    int d = tones[(b + rot) % 3];
    c.add(barBase + c.stepTick(s), c.stepTicks * 1.8,
          noteAt(c.key, d, oct), 104 + c.rng.ri(0, 8), Track::Lead);
    if (c.rng.chance(0.7)) {
      int os = s + 2;
      int d2 = d + (c.rng.chance(0.5) ? c.rng.ri(-2, -1) : c.rng.ri(1, 2));
      c.add(barBase + c.stepTick(os), c.stepTicks * 1.4,
            noteAt(c.key, d2, oct), 92 + c.rng.ri(0, 8), Track::Lead);
    }
  }
  if (c.rng.chance(0.4)) {  // pickup into next bar
    c.add(barBase + c.stepTick(14), c.stepTicks * 0.9,
          noteAt(c.key, deg + 4, oct), 96, Track::Lead);
    c.add(barBase + c.stepTick(15), c.stepTicks * 0.9,
          noteAt(c.key, deg + 5, oct), 99, Track::Lead);
  }
}

void leadWaveArp(Ctx& c, int bar, int deg, double barBase) {
  static const int seq[8] = {0, 2, 4, 7, 4, 2, 0, 2};
  bool down = (bar % 2 == 1);
  for (int s = 0; s < 16; ++s) {
    if (c.rng.chance(0.14)) continue;
    int idx = down ? (7 - (s % 8)) : (s % 8);
    int oct = 4 + (s / 8);
    int vel = 76 + c.rng.ri(0, 14) + (s % 4 == 0 ? 8 : 0);
    c.add(barBase + c.stepTick(s), c.stepTicks * 0.85,
          noteAt(c.key, deg + seq[idx], oct), vel, Track::Lead);
  }
}

void leadRageArp(Ctx& c, int /*bar*/, int deg, double barBase) {
  static const int pat[4] = {0, 4, 7, 4};
  for (int s = 0; s < 16; s += 2) {
    int d = deg + pat[(s / 2) % 4];
    int vel = 100 + (s % 4 == 0 ? 12 : 0) + c.rng.ri(0, 6);
    c.add(barBase + c.stepTick(s), c.stepTicks * 0.95,
          noteAt(c.key, d, 5), vel, Track::Lead);
  }
}

void leadLiquidTop(Ctx& c, int bar, int deg, double barBase) {
  if (bar % 2 == 0) {
    static const int st[6] = {0, 4, 6, 8, 12, 14};
    static const int du[6] = {4, 2, 2, 4, 2, 2};
    static const int dg[6] = {4, 6, 4, 2, 4, 5};
    for (int i = 0; i < 6; ++i) {
      c.add(barBase + c.stepTick(st[i]), c.stepTicks * du[i],
            noteAt(c.key, deg + dg[i], 5), 84 + c.rng.ri(0, 8), Track::Lead);
    }
  } else {
    static const int st[2] = {8, 12};
    static const int dg[2] = {4, 2};
    for (int i = 0; i < 2; ++i) {
      c.add(barBase + c.stepTick(st[i]), c.stepTicks * 3,
            noteAt(c.key, deg + dg[i], 5), 80 + c.rng.ri(0, 8), Track::Lead);
    }
  }
}

void leadJerseyVox(Ctx& c, int bar, int deg, double barBase) {
  static const int cells[2][6] = {{0, 2, 3, 5, 6, 9}, {0, 1, 3, 4, 6, 8}};
  static const int cellDegs[2][6] = {{0, 2, 4, 2, 0, 4}, {4, 2, 0, 2, 4, 0}};
  int cell = bar % 2;
  for (int i = 0; i < 6; ++i) {
    int s = cells[cell][i];
    int d = deg + cellDegs[cell][i];
    int oct = c.rng.chance(0.25) ? 6 : 5;
    int vel = 96 + (s == 0 ? 14 : 0) + c.rng.ri(0, 8);
    c.add(barBase + c.stepTick(s), c.stepTicks * 1.0,
          noteAt(c.key, d, oct), vel, Track::Lead);
  }
}

void leadDarkRiff(Ctx& c, int /*bar*/, int deg, double barBase) {
  static const int rSteps[7] = {0, 2, 6, 7, 10, 12, 15};
  static const int rDegr[7] = {0, 0, 1, 0, 4, 0, 0};
  for (int i = 0; i < 7; ++i) {
    if (i == 6 && c.rng.chance(0.5)) continue;
    int s = rSteps[i];
    int vel = 104 + (s == 0 ? 10 : 0) + c.rng.ri(0, 8);
    c.add(barBase + c.stepTick(s), c.stepTicks * 0.9,
          noteAt(c.key, deg + rDegr[i], 3), vel, Track::Lead);
  }
  if (c.rng.chance(0.35)) {  // eerie high answer
    c.add(barBase + c.stepTick(8), c.stepTicks * 1.5,
          noteAt(c.key, deg + 4, 6), 88, Track::Lead);
  }
}

void leadJungleStab(Ctx& c, int bar, int deg, double barBase) {
  if (bar % 2 == 0) {
    int voicing[3] = {deg, deg + 2, deg + 4};
    for (int i = 0; i < 3; ++i) {
      c.add(barBase + c.stepTick(0), c.stepTicks * 6,
            noteAt(c.key, voicing[i], 4), 84 + c.rng.ri(0, 6), Track::Lead);
    }
  } else {
    c.add(barBase + c.stepTick(0), c.stepTicks * 4,
          noteAt(c.key, deg + 4, 5), 90, Track::Lead);
    if (c.rng.chance(0.5)) {
      c.add(barBase + c.stepTick(20), c.stepTicks * 3,
            noteAt(c.key, deg + 1, 5), 86, Track::Lead);
    }
  }
}

void leadGlitchHop(Ctx& c, int /*bar*/, int deg, double barBase) {
  std::vector<int> steps;
  int n = 6 + c.rng.ri(0, 3);
  for (int i = 0; i < n; ++i) {
    int s = c.rng.chance(0.5) ? c.rng.ri(0, 7) * 2 : c.rng.ri(0, 15);
    steps.push_back(s);
  }
  std::sort(steps.begin(), steps.end());
  steps.erase(std::unique(steps.begin(), steps.end()), steps.end());
  static const int opts[5] = {0, 2, 4, 1, 6};
  int prev = -1;
  for (int s : steps) {
    int d;
    if (prev >= 0 && c.rng.chance(0.25)) {
      d = prev;  // stutter
    } else {
      d = deg + opts[c.rng.ri(0, 4)];
      prev = d;
    }
    int oct = c.rng.chance(0.5) ? 6 : 5;
    int vel = 90 + c.rng.ri(0, 25);
    c.add(barBase + c.stepTick(s), c.stepTicks * c.rng.ri(1, 2) * 0.8,
          noteAt(c.key, d, oct), vel, Track::Lead);
  }
}

void genLead(Ctx& c, int bar, int deg, double barBase) {
  switch (c.st.lead) {
    case LeadId::VocalChop:      leadVocalChop(c, bar, deg, barBase); break;
    case LeadId::StutterArp:     leadStutterArp(c, bar, deg, barBase); break;
    case LeadId::CowbellRiff:    leadCowbellRiff(c, bar, deg, barBase); break;
    case LeadId::NightcoreHook:  leadNightcoreHook(c, bar, deg, barBase); break;
    case LeadId::WaveArp:        leadWaveArp(c, bar, deg, barBase); break;
    case LeadId::RageArp:        leadRageArp(c, bar, deg, barBase); break;
    case LeadId::LiquidTop:      leadLiquidTop(c, bar, deg, barBase); break;
    case LeadId::JerseyVox:      leadJerseyVox(c, bar, deg, barBase); break;
    case LeadId::DarkRiff:       leadDarkRiff(c, bar, deg, barBase); break;
    case LeadId::JungleStab:     leadJungleStab(c, bar, deg, barBase); break;
    case LeadId::GlitchHop:      leadGlitchHop(c, bar, deg, barBase); break;
    case LeadId::None: break;
  }
}

// ---------------------------------------------------------------------------
// Drums
// ---------------------------------------------------------------------------

void hitList(Ctx& c, double barBase, const std::vector<int>& steps, int note,
             int vel, double durTicks) {
  for (int s : steps) {
    c.add(barBase + c.stepTick(s), durTicks, note, vel, Track::Drums);
  }
}

void genDrums(Ctx& c, int bar, double barBase) {
  const StyleDef& st = c.st;
  const DrumPat& d = st.drums;

  hitList(c, barBase, d.kick, kKick, 112, 60);
  hitList(c, barBase, d.snare, kSnare, 114, 60);
  hitList(c, barBase, d.clap, kClap, 110, 60);
  hitList(c, barBase, d.rim, kRim, 80, 40);
  hitList(c, barBase, d.hho, kHHo, 86, 170);

  for (int s : d.snareGhost) {
    c.add(barBase + c.stepTick(s), 45, kSnare, 48 + c.rng.ri(0, 10), Track::Drums);
  }

  for (int s : d.hhc) {
    bool accent = (s % (st.steps / 4) == 0);
    int vel = accent ? 100 : 66;
    vel += c.rng.ri(0, 12);
    c.add(barBase + c.stepTick(s), 40, kHHc, vel, Track::Drums);
  }

  // extra32nd hat bursts for the fast styles
  if (st.steps >= 16 && c.rng.chance(0.45)) {
    int start = st.steps / 2 + c.rng.ri(0, st.steps / 4);
    for (int i = 0; i < 4; ++i) {
      int s = start + i * (st.steps >= 32 ? 2 : 1);
      if (s >= st.steps) break;
      c.add(barBase + c.stepTick(s), 30, kHHc, 58 + i * 8, Track::Drums);
    }
  }

  // crash at the start of every4 bars
  if (st.crashOnStart && (bar % 4 == 0)) {
    c.add(barBase + c.stepTick(0), 400, kCrash, 104, Track::Drums);
  }

  // fills
  if (st.fill && st.fillLevel > 0 && (bar % 4 == 3)) {
    int lastBeat = st.steps - st.steps / 4;  // last quarter of the bar
    if (st.fillLevel == 1) {
      int div = st.steps / 4;  // 16ths within the last beat
      for (int i = 0; i < div; ++i) {
        int s = lastBeat + i;
        int vel = 70 + i * (40 / std::max(1, div));
        c.add(barBase + c.stepTick(s), 40, kSnare, vel, Track::Drums);
      }
    } else {
      // heavy:32nd roll across the last half beat + snare/kick combo
      double sub = c.stepTicks / 2.0;
      int count = st.steps >= 32 ? 8 : 8;
      for (int i = 0; i < count; ++i) {
        double t = barBase + c.stepTick(lastBeat) + i * sub;
        int vel = 60 + i * 7;
        c.add(t, sub * 0.9, kSnare, vel, Track::Drums);
      }
      c.add(barBase + c.stepTick(st.steps - 1), 60, kKick, 116, Track::Drums);
    }
  }
}

// ---------------------------------------------------------------------------
// Bass / chords
// ---------------------------------------------------------------------------

void genBass(Ctx& c, int /*bar*/, int deg, double barBase) {
  const StyleDef& st = c.st;
  const BassDef& b = st.bass;
  int hitCount = 0;

  if (b.mode == BassMode::FollowKick) {
    const std::vector<int>& kicks = st.drums.kick;
    if (kicks.empty()) return;
    for (size_t i = 0; i < kicks.size(); ++i) {
      int s = kicks[i];
      double tick = barBase + c.stepTick(s);
      double nextTick;
      if (i + 1 < kicks.size()) nextTick = barBase + c.stepTick(kicks[i + 1]);
      else nextTick = barBase + kBarTicks - 20;
      double dur = nextTick - tick;
      if (b.durSteps > 0) dur = std::min(dur, b.durSteps * c.stepTicks);
      int d = deg;
      if (b.fifthOnEnd && i + 1 == kicks.size()) d = deg + 4;
      int oct = b.oct + ((b.octHop && (hitCount % 2 == 1)) ? 1 : 0);
      c.add(tick, dur, noteAt(c.key, d, oct), b.vel, Track::Bass);
      ++hitCount;
    }
  } else {
    const auto& steps = b.steps;
    for (size_t i = 0; i < steps.size(); ++i) {
      int s = steps[i];
      double tick = barBase + c.stepTick(s);
      double dur;
      if (b.durSteps <= 0) {
        dur = (i + 1 < steps.size())
                  ? (barBase + c.stepTick(steps[i + 1]) - tick - 15)
                  : (barBase + kBarTicks - tick - 20);
      } else {
        dur = b.durSteps * c.stepTicks;
        if (i + 1 < steps.size()) {
          dur = std::min(dur, barBase + c.stepTick(steps[i + 1]) - tick - 15);
        }
      }
      int d = deg;
      if (b.fifthOnEnd && i + 1 == steps.size()) d = deg + 4;
      int oct = b.oct + ((b.octHop && (hitCount % 2 == 1)) ? 1 : 0);
      c.add(tick, dur, noteAt(c.key, d, oct), b.vel, Track::Bass);
      ++hitCount;
    }
  }
}

void genChords(Ctx& c, int /*bar*/, int deg, double barBase) {
  const ChordDef& ch = c.st.chords;
  if (ch.id == ChordId::None) return;

  std::vector<int> voicing = {deg, deg + 2, deg + 4};
  if (ch.add7) voicing.push_back(deg + 6);

  auto putChord = [&](int s) {
    double tick = barBase + c.stepTick(s);
    double dur;
    if (ch.durSteps <= 0) {
      dur = barBase + kBarTicks - tick - 25;
    } else {
      dur = ch.durSteps * c.stepTicks;
      if (tick + dur > barBase + kBarTicks - 15) dur = barBase + kBarTicks - tick - 15;
    }
    for (int d : voicing) {
      c.add(tick, dur, noteAt(c.key, d, 3), ch.vel, Track::Chords);
    }
  };

  if (ch.id == ChordId::Sustained || ch.id == ChordId::Long8) {
    if (ch.id == ChordId::Sustained) {
      putChord(0);
    } else {
      for (int s : ch.steps) putChord(s);
    }
  } else {
    for (int s : ch.steps) putChord(s);
  }
}

}  // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

const ScaleInfo& scaleInfo(ScaleType s) {
  int i = static_cast<int>(s);
  if (i < 0 || i >= static_cast<int>(ScaleType::Count)) i = 0;
  return kScales[i];
}

int scaleCount() { return static_cast<int>(ScaleType::Count); }

const std::vector<StyleInfo>& allStyles() {
  static const std::vector<StyleInfo> infos = [] {
    std::vector<StyleInfo> v;
    for (const auto& s : styleDefs()) v.push_back({s.id, s.label, s.bpm});
    return v;
  }();
  return infos;
}

int styleIndexById(const std::string& id) {
  const auto& v = allStyles();
  for (size_t i = 0; i < v.size(); ++i)
    if (v[i].id == id) return static_cast<int>(i);
  return -1;
}

Pattern generate(const GenOptions& opts) {
  const auto& defs = styleDefs();
  int idx = styleIndexById(opts.styleId);
  if (idx < 0) idx = 0;
  const StyleDef& st = defs[static_cast<size_t>(idx)];

  Pattern p;
  p.styleId = st.id;
  p.styleLabel = st.label;
  p.bpm = (opts.bpm > 0) ? opts.bpm : st.bpm;
  p.bars = std::clamp(opts.bars, 1, 32);
  p.key = opts.key;

  Ctx c(st, p.key, opts.seed);

  for (int bar = 0; bar < p.bars; ++bar) {
    int deg = st.prog[static_cast<size_t>(bar % static_cast<int>(st.prog.size()))];
    double barBase = bar * double(kBarTicks);

    if (st.drums.kick.size() + st.drums.snare.size() + st.drums.clap.size() +
            st.drums.hhc.size() >
        0) {
      genDrums(c, bar, barBase);
    }
    genBass(c, bar, deg, barBase);
    genChords(c, bar, deg, barBase);
    genLead(c, bar, deg, barBase);
  }

  std::stable_sort(c.ev.begin(), c.ev.end(), [](const NoteEvent& a, const NoteEvent& b) {
    if (a.tick != b.tick) return a.tick < b.tick;
    return static_cast<int>(a.track) < static_cast<int>(b.track);
  });
  p.events = std::move(c.ev);
  return p;
}

// ---------------------------------------------------------------------------
// MIDI file writer
// ---------------------------------------------------------------------------

namespace {

void putVarint(std::vector<std::uint8_t>& out, std::uint32_t n) {
  std::uint8_t buf[5];
  int i = 0;
  buf[i++] = n & 0x7F;
  while (n >>= 7) buf[i++] = 0x80 | (n & 0x7F);
  while (i--) out.push_back(buf[i]);
}

void putMeta(std::vector<std::uint8_t>& out, std::uint8_t type,
             const std::vector<std::uint8_t>& data) {
  out.push_back(0xFF);
  out.push_back(type);
  putVarint(out, static_cast<std::uint32_t>(data.size()));
  out.insert(out.end(), data.begin(), data.end());
}

void putTrackName(std::vector<std::uint8_t>& out, const char* name) {
  std::vector<std::uint8_t> data(name, name + std::strlen(name));
  putMeta(out, 0x03, data);
}

struct SmfEv {
  int tick;
  bool isOff;
  int note;
  int vel;
  int ch;
};

void finalizeTrack(std::vector<std::uint8_t>& tr,
                   const std::vector<SmfEv>& evs) {
  std::vector<SmfEv> sorted = evs;
  std::stable_sort(sorted.begin(), sorted.end(), [](const SmfEv& a, const SmfEv& b) {
    if (a.tick != b.tick) return a.tick < b.tick;
    return a.isOff && !b.isOff;  // note-offs first at the same tick
  });
  int last = 0;
  for (const auto& e : sorted) {
    std::uint32_t delta = static_cast<std::uint32_t>(e.tick - last);
    putVarint(tr, delta);
    if (e.isOff) {
      tr.push_back(static_cast<std::uint8_t>(0x80 | e.ch));
      tr.push_back(static_cast<std::uint8_t>(e.note));
      tr.push_back(64);
    } else {
      tr.push_back(static_cast<std::uint8_t>(0x90 | e.ch));
      tr.push_back(static_cast<std::uint8_t>(e.note));
      tr.push_back(static_cast<std::uint8_t>(std::clamp(e.vel, 1, 127)));
    }
    last = e.tick;
  }
  // end of track (every event, including meta, needs its own delta)
  putVarint(tr, 0);
  putMeta(tr, 0x2F, {});
}

std::vector<std::uint8_t> chunk(const std::vector<std::uint8_t>& body) {
  std::vector<std::uint8_t> out;
  const char id[4] = {'M', 'T', 'r', 'k'};
  out.insert(out.end(), id, id + 4);
  std::uint32_t len = static_cast<std::uint32_t>(body.size());
  out.push_back(static_cast<std::uint8_t>((len >> 24) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((len >> 16) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((len >> 8) & 0xFF));
  out.push_back(static_cast<std::uint8_t>(len & 0xFF));
  out.insert(out.end(), body.begin(), body.end());
  return out;
}

int channelFor(Track t) {
  switch (t) {
    case Track::Drums: return 9;
    case Track::Bass: return 0;
    case Track::Chords: return 1;
    case Track::Lead: return 2;
  }
  return 0;
}

const char* nameFor(Track t) {
  switch (t) {
    case Track::Drums: return "drums";
    case Track::Bass: return "bass";
    case Track::Chords: return "chords";
    case Track::Lead: return "lead";
  }
  return "track";
}

int programFor(Track t) {
  switch (t) {
    case Track::Drums: return -1;
    case Track::Bass: return 38;   // synth bass 1
    case Track::Chords: return 81; // saw lead (stabs)
    case Track::Lead: return 80;   // square lead
  }
  return -1;
}

}  // namespace

std::vector<std::uint8_t> writeMidi(const Pattern& p) {
  std::vector<std::uint8_t> out;

  // ----- header -----
  const char hdr[4] = {'M', 'T', 'h', 'd'};
  out.insert(out.end(), hdr, hdr + 4);
  auto put32 = [&](std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
  };
  put32(6);
  out.push_back(0);
  out.push_back(1);  // format 1
  // count tracks: conductor + one per non-empty track type
  bool has[4] = {false, false, false, false};
  for (const auto& e : p.events) has[static_cast<int>(e.track)] = true;
  int ntrks = 1;
  for (int i = 0; i < 4; ++i)
    if (has[i]) ++ntrks;
  out.push_back(static_cast<std::uint8_t>((ntrks >> 8) & 0xFF));
  out.push_back(static_cast<std::uint8_t>(ntrks & 0xFF));
  out.push_back(static_cast<std::uint8_t>((kPPQ >> 8) & 0xFF));
  out.push_back(static_cast<std::uint8_t>(kPPQ & 0xFF));

  // ----- conductor track -----
  {
    std::vector<std::uint8_t> tr;
    auto meta0 = [&](std::uint8_t type, std::vector<std::uint8_t> data) {
      putVarint(tr, 0);  // delta 0 before every conductor event
      putMeta(tr, type, data);
    };
    meta0(0x03, {'S', 'l', 'a', 'y', 's', 'G', 'e', 'n'});
    // time signature 4/4
    meta0(0x58, {4, 2, 24, 8});
    // tempo
    double bpm = p.bpm > 0 ? p.bpm : 140.0;
    std::uint32_t usq = static_cast<std::uint32_t>(std::lround(60000000.0 / bpm));
    meta0(0x51, {static_cast<std::uint8_t>((usq >> 16) & 0xFF),
                 static_cast<std::uint8_t>((usq >> 8) & 0xFF),
                 static_cast<std::uint8_t>(usq & 0xFF)});
    putVarint(tr, 0);
    putMeta(tr, 0x2F, {});
    auto c = chunk(tr);
    out.insert(out.end(), c.begin(), c.end());
  }

  // ----- note tracks -----
  for (int t = 0; t < 4; ++t) {
    if (!has[t]) continue;
    Track trk = static_cast<Track>(t);
    std::vector<std::uint8_t> tr;
    putVarint(tr, 0);
    putTrackName(tr, nameFor(trk));
    int ch = channelFor(trk);
    int prog = programFor(trk);
    if (prog >= 0) {
      putVarint(tr, 0);
      tr.push_back(0xC0 | ch);
      tr.push_back(static_cast<std::uint8_t>(prog));
    }
    std::vector<SmfEv> evs;
    for (const auto& e : p.events) {
      if (e.track != trk) continue;
      evs.push_back({e.tick, false, e.note, e.vel, ch});
      evs.push_back({e.tick + std::max(1, e.dur), true, e.note, 0, ch});
    }
    finalizeTrack(tr, evs);
    auto c = chunk(tr);
    out.insert(out.end(), c.begin(), c.end());
  }

  return out;
}

bool saveMidi(const Pattern& p, const std::string& path, std::string* err) {
  auto bytes = writeMidi(p);
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) {
    if (err) *err = "cannot open file for writing: " + path;
    return false;
  }
  size_t written = std::fwrite(bytes.data(), 1, bytes.size(), f);
  std::fclose(f);
  if (written != bytes.size()) {
    if (err) *err = "short write to " + path;
    return false;
  }
  return true;
}

}  // namespace slays
