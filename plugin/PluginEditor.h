#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

#include "PluginProcessor.h"

// ---------------------------------------------------------------------------
// Piano-roll preview widget
// ---------------------------------------------------------------------------

class PianoRollComponent : public juce::Component {
 public:
  void setPattern(std::shared_ptr<const slays::Pattern> p) {
    pattern = std::move(p);
    repaint();
  }

  void paint(juce::Graphics& g) override;

 private:
  std::shared_ptr<const slays::Pattern> pattern;
};

// ---------------------------------------------------------------------------
// Editor
// ---------------------------------------------------------------------------

class SlaysGenEditor : public juce::AudioProcessorEditor {
 public:
  explicit SlaysGenEditor(SlaysGenAudioProcessor&);
  ~SlaysGenEditor() override = default;

  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  void refreshFromProcessor();
  void randomizeSeed();
  juce::String statusText() const;

  SlaysGenAudioProcessor& proc;

  juce::ComboBox styleBox, rootBox, scaleBox, barsBox;
  juce::Slider bpmSlider;
  juce::TextButton genBtn{"СГЕНЕРИРОВАТЬ"}, exportBtn{"ЭКСПОРТ .MID"};
  juce::Label status;
  PianoRollComponent roll;
  std::unique_ptr<juce::FileChooser> chooser;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlaysGenEditor)
};
