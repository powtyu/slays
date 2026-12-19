#include "slays/engine.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

const char* kUsage =
    "slays-cli — генератор MIDI в стилях 2K26\n"
    "\n"
    "Использование:\n"
    "  slays-cli --style <id> --root <нота> --scale <гамма> [опции]\n"
    "\n"
    "Опции:\n"
    "  --style <id>     стиль (см. --list-styles), по умолчанию trendy2k26\n"
    "  --root <нота>    тоника: C C# D D# E F F# G G# A A# B (или Db, Bb...)\n"
    "  --scale <id>     гамма (см. --list-scales), по умолчанию minor\n"
    "  --bars <n>       длина в барах, 1..32 (по умолчанию 4)\n"
    "  --bpm <x>        темп (по умолчанию — темп стиля)\n"
    "  --seed <n>       зерно рандома (по умолчанию 24301)\n"
    "  --out <файл>     путь к .mid (по умолчанию out.mid)\n"
    "  --list-styles    список стилей\n"
    "  --list-scales    список гамм\n"
    "  --help           эта справка\n";

bool parseRoot(const std::string& s, int& out) {
  static const char* names[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                  "F#", "G",  "G#", "A",  "A#", "B"};
  static const char* flats[12] = {"C",  "Db", "D",  "Eb", "E",  "F",
                                  "Gb", "G",  "Ab", "A",  "Bb", "B"};
  for (int i = 0; i < 12; ++i) {
    if (s == names[i] || s == flats[i]) {
      out = i;
      return true;
    }
    // tolerate lowercase
    std::string up = s;
    for (auto& c : up) c = static_cast<char>(::toupper(c));
    if (up == names[i] || up == flats[i]) {
      out = i;
      return true;
    }
  }
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  std::string styleId = "trendy2k26";
  std::string scaleId = "minor";
  std::string outPath = "out.mid";
  std::string rootStr = "A";
  int bars = 4;
  double bpm = 0;
  std::uint64_t seed = 0x5EED;

  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto next = [&](const char* opt) -> const char* {
      if (i + 1 >= argc) {
        std::cerr << "нет значения для " << opt << "\n";
        std::exit(2);
      }
      return argv[++i];
    };
    if (a == "--help" || a == "-h") {
      std::cout << kUsage;
      return 0;
    } else if (a == "--list-styles") {
      for (const auto& s : slays::allStyles())
        std::cout << "  " << s.id << "\t" << s.label << "\n";
      return 0;
    } else if (a == "--list-scales") {
      for (int i = 0; i < slays::scaleCount(); ++i)
        std::cout << "  " << slays::scaleInfo(static_cast<slays::ScaleType>(i)).id
                  << "\t" << slays::scaleInfo(static_cast<slays::ScaleType>(i)).label
                  << "\n";
      return 0;
    } else if (a == "--style") {
      styleId = next("--style");
    } else if (a == "--root") {
      rootStr = next("--root");
    } else if (a == "--scale") {
      scaleId = next("--scale");
    } else if (a == "--bars") {
      bars = std::atoi(next("--bars"));
    } else if (a == "--bpm") {
      bpm = std::atof(next("--bpm"));
    } else if (a == "--seed") {
      seed = std::strtoull(next("--seed"), nullptr, 10);
    } else if (a == "--out") {
      outPath = next("--out");
    } else {
      std::cerr << "неизвестная опция: " << a << "\n" << kUsage;
      return 2;
    }
  }

  int root = 9;
  if (!parseRoot(rootStr, root)) {
    std::cerr << "не удалось распознать тон: " << rootStr << "\n";
    return 2;
  }

  slays::ScaleType scale = slays::ScaleType::Minor;
  bool found = false;
  for (int i = 0; i < slays::scaleCount(); ++i) {
    auto st = static_cast<slays::ScaleType>(i);
    if (slays::scaleInfo(st).id == scaleId) {
      scale = st;
      found = true;
      break;
    }
  }
  if (!found) {
    std::cerr << "неизвестная гамма: " << scaleId << " (см. --list-scales)\n";
    return 2;
  }
  if (slays::styleIndexById(styleId) < 0) {
    std::cerr << "неизвестный стиль: " << styleId << " (см. --list-styles)\n";
    return 2;
  }

  slays::GenOptions opts;
  opts.styleId = styleId;
  opts.key = slays::Key{root, scale};
  opts.bars = bars;
  opts.bpm = bpm;
  opts.seed = seed;

  slays::Pattern p = slays::generate(opts);
  std::string err;
  if (!slays::saveMidi(p, outPath, &err)) {
    std::cerr << "ошибка: " << err << "\n";
    return 1;
  }

  std::cout << "OK: " << p.styleLabel << " | " << rootStr << " "
            << slays::scaleInfo(scale).label << " | " << p.bars << " бар(ов) | "
            << p.bpm << " BPM | " << p.events.size() << " нот -> " << outPath
            << "\n";
  return 0;
}
