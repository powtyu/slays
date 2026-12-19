// Engine sanity tests — plain asserts, no framework.
#include "slays/engine.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

using namespace slays;

static int g_checks = 0;

#define CHECK(cond)                                                     \
  do {                                                                  \
    ++g_checks;                                                         \
    if (!(cond)) {                                                      \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      std::exit(1);                                                     \
    }                                                                   \
  } while (0)

static std::set<int> scalePcs(const Key& k) {
  const ScaleInfo& sc = scaleInfo(k.scale);
  std::set<int> pcs;
  for (int deg = 0; deg < 14; ++deg) {
    int oct = deg / 7;
    pcs.insert((k.root + oct * 12 + sc.intervals[deg % 7]) % 12);
  }
  return pcs;
}

int main() {
  // --- metadata ---
  CHECK(allStyles().size() >= 12);
  CHECK(styleIndexById("dariacore") >= 0);
  CHECK(styleIndexById("trendy2k26") >= 0);
  CHECK(styleIndexById("nope") == -1);
  CHECK(scaleCount() == static_cast<int>(ScaleType::Count));

  int noteCount = 0;

  for (const auto& s : allStyles()) {
    for (int root = 0; root < 12; root += 3) {
      for (ScaleType sc : {ScaleType::Minor, ScaleType::Phrygian, ScaleType::Major}) {
        GenOptions o;
        o.styleId = s.id;
        o.key = Key{root, sc};
        o.bars = 4;
        o.seed = 12345;

        Pattern p = generate(o);
        CHECK(p.styleId == s.id);
        CHECK(p.events.size() >= 40);  // every style must produce real material

        int totalTicks = p.bars * kBarTicks;
        auto pcs = scalePcs(p.key);

        int drums = 0, bass = 0, chords = 0, lead = 0;
        for (const auto& e : p.events) {
          CHECK(e.note >= 0 && e.note <= 127);
          CHECK(e.vel >= 1 && e.vel <= 127);
          CHECK(e.dur > 0);
          CHECK(e.tick >= 0);
          CHECK(e.tick + e.dur <= totalTicks + kPPQ);  // may reach the very end
          switch (e.track) {
            case Track::Drums:
              ++drums;
              CHECK(e.note >= 35 && e.note <= 50);  // GM drum range we use
              break;
            case Track::Bass:
              ++bass;
              CHECK(pcs.count(e.note % 12) == 1);  // in key
              CHECK(e.note <= 60);                 // bass register
              break;
            case Track::Chords:
              ++chords;
              CHECK(pcs.count(e.note % 12) == 1);
              break;
            case Track::Lead:
              ++lead;
              CHECK(pcs.count(e.note % 12) == 1);
              break;
          }
        }
        CHECK(drums > 0);
        CHECK(bass > 0);
        noteCount += static_cast<int>(p.events.size());

        // determinism
        Pattern p2 = generate(o);
        CHECK(p2.events.size() == p.events.size());
        bool same = true;
        for (size_t i = 0; i < p.events.size() && same; ++i) {
          same = p.events[i].tick == p2.events[i].tick &&
                 p.events[i].note == p2.events[i].note &&
                 p.events[i].vel == p2.events[i].vel;
        }
        CHECK(same);

        // different seed -> likely different (not guaranteed, but overwhelmingly so)
        o.seed = 999;
        Pattern p3 = generate(o);
        bool diff = p3.events.size() != p.events.size();
        for (size_t i = 0; i < p.events.size() && !diff && i < p3.events.size(); ++i)
          diff = p.events[i].tick != p3.events[i].tick || p.events[i].vel != p3.events[i].vel;
        CHECK(diff);

        // MIDI bytes
        auto bytes = writeMidi(p);
        CHECK(bytes.size() > 100);
        CHECK(bytes[0] == 'M' && bytes[1] == 'T' && bytes[2] == 'h' && bytes[3] == 'd');
        CHECK(bytes[8] == 0 && bytes[9] == 1);            // format 1
        int ntrks = (bytes[10] << 8) | bytes[11];
        CHECK(ntrks >= 3);                                 // conductor + drums + ...
        int div = (bytes[12] << 8) | bytes[13];
        CHECK(div == kPPQ);
      }
    }
  }

  // bars clamping + bpm override
  GenOptions o;
  o.bars = 1000;
  Pattern big = generate(o);
  CHECK(big.bars == 32);
  o.bars = -5;
  Pattern tiny = generate(o);
  CHECK(tiny.bars == 1);
  o.bars = 4;
  o.bpm = 123.0;
  Pattern bp = generate(o);
  CHECK(bp.bpm == 123.0);

  // unknown style falls back
  o.styleId = "definitely-not-a-style";
  Pattern fb = generate(o);
  CHECK(!fb.styleId.empty());

  std::printf("OK: %d checks, %d notes generated across all styles/keys\n",
              g_checks, noteCount);
  return 0;
}
