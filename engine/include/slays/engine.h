#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace slays {

constexpr int kPPQ = 480;        // ticks per quarter note
constexpr int kBarTicks = 4 * kPPQ;

// ---------------------------------------------------------------------------
// Scales / keys
// ---------------------------------------------------------------------------

enum class ScaleType {
  Minor = 0,
  Major,
  HarmonicMinor,
  MelodicMinor,
  Dorian,
  Phrygian,
  Mixolydian,
  Lydian,
  PhrygianDominant,
  UkrainianDorian,
  Count
};

struct ScaleInfo {
  const char* id;
  const char* label;   // display label (Russian)
  int intervals[7];    // semitones from root for degrees 0..6
};

const ScaleInfo& scaleInfo(ScaleType s);
int scaleCount();

// Root note: 0 = C, 1 = C#, ... 11 = B
struct Key {
  int root = 9;  // A by default (A minor)
  ScaleType scale = ScaleType::Minor;
};

// ---------------------------------------------------------------------------
// Pattern
// ---------------------------------------------------------------------------

enum class Track { Drums = 0, Bass, Chords, Lead };

struct NoteEvent {
  int tick = 0;   // absolute tick from pattern start
  int dur = 0;    // duration in ticks
  int note = 0;   // MIDI note 0..127
  int vel = 100;  // 1..127
  Track track = Track::Lead;
};

struct Pattern {
  std::string styleId;
  std::string styleLabel;
  double bpm = 140.0;
  int bars = 4;
  Key key;
  std::vector<NoteEvent> events;
};

struct StyleInfo {
  std::string id;
  std::string label;
  double bpm = 140.0;  // recommended tempo for this style
};

const std::vector<StyleInfo>& allStyles();
int styleIndexById(const std::string& id);  // -1 if not found

struct GenOptions {
  std::string styleId = "trendy2k26";
  Key key;
  int bars = 4;
  double bpm = 0.0;             // 0 = use style default tempo
  std::uint64_t seed = 0x5EED;  // deterministic by default
};

// Generate a pattern. Never throws; falls back to the first style on unknown id.
Pattern generate(const GenOptions& opts);

// Serialize as Standard MIDI File (format 1, 480 PPQ).
std::vector<std::uint8_t> writeMidi(const Pattern& p);

// Write a .mid file to disk. Returns false and fills *err on failure.
bool saveMidi(const Pattern& p, const std::string& path, std::string* err = nullptr);

}  // namespace slays
