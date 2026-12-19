#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace {

const juce::Colour kBg(0xFF101014);
const juce::Colour kAccent(0xFFC8FF32);
const juce::Colour kMuted(0xFF8A8A96);
const juce::Colour kPanel(0xFF17171D);

const char* kRootNames[12] = {"C", "C#", "D",  "D#", "E",  "F",
                              "F#", "G", "G#", "A",  "A#", "B"};
const int kBarsValues[] = {1, 2, 4, 8, 16, 32};
const char* kBarsLabels[] = {"1 бар", "2 бара", "4 бара",
                             "8 баров", "16 баров", "32 бара"};

juce::String seedString(std::uint64_t s) {
  return juce::String(static_cast<juce::int64>(s & 0xFFFFFFFFull));
}

}  // namespace

// ---------------------------------------------------------------------------
// PianoRollComponent
// ---------------------------------------------------------------------------

void PianoRollComponent::paint(juce::Graphics& g) {
  g.fillAll(kPanel);

  if (!pattern || pattern->events.empty()) {
    g.setColour(kMuted);
    g.setFont(juce::Font(14.0f));
    g.drawText("Паттерна нет — нажми «СГЕНЕРИРОВАТЬ»", getLocalBounds(),
               juce::Justification::centred);
    return;
  }

  const auto& evs = pattern->events;
  const int totalTicks = pattern->bars * slays::kBarTicks;

  int minNote = 127, maxNote = 0;
  for (const auto& e : evs) {
    minNote = std::min(minNote, e.note);
    maxNote = std::max(maxNote, e.note);
  }
  minNote = std::max(0, minNote - 3);
  maxNote = std::min(127, maxNote + 3);
  int range = maxNote - minNote + 1;
  if (range < 12) {
    int center = (minNote + maxNote) / 2;
    minNote = std::max(0, center - 6);
    maxNote = std::min(127, minNote + 11);
    range = maxNote - minNote + 1;
  }

  const int labelW = 30;
  const int w = getWidth() - labelW;
  const int h = getHeight();

  // grid
  const int beatTicks = slays::kPPQ;
  for (int t = 0; t <= totalTicks; t += beatTicks) {
    bool isBar = (t % slays::kBarTicks) == 0;
    int x = labelW + t * w / totalTicks;
    g.setColour(isBar ? juce::Colour(0xFF2E2E38) : juce::Colour(0xFF202028));
    g.drawVerticalLine(x, 0.0f, (float)h);
  }
  // octave lines
  for (int n = 0; n <= 127; n += 12) {
    if (n < minNote || n > maxNote) continue;
    float y = (float)(h - (n - minNote) * h / range);
    g.setColour(juce::Colour(0xFF24242E));
    g.drawHorizontalLine((int)y, (float)labelW, (float)getWidth());
    g.setColour(kMuted);
    g.setFont(juce::Font(10.0f));
    g.drawText("C" + juce::String(n / 12 - 1), 0, (int)y - 12, labelW - 4, 12,
               juce::Justification::centredRight);
  }

  // notes
  for (const auto& e : evs) {
    juce::Colour col;
    switch (e.track) {
      case slays::Track::Drums: col = juce::Colour(0xFFFF4D6D); break;
      case slays::Track::Bass:  col = juce::Colour(0xFF4DFF88); break;
      case slays::Track::Chords: col = juce::Colour(0xFF4D9DFF); break;
      case slays::Track::Lead:  col = juce::Colour(0xFFFFE14D); break;
    }
    float alpha = 0.35f + 0.6f * ((float)e.vel / 127.0f);
    g.setColour(col.withAlpha(alpha));

    int x = labelW + e.tick * w / totalTicks;
    int bw = std::max(2, e.dur * w / totalTicks - 1);
    float y = (float)(h - (e.note - minNote + 1) * h / range);
    float bh = std::max(3.0f, (float)h / range - 1.0f);
    g.fillRect((float)x, y + 1.0f, (float)bw, bh);
  }
}

// ---------------------------------------------------------------------------
// SlaysGenEditor
// ---------------------------------------------------------------------------

SlaysGenEditor::SlaysGenEditor(SlaysGenAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p) {
  const auto st = proc.getState();

  // --- style ---
  const auto styles = slays::allStyles();
  juce::StringArray styleNames;
  for (const auto& s : styles) styleNames.add(s.label);
  styleBox.addItemList(styleNames, 1);
  styleBox.setSelectedItemIndex(
      juce::jlimit(0, (int)styles.size() - 1, st.style),
      juce::dontSendNotification);
  styleBox.onChange = [this, styles]() {
    auto s = proc.getState();
    s.style = styleBox.getSelectedItemIndex();
    // switch BPM to the style's recommended tempo
    const auto& defs = styles;
    if (s.style >= 0 && s.style < (int)defs.size()) {
      s.bpm = defs[(size_t)s.style].bpm;
      bpmSlider.setValue(s.bpm, juce::dontSendNotification);
    }
    proc.setState(s);
    proc.regenerate();
    refreshFromProcessor();
  };
  addAndMakeVisible(styleBox);

  // --- root (тон) ---
  for (int i = 0; i < 12; ++i) rootBox.addItem(kRootNames[i], i + 1);
  rootBox.setSelectedItemIndex(juce::jlimit(0, 11, st.root),
                               juce::dontSendNotification);
  rootBox.onChange = [this]() {
    auto s = proc.getState();
    s.root = rootBox.getSelectedItemIndex();
    proc.setState(s);
    proc.regenerate();
    refreshFromProcessor();
  };
  addAndMakeVisible(rootBox);

  // --- scale (гамма) ---
  for (int i = 0; i < slays::scaleCount(); ++i)
    scaleBox.addItem(slays::scaleInfo(static_cast<slays::ScaleType>(i)).label,
                     i + 1);
  scaleBox.setSelectedItemIndex(juce::jlimit(0, slays::scaleCount() - 1, st.scale),
                                juce::dontSendNotification);
  scaleBox.onChange = [this]() {
    auto s = proc.getState();
    s.scale = scaleBox.getSelectedItemIndex();
    proc.setState(s);
    proc.regenerate();
    refreshFromProcessor();
  };
  addAndMakeVisible(scaleBox);

  // --- bars ---
  int barsIdx = 2;
  for (int i = 0; i < 6; ++i)
    if (kBarsValues[i] == st.bars) barsIdx = i;
  for (int i = 0; i < 6; ++i) barsBox.addItem(kBarsLabels[i], i + 1);
  barsBox.setSelectedItemIndex(barsIdx, juce::dontSendNotification);
  barsBox.onChange = [this]() {
    auto s = proc.getState();
    int i = barsBox.getSelectedItemIndex();
    if (i >= 0 && i < 6) s.bars = kBarsValues[i];
    proc.setState(s);
    proc.regenerate();
    refreshFromProcessor();
  };
  addAndMakeVisible(barsBox);

  // --- bpm ---
  bpmSlider.setRange(60.0, 220.0, 1.0);
  bpmSlider.setValue(st.bpm > 0 ? st.bpm : 140.0, juce::dontSendNotification);
  bpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
  bpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 22);
  bpmSlider.onValueChange = [this]() {
    auto s = proc.getState();
    s.bpm = bpmSlider.getValue();
    proc.setState(s);
    proc.regenerate();
    refreshFromProcessor();
  };
  addAndMakeVisible(bpmSlider);

  // --- buttons ---
  genBtn.setColour(juce::TextButton::buttonColourId, kAccent);
  genBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFF101014));
  genBtn.onClick = [this]() { randomizeSeed(); };
  addAndMakeVisible(genBtn);

  exportBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF26262F));
  exportBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
  exportBtn.onClick = [this]() {
    chooser = std::make_unique<juce::FileChooser>(
        "Сохранить MIDI-файл",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
            .getChildFile("slaysgen.mid"),
        "*.mid");
    chooser->launchAsync(
        juce::FileBrowserComponent::saveMode |
            juce::FileBrowserComponent::warnAboutOverwriting,
        [this](const juce::FileChooser& fc) {
          auto file = fc.getResult();
          if (file == juce::File()) return;
          juce::String err;
          if (proc.exportMidi(file, err)) {
            refreshFromProcessor();
            status.setText("Сохранено: " + file.getFullPathName(),
                           juce::dontSendNotification);
            status.setColour(juce::Label::textColourId, kAccent);
          } else {
            status.setText("Ошибка сохранения: " + err,
                          juce::dontSendNotification);
            status.setColour(juce::Label::textColourId,
                             juce::Colour(0xFFFF6B6B));
          }
        });
  };
  addAndMakeVisible(exportBtn);

  // --- status ---
  status.setJustificationType(juce::Justification::centredLeft);
  status.setFont(juce::Font(13.0f));
  addAndMakeVisible(status);

  addAndMakeVisible(roll);

  setSize(720, 480);
  refreshFromProcessor();
}

void SlaysGenEditor::randomizeSeed() {
  auto s = proc.getState();
  s.seed = static_cast<std::uint64_t>(
      juce::Random::getSystemRandom().nextInt64() & 0x7FFFFFFF);
  proc.setState(s);
  proc.regenerate();
  refreshFromProcessor();
}

juce::String SlaysGenEditor::statusText() const {
  auto pat = proc.getPattern();
  if (!pat) return "нет паттерна";
  auto st = proc.getState();
  int root = juce::jlimit(0, 11, st.root);
  int scale = juce::jlimit(0, slays::scaleCount() - 1, st.scale);
  return juce::String(pat->styleLabel.c_str()) + "  ·  " + kRootNames[root] + " " +
         slays::scaleInfo(static_cast<slays::ScaleType>(scale)).label + "  ·  " +
         juce::String(pat->bars) + " бар(ов)  ·  " +
         juce::String(pat->bpm, 0) + " BPM  ·  " +
         juce::String((int)pat->events.size()) + " нот  ·  seed " +
         seedString(st.seed);
}

void SlaysGenEditor::refreshFromProcessor() {
  roll.setPattern(proc.getPattern());
  status.setText(statusText(), juce::dontSendNotification);
  status.setColour(juce::Label::textColourId, juce::Colour(0xFFB9B9C6));
  repaint();
}

void SlaysGenEditor::paint(juce::Graphics& g) {
  g.fillAll(kBg);

  g.setColour(kAccent);
  g.setFont(juce::Font(28.0f, juce::Font::bold));
  g.drawText("SLAYSGEN", 20, 10, 400, 34, juce::Justification::centredLeft);

  g.setColour(kMuted);
  g.setFont(juce::Font(12.0f));
  g.drawText("2K26 MIDI GENERATOR  ·  стили  ·  тон  ·  экспорт .mid", 20, 44,
             500, 16, juce::Justification::centredLeft);

  g.setFont(juce::Font(11.0f, juce::Font::bold));
  g.setColour(kMuted);
  g.drawText("СТИЛЬ", 20, 68, 252, 14, juce::Justification::centredLeft);
  g.drawText("ТОН", 284, 68, 84, 14, juce::Justification::centredLeft);
  g.drawText("ГАММА", 380, 68, 220, 14, juce::Justification::centredLeft);
  g.drawText("БАРЫ", 20, 124, 96, 14, juce::Justification::centredLeft);
  g.drawText("BPM", 132, 124, 170, 14, juce::Justification::centredLeft);
  g.drawText("ДЛИНА ПАТТЕРНА / ЭКСПОРТ", 20, 184, 300, 14,
             juce::Justification::centredLeft);
}

void SlaysGenEditor::resized() {
  styleBox.setBounds(20, 84, 252, 28);
  rootBox.setBounds(284, 84, 84, 28);
  scaleBox.setBounds(380, 84, 220, 28);

  barsBox.setBounds(20, 140, 96, 28);
  bpmSlider.setBounds(132, 140, 170, 28);

  genBtn.setBounds(20, 200, 190, 32);
  exportBtn.setBounds(222, 200, 190, 32);

  roll.setBounds(20, 246, 680, 200);

  status.setBounds(20, 452, 680, 22);
}
