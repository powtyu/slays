#include "PluginProcessor.h"

#include <cmath>

#include "PluginEditor.h"

SlaysGenAudioProcessor::SlaysGenAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput(
          "Output", juce::AudioChannelSet::stereo(), true)) {
  synth.addSound(new SlaysSynthSound(true));   // channel 10 = drums
  synth.addSound(new SlaysSynthSound(false));  // everything else
  for (int i = 0; i < 24; ++i) synth.addVoice(new SlaysSynthVoice());

  regenerate();
}

void SlaysGenAudioProcessor::prepareToPlay(double sampleRate, int) {
  currentSampleRate = sampleRate > 0 ? sampleRate : 48000.0;
  synth.setCurrentPlaybackSampleRate(currentSampleRate);
  internalPpq = 0.0;
  lastPhase = -1.0;
  pendingOffs.clear();
  sounding.clear();
}

void SlaysGenAudioProcessor::regenerate() {
  const auto styles = slays::allStyles();
  int styleIdx = juce::jlimit(0, static_cast<int>(styles.size()) - 1, state.style);
  int scaleIdx = juce::jlimit(0, slays::scaleCount() - 1, state.scale);

  slays::GenOptions opts;
  opts.styleId = styles[static_cast<size_t>(styleIdx)].id;
  opts.key = slays::Key{juce::jlimit(0, 11, state.root),
                        static_cast<slays::ScaleType>(scaleIdx)};
  opts.bars = juce::jlimit(1, 32, state.bars);
  opts.bpm = state.bpm > 0 ? state.bpm : 0.0;
  opts.seed = state.seed;

  auto pat = std::make_shared<slays::Pattern>(slays::generate(opts));
  {
    const juce::SpinLock::ScopedLockType lock(patternLock);
    patternPtr = pat;
  }
  patternBpm.store(pat->bpm);
  resetFlag.store(true);
}

std::shared_ptr<const slays::Pattern> SlaysGenAudioProcessor::getPattern() const {
  const juce::SpinLock::ScopedLockType lock(patternLock);
  return patternPtr;
}

bool SlaysGenAudioProcessor::exportMidi(const juce::File& file,
                                        juce::String& error) const {
  auto pat = getPattern();
  if (!pat) {
    error = "нет паттерна";
    return false;
  }
  std::string err;
  if (!slays::saveMidi(*pat, file.getFullPathName().toStdString(), &err)) {
    error = juce::String(err.c_str());
    return false;
  }
  return true;
}

void SlaysGenAudioProcessor::flushSounding(juce::MidiBuffer& midi,
                                           int sampleOffset) {
  for (const auto& s : sounding)
    midi.addEvent(juce::MidiMessage::noteOff(s.ch, s.note, (juce::uint8)64),
                  sampleOffset);
  sounding.clear();
}

void SlaysGenAudioProcessor::updateAndTrigger(juce::MidiBuffer& midi,
                                              int numSamples) {
  // --- transport ---
  bool playing = false;
  bool havePpq = false;
  double hostPpq = internalPpq;

  if (auto* head = getPlayHead()) {
    if (auto pos = head->getPosition()) {
      if (auto b = pos->getBpm()) hostBpm = *b;
      if (auto q = pos->getPpqPosition()) {
        hostPpq = *q;
        havePpq = true;
      }
      playing = pos->getIsPlaying();
    }
  }

  const bool sync = playing && havePpq;
  const double bpm = sync ? hostBpm : patternBpm.load();
  const double quartersPerSample = (bpm / 60.0) / currentSampleRate;
  const double inc = quartersPerSample * numSamples;

  double ppqStart;
  if (sync) {
    ppqStart = hostPpq;
    internalPpq = hostPpq + inc;
  } else {
    ppqStart = internalPpq;
    internalPpq += inc;
  }
  const double ppqEnd = ppqStart + inc;

  auto pat = getPattern();
  if (!pat || pat->events.empty() || pat->bars <= 0) {
    flushSounding(midi, 0);
    pendingOffs.clear();
    return;
  }

  const double len = pat->bars * 4.0;  // pattern length in quarter notes

  auto wrapPhase = [&](double q) {
    double p = std::fmod(q, len);
    if (p < 0) p += len;
    return p;
  };
  const double cur = wrapPhase(ppqEnd);

  const bool doReset = resetFlag.exchange(false);
  if (doReset) {
    flushSounding(midi, 0);
    pendingOffs.clear();
    // fresh start: let the very first notes fire; mid-session: resume in place
    lastPhase = (ppqStart < 0.01) ? -1e-9 : cur;
  }

  bool wrapped = false;
  double prev = lastPhase;
  if (prev < -0.5) prev = -1e-9;  // first block after load
  if (cur < prev - 1e-9) {
    wrapped = true;
    if (!doReset) {
      flushSounding(midi, 0);  // cut notes at the loop point
      pendingOffs.clear();
    }
  }
  lastPhase = cur;

  // note-offs that fall inside this block (scheduled from previous blocks)
  for (size_t i = 0; i < pendingOffs.size();) {
    const auto& p = pendingOffs[i];
    if (p.ppq <= ppqEnd) {
      int off = static_cast<int>(std::lround((p.ppq - ppqStart) / quartersPerSample));
      off = juce::jlimit(0, numSamples - 1, off);
      midi.addEvent(juce::MidiMessage::noteOff(p.ch, p.note, (juce::uint8)64), off);
      for (size_t j = 0; j < sounding.size(); ++j) {
        if (sounding[j].note == p.note && sounding[j].ch == p.ch) {
          sounding.erase(sounding.begin() + static_cast<long>(j));
          break;
        }
      }
      pendingOffs.erase(pendingOffs.begin() + static_cast<long>(i));
    } else {
      ++i;
    }
  }

  // windows of phase to trigger: (a, b]
  struct Window {
    double a, b;
  };
  Window wins[2];
  int nWins = 0;
  if (wrapped) {
    wins[nWins++] = {prev, len};
    wins[nWins++] = {-1e-9, cur};
  } else {
    wins[nWins++] = {prev, cur};
  }

  auto sampleOf = [&](double q) {
    int s = static_cast<int>(std::lround((q - ppqStart) / quartersPerSample));
    return juce::jlimit(0, numSamples - 1, s);
  };

  for (const auto& e : pat->events) {
    const double s0 = e.tick / static_cast<double>(slays::kPPQ);
    const double s1 = (e.tick + e.dur) / static_cast<double>(slays::kPPQ);
    const int ch = static_cast<int>(e.track) + 1;  // engine 0-based -> MIDI 1-based

    for (int w = 0; w < nWins; ++w) {
      if (s0 > wins[w].a && s0 <= wins[w].b) {
        midi.addEvent(juce::MidiMessage::noteOn(ch, e.note, (juce::uint8)e.vel),
                      sampleOf(s0));
        sounding.push_back({e.note, ch});
        if (s1 <= ppqEnd) {
          midi.addEvent(juce::MidiMessage::noteOff(ch, e.note, (juce::uint8)64),
                        sampleOf(s1));
        } else {
          pendingOffs.push_back({s1, e.note, ch});
        }
        break;
      }
    }
  }
}

void SlaysGenAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midi) {
  juce::ScopedNoDenormals noDenormals;
  buffer.clear();

  const int n = buffer.getNumSamples();
  if (n > 0) updateAndTrigger(midi, n);

  synth.renderNextBlock(buffer, midi, 0, n);
}

juce::AudioProcessorEditor* SlaysGenAudioProcessor::createEditor() {
  return new SlaysGenEditor(*this);
}

void SlaysGenAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
  auto xml = std::make_unique<juce::XmlElement>("SlaysGen");
  xml->setAttribute("style", state.style);
  xml->setAttribute("root", state.root);
  xml->setAttribute("scale", state.scale);
  xml->setAttribute("bars", state.bars);
  xml->setAttribute("bpm", state.bpm);
  xml->setAttribute("seed", static_cast<double>(state.seed));
  copyXmlToBinary(*xml, destData);
}

void SlaysGenAudioProcessor::setStateInformation(const void* data,
                                                 int sizeInBytes) {
  auto xml = getXmlFromBinary(data, sizeInBytes);
  if (xml == nullptr || !xml->hasTagName("SlaysGen")) return;
  state.style = xml->getIntAttribute("style", state.style);
  state.root = xml->getIntAttribute("root", state.root);
  state.scale = xml->getIntAttribute("scale", state.scale);
  state.bars = xml->getIntAttribute("bars", state.bars);
  state.bpm = xml->getDoubleAttribute("bpm", state.bpm);
  state.seed = static_cast<std::uint64_t>(
      xml->getDoubleAttribute("seed", static_cast<double>(state.seed)));
  regenerate();
}

// JUCE entry point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new SlaysGenAudioProcessor();
}
