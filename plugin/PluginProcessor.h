#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <memory>

#include "PreviewSynth.h"
#include "slays/engine.h"

class SlaysGenAudioProcessor : public juce::AudioProcessor {
 public:
  SlaysGenAudioProcessor();
  ~SlaysGenAudioProcessor() override = default;

  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout&) const override { return true; }
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }

  const juce::String getName() const override { return "SlaysGen"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 0.0; }

  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  // ---- state (message thread only) ----
  struct State {
    int style = 0;
    int root = 9;    // 0 = C
    int scale = 0;   // slays::ScaleType
    int bars = 4;
    double bpm = 140.0;
    std::uint64_t seed = 0x5EED;
  };

  State getState() const { return state; }
  void setState(const State& s) { state = s; }

  // Rebuild the current pattern from `state` (message thread).
  void regenerate();

  // Current immutable pattern (safe to call from any thread).
  std::shared_ptr<const slays::Pattern> getPattern() const;

  // Write the current pattern to a .mid file (message thread).
  bool exportMidi(const juce::File& file, juce::String& error) const;

 private:
  struct PendingOff {
    double ppq;
    int note;
    int ch;
  };
  struct Sounding {
    int note;
    int ch;
  };

  void flushSounding(juce::MidiBuffer& midi, int sampleOffset);
  void updateAndTrigger(juce::MidiBuffer& midi, int numSamples);

  State state;

  juce::Synthesiser synth;

  mutable juce::SpinLock patternLock;
  std::shared_ptr<const slays::Pattern> patternPtr;
  std::atomic<double> patternBpm{140.0};
  std::atomic<bool> resetFlag{true};

  // audio-thread-only playback state
  double currentSampleRate = 48000.0;
  double internalPpq = 0.0;
  double lastPhase = -1.0;
  double hostBpm = 140.0;
  std::vector<PendingOff> pendingOffs;
  std::vector<Sounding> sounding;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlaysGenAudioProcessor)
};
