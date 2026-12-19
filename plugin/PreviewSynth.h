#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// A tiny preview synth: melodic triangle-ish voices + GM drum voices,
// so the generated pattern is audible straight inside the DAW.

class SlaysSynthSound : public juce::SynthesiserSound {
 public:
  explicit SlaysSynthSound(bool drum) : wantDrum(drum) {}

  bool appliesToNote(int) override { return true; }
  bool appliesToChannel(int channel) override {
    return wantDrum ? (channel == 10) : (channel != 10);
  }

 private:
  bool wantDrum;
};

class SlaysSynthVoice : public juce::SynthesiserVoice {
 public:
  bool canPlaySound(juce::SynthesiserSound* sound) override;

  void startNote(int midiNoteNumber, float velocity,
                 juce::SynthesiserSound* soundToPlay,
                 int midiChannel) override;
  void stopNote(float velocity, bool allowTailOff) override;

  void pitchWheelMoved(int) override {}
  void controllerMoved(int, int) override {}

  void renderNextBlock(juce::AudioBuffer<float>& outputBuffer, int startSample,
                       int numSamples) override;

 private:
  enum class Kind {
    Idle,
    Melodic,
    Kick,
    Snare,
    Clap,
    Hat,
    OpenHat,
    Cowbell,
    Crash,
    Tom,
    Rim,
    Noise
  };

  static Kind kindForNote(int note);

  double amplitude() const;

  Kind kind = Kind::Idle;
  bool releasing = false;
  double phase = 0.0;
  double phase2 = 0.0;
  double age = 0.0;
  double releaseAge = 0.0;
  double freq = 440.0;
  float velGain = 1.0f;
  float lastNoise = 0.0f;
  juce::Random random;
};
