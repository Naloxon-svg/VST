#include "PluginProcessor.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

void writeLittleEndian(std::ostream& stream, std::uint32_t value,
                       int byteCount) {
  for (int i = 0; i < byteCount; ++i)
    stream.put(static_cast<char>((value >> (8 * i)) & 0xffu));
}

juce::File createTestWaveFile() {
  auto directory =
      juce::File::getSpecialLocation(juce::File::tempDirectory)
          .getChildFile("hadm-plugin-state-tests");
  directory.createDirectory();
  const auto file = directory.getChildFile("restore-sample.wav");
  constexpr std::uint32_t sampleRate = 48000;
  constexpr std::uint32_t frameCount = 1024;
  constexpr std::uint32_t dataBytes = frameCount * 2;
  std::ofstream stream(file.getFullPathName().toStdString(),
                       std::ios::binary | std::ios::trunc);
  stream.write("RIFF", 4);
  writeLittleEndian(stream, 36 + dataBytes, 4);
  stream.write("WAVEfmt ", 8);
  writeLittleEndian(stream, 16, 4);
  writeLittleEndian(stream, 1, 2);
  writeLittleEndian(stream, 1, 2);
  writeLittleEndian(stream, sampleRate, 4);
  writeLittleEndian(stream, sampleRate * 2, 4);
  writeLittleEndian(stream, 2, 2);
  writeLittleEndian(stream, 16, 2);
  stream.write("data", 4);
  writeLittleEndian(stream, dataBytes, 4);
  for (std::uint32_t i = 0; i < frameCount; ++i) {
    const auto sample = static_cast<std::int16_t>(
        std::sin(static_cast<double>(i) * 0.07) * 24000.0);
    writeLittleEndian(stream, static_cast<std::uint16_t>(sample), 2);
  }
  stream.close();
  assert(stream.good());
  return file;
}

void setParameter(HybridAnalogDrumMachineProcessor& processor,
                  const juce::String& id, float value) {
  auto* parameter = processor.parameters.getParameter(id);
  assert(parameter != nullptr);
  parameter->setValueNotifyingHost(
      parameter->getNormalisableRange().convertTo0to1(value));
}

void testDawStateRestoresSamplesPatternsAndParameters() {
  const auto sampleFile = createTestWaveFile();
  HybridAnalogDrumMachineProcessor source;
  assert(source.loadSampleFromFile(hadm::Instrument::Kick, sampleFile));

  hadm::Pattern pattern;
  pattern.length = 32;
  auto& step = pattern.steps[static_cast<std::size_t>(hadm::Instrument::Kick)][7];
  step.velocity = 111;
  step.probability = 67;
  step.ratchet = 3;
  step.microTiming = -5;
  step.accent = true;
  step.flam = true;
  auto& lowerBound =
      pattern.steps[static_cast<std::size_t>(hadm::Instrument::Kick)][0];
  lowerBound.velocity = 1;
  lowerBound.probability = 0;
  lowerBound.ratchet = 1;
  auto& upperBound =
      pattern.steps[static_cast<std::size_t>(hadm::Instrument::Kick)][31];
  upperBound.velocity = 127;
  upperBound.probability = 100;
  upperBound.ratchet = 8;
  upperBound.accent = true;
  upperBound.flam = true;
  source.core().setPattern(3, true, pattern);
  setParameter(source, "patternSlot", 3.0f);
  setParameter(source, "variation", 1.0f);
  setParameter(source, "voice0_engine", 0.0f);
  setParameter(source, "voice0_level", 0.73f);

  juce::MemoryBlock state;
  source.getStateInformation(state);
  assert(state.getSize() > 0);

  HybridAnalogDrumMachineProcessor restored;
  restored.setStateInformation(state.getData(),
                               static_cast<int>(state.getSize()));
  assert(restored.core().hasSample(hadm::Instrument::Kick));
  assert(restored.sampleName(hadm::Instrument::Kick) == "restore-sample.wav");
  const auto restoredStep =
      restored.core().pattern(3, true)
          .steps[static_cast<std::size_t>(hadm::Instrument::Kick)][7];
  assert(restoredStep.velocity == 111);
  assert(restoredStep.probability == 67);
  assert(restoredStep.ratchet == 3);
  assert(restoredStep.microTiming == -5);
  assert(restoredStep.accent);
  assert(restoredStep.flam);
  const auto restoredLower =
      restored.core().pattern(3, true)
          .steps[static_cast<std::size_t>(hadm::Instrument::Kick)][0];
  assert(restoredLower.velocity == 1);
  assert(restoredLower.probability == 0);
  assert(restoredLower.ratchet == 1);
  assert(!restoredLower.accent);
  assert(!restoredLower.flam);
  const auto restoredUpper =
      restored.core().pattern(3, true)
          .steps[static_cast<std::size_t>(hadm::Instrument::Kick)][31];
  assert(restoredUpper.velocity == 127);
  assert(restoredUpper.probability == 100);
  assert(restoredUpper.ratchet == 8);
  assert(restoredUpper.accent);
  assert(restoredUpper.flam);
  assert(std::abs(restored.parameters.getRawParameterValue("voice0_level")
                      ->load() -
                  0.73f) < 0.01f);

  restored.prepareToPlay(48000.0, 512);
  juce::AudioBuffer<float> audio(2, 512);
  juce::MidiBuffer midi;
  midi.addEvent(juce::MidiMessage::noteOn(1, 36, 1.0f), 0);
  restored.processBlock(audio, midi);
  float peak = 0.0f;
  for (int i = 0; i < audio.getNumSamples(); ++i)
    peak = std::max(peak, std::abs(audio.getSample(0, i)));
  assert(peak > 0.01f);

  sampleFile.deleteFile();
}

void testFactoryBanksAndPerEngineUserSampleState() {
  HybridAnalogDrumMachineProcessor source;
  for (std::size_t instrument = 0; instrument < hadm::kInstrumentCount;
       ++instrument) {
    const auto voice = static_cast<hadm::Instrument>(instrument);
    assert(source.core().hasSample(voice, hadm::Engine::PCM707));
    assert(source.core().hasSample(voice, hadm::Engine::Sampled808));
    assert(source.sampleName(voice, hadm::Engine::PCM707).startsWith("TR-707"));
    assert(source.sampleName(voice, hadm::Engine::Sampled808)
               .startsWith("TR-808"));
  }
  assert(source.core().hasSample(hadm::Instrument::ClosedHat,
                                 hadm::Engine::Hybrid909));
  assert(source.core().hasSample(hadm::Instrument::Crash,
                                 hadm::Engine::Hybrid909));
  assert(source.core().hasSample(hadm::Instrument::Kick,
                                 hadm::Engine::Sampled909));
  assert(source.sampleName(hadm::Instrument::Kick, hadm::Engine::Sampled909)
             .startsWith("TR-909"));
  assert(!source.core().hasSample(hadm::Instrument::Kick,
                                  hadm::Engine::Analog808));

  const auto sampleFile = createTestWaveFile();
  assert(source.loadSampleFromFile(hadm::Instrument::Kick,
                                   hadm::Engine::Sampled808, sampleFile));
  assert(source.core().hasUserSample(hadm::Instrument::Kick,
                                     hadm::Engine::Sampled808));
  assert(!source.core().hasUserSample(hadm::Instrument::Kick,
                                      hadm::Engine::PCM707));
  assert(source.sampleName(hadm::Instrument::Kick, hadm::Engine::Sampled808) ==
         "restore-sample.wav");

  juce::MemoryBlock state;
  source.getStateInformation(state);
  HybridAnalogDrumMachineProcessor restored;
  restored.setStateInformation(state.getData(),
                               static_cast<int>(state.getSize()));
  assert(restored.core().hasUserSample(hadm::Instrument::Kick,
                                       hadm::Engine::Sampled808));
  assert(restored.sampleName(hadm::Instrument::Kick,
                             hadm::Engine::Sampled808) ==
         "restore-sample.wav");
  assert(!restored.core().hasUserSample(hadm::Instrument::Kick,
                                        hadm::Engine::PCM707));
  assert(restored.core().hasSample(hadm::Instrument::Kick,
                                   hadm::Engine::PCM707));
  assert(restored.sampleName(hadm::Instrument::Kick,
                             hadm::Engine::PCM707) == "TR-707 Kick");
  sampleFile.deleteFile();
}

void testPresetKitAndPatternFiles() {
  const auto sampleFile = createTestWaveFile();
  const auto directory = sampleFile.getParentDirectory();
  const auto presetFile = directory.getChildFile("user.hadmpreset");
  const auto kitFile = directory.getChildFile("kit.hadmkit");
  const auto patternFile = directory.getChildFile("pattern.hadmpat");

  HybridAnalogDrumMachineProcessor source;
  assert(source.loadSampleFromFile(hadm::Instrument::Snare, sampleFile));
  setParameter(source, "voice1_level", 0.42f);
  hadm::Pattern pattern;
  pattern.steps[static_cast<std::size_t>(hadm::Instrument::Snare)][2].velocity =
      101;
  source.core().setPattern(2, false, pattern);
  setParameter(source, "patternSlot", 2.0f);
  assert(source.saveUserPreset(presetFile));
  assert(source.saveDrumKit(kitFile));
  assert(source.savePatternPreset(patternFile));

  HybridAnalogDrumMachineProcessor fullPreset;
  assert(fullPreset.loadUserPreset(presetFile));
  assert(fullPreset.core().hasSample(hadm::Instrument::Snare));
  assert(fullPreset.core().pattern(2, false)
             .steps[static_cast<std::size_t>(hadm::Instrument::Snare)][2]
             .velocity == 101);

  HybridAnalogDrumMachineProcessor kit;
  assert(kit.loadDrumKit(kitFile));
  assert(kit.core().hasSample(hadm::Instrument::Snare));
  assert(std::abs(kit.parameters.getRawParameterValue("voice1_level")->load() -
                  0.42f) < 0.01f);

  HybridAnalogDrumMachineProcessor patternPreset;
  assert(patternPreset.loadPatternPreset(patternFile));
  assert(std::abs(patternPreset.parameters.getRawParameterValue("patternSlot")
                      ->load() -
                  2.0f) < 0.01f);
  assert(patternPreset.core().pattern(2, false)
             .steps[static_cast<std::size_t>(hadm::Instrument::Snare)][2]
             .velocity == 101);

  presetFile.deleteFile();
  kitFile.deleteFile();
  patternFile.deleteFile();
  sampleFile.deleteFile();
}

} // namespace

int main() {
  testDawStateRestoresSamplesPatternsAndParameters();
  testFactoryBanksAndPerEngineUserSampleState();
  testPresetKitAndPatternFiles();
  std::cout << "Plugin state restore tests passed\n";
}
