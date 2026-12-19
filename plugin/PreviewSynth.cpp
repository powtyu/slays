#include "PreviewSynth.h"

#include <cmath>

namespace {
constexpr double kPi2 = 6.283185307179586;
}

bool SlaysSynthVoice::canPlaySound(juce::SynthesiserSound* sound) {
  return dynamic_cast<SlaysSynthSound*>(sound) != nullptr;
}

SlaysSynthVoice::Kind SlaysSynthVoice::kindForNote(int note) {
  switch (note) {
    case 35:
    case 36:
      return Kind::Kick;
    case 37:
      return Kind::Rim;
    case 38:
    case 40:
      return Kind::Snare;
    case 39:
      return Kind::Clap;
    case 41:
    case 43:
    case 45:
    case 47:
    case 48:
    case 50:
      return Kind::Tom;
    case 42:
    case 44:
      return Kind::Hat;
    case 46:
      return Kind::OpenHat;
    case 49:
    case 57:
      return Kind::Crash;
    case 56:
      return Kind::Cowbell;
    default:
      return Kind::Noise;
  }
}

void SlaysSynthVoice::startNote(int midiNoteNumber, float velocity,
                                juce::SynthesiserSound*, int midiChannel) {
  const bool isDrum = (midiChannel == 10);
  kind = isDrum ? kindForNote(midiNoteNumber) : Kind::Melodic;
  freq = 440.0 * std::pow(2.0, (midiNoteNumber - 69) / 12.0);
  phase = 0.0;
  phase2 = 0.0;
  age = 0.0;
  releaseAge = 0.0;
  releasing = false;
  lastNoise = 0.0f;
  velGain = std::pow(juce::jlimit(0.05f, 1.0f, velocity), 1.3f);
}

void SlaysSynthVoice::stopNote(float, bool allowTailOff) {
  if (allowTailOff) {
    releasing = true;
    releaseAge = 0.0;
  } else {
    clearCurrentNote();
    kind = Kind::Idle;
  }
}

double SlaysSynthVoice::amplitude() const {
  if (kind == Kind::Melodic) {
    const double attack = 0.004;
    double env;
    if (age < attack) {
      env = age / attack;
    } else {
      // exponential decay to sustain
      env = 0.62 + 0.38 * std::exp(-(age - attack) / 0.12);
    }
    if (releasing) env *= std::exp(-releaseAge / 0.035);
    return env;
  }

  // percussive: instant attack, exponential decay (drum specific rates)
  double rate = 30.0;
  switch (kind) {
    case Kind::Kick: rate = 9.0; break;
    case Kind::Snare: rate = 18.0; break;
    case Kind::Clap: rate = 16.0; break;
    case Kind::Hat: rate = 65.0; break;
    case Kind::OpenHat: rate = 9.0; break;
    case Kind::Cowbell: rate = 13.0; break;
    case Kind::Crash: rate = 2.2; break;
    case Kind::Tom: rate = 12.0; break;
    case Kind::Rim: rate = 80.0; break;
    default: rate = 30.0; break;
  }
  double env = std::exp(-age * rate);
  if (age < 0.0015) env *= age / 0.0015;
  if (releasing) env *= std::exp(-releaseAge / 0.03);
  return env;
}

void SlaysSynthVoice::renderNextBlock(juce::AudioBuffer<float>& outputBuffer,
                                      int startSample, int numSamples) {
  if (kind == Kind::Idle || numSamples <= 0) return;
  const double sr = getSampleRate();
  if (sr <= 0.0) return;

  const int channels = outputBuffer.getNumChannels();
  if (channels == 0) return;
  float* left = outputBuffer.getWritePointer(0);
  float* right = channels > 1 ? outputBuffer.getWritePointer(1) : nullptr;

  const double dt = 1.0 / sr;
  const double gain = velGain * (kind == Kind::Melodic ? 0.20f : 0.28f);
  double noise = 0.0;

  for (int i = 0; i < numSamples; ++i) {
    if (kind == Kind::Idle) break;

    double s = 0.0;

    switch (kind) {
      case Kind::Melodic: {
        phase += kPi2 * freq * dt;
        phase2 += kPi2 * freq * 1.006 * dt;
        if (phase > kPi2) phase -= kPi2;
        if (phase2 > kPi2) phase2 -= kPi2;
        s = 0.65 * std::sin(phase) + 0.25 * std::sin(phase2) +
            0.12 * std::sin(phase * 2.0);
        break;
      }
      case Kind::Kick: {
        const double f = 45.0 + 125.0 * std::exp(-age * 28.0);
        phase += kPi2 * f * dt;
        if (phase > kPi2) phase -= kPi2;
        noise = random.nextFloat() * 2.0f - 1.0f;
        s = std::sin(phase) + 0.35 * noise * std::exp(-age * 220.0);
        break;
      }
      case Kind::Snare: {
        noise = random.nextFloat() * 2.0f - 1.0f;
        const double hp = noise - lastNoise;
        lastNoise = static_cast<float>(noise);
        s = 0.55 * std::sin(kPi2 * 185.0 * age) + 0.95 * hp;
        break;
      }
      case Kind::Clap: {
        noise = random.nextFloat() * 2.0f - 1.0f;
        const double hp = noise - lastNoise;
        lastNoise = static_cast<float>(noise);
        double gate;
        if (age < 0.008) gate = 1.0;
        else if (age < 0.016) gate = 0.75;
        else if (age < 0.024) gate = 0.55;
        else gate = std::exp(-(age - 0.024) * 14.0);
        s = hp * gate;
        break;
      }
      case Kind::Hat: {
        noise = random.nextFloat() * 2.0f - 1.0f;
        const double hp = noise - lastNoise;
        lastNoise = static_cast<float>(noise);
        s = hp;
        break;
      }
      case Kind::OpenHat: {
        noise = random.nextFloat() * 2.0f - 1.0f;
        const double hp = noise - lastNoise;
        lastNoise = static_cast<float>(noise);
        s = hp;
        break;
      }
      case Kind::Crash: {
        noise = random.nextFloat() * 2.0f - 1.0f;
        const double hp = noise - lastNoise;
        lastNoise = static_cast<float>(noise);
        s = hp;
        break;
      }
      case Kind::Cowbell: {
        const double a = std::sin(kPi2 * 540.0 * age) > 0.0 ? 1.0 : -1.0;
        const double b = std::sin(kPi2 * 800.0 * age) > 0.0 ? 1.0 : -1.0;
        s = 0.5 * a + 0.5 * b;
        break;
      }
      case Kind::Tom: {
        const double f = 150.0 + 120.0 * std::exp(-age * 25.0);
        phase += kPi2 * f * dt;
        if (phase > kPi2) phase -= kPi2;
        s = std::sin(phase);
        break;
      }
      case Kind::Rim: {
        noise = random.nextFloat() * 2.0f - 1.0f;
        const double hp = noise - lastNoise;
        lastNoise = static_cast<float>(noise);
        s = 0.6 * hp + 0.5 * std::sin(kPi2 * 1700.0 * age);
        break;
      }
      case Kind::Noise: {
        noise = random.nextFloat() * 2.0f - 1.0f;
        s = noise;
        break;
      }
      case Kind::Idle:
        break;
    }

    const double env = amplitude();
    const float v = static_cast<float>(s * env * gain);

    left[startSample + i] += v;
    if (right != nullptr) right[startSample + i] += v;

    age += dt;
    if (releasing) releaseAge += dt;

    // voice cleanup
    if (releasing && releaseAge > 0.25) {
      clearCurrentNote();
      kind = Kind::Idle;
      break;
    }
    if (!releasing && env < 0.0006 && age > 0.05) {
      clearCurrentNote();
      kind = Kind::Idle;
      break;
    }
  }
}
