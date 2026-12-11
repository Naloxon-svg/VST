#include "DrumMachineCore.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

namespace {

float peak(const std::vector<float>& values) {
  float result = 0.0f;
  for (float value : values)
    result = std::max(result, std::abs(value));
  return result;
}

void testInstrumentTriggerProducesAudio() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  core.trigger(hadm::Instrument::Kick, 1.0f, true);
  std::vector<float> left(2048), right(2048);
  core.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(peak(left) > 0.01f);
  assert(peak(right) > 0.01f);
}

void testPatternPackingAndPersistenceSurface() {
  hadm::DrumMachineCore core;
  hadm::Step step;
  step.velocity = 103;
  step.probability = 72;
  step.ratchet = 4;
  step.microTiming = -7;
  step.accent = true;
  step.flam = true;
  core.setStep(hadm::Instrument::Snare, 31, step);
  const auto restored = core.pattern().steps[
      static_cast<std::size_t>(hadm::Instrument::Snare)][31];
  assert(restored.velocity == 103);
  assert(restored.probability == 72);
  assert(restored.ratchet == 4);
  assert(restored.microTiming == -7);
  assert(restored.accent);
  assert(restored.flam);

  hadm::Step lowerBound;
  lowerBound.velocity = 1;
  lowerBound.probability = 0;
  lowerBound.ratchet = 1;
  core.setStep(2, false, hadm::Instrument::Kick, 0, lowerBound);
  hadm::Step upperBound;
  upperBound.velocity = 127;
  upperBound.probability = 100;
  upperBound.ratchet = 8;
  upperBound.accent = true;
  upperBound.flam = true;
  core.setStep(2, true, hadm::Instrument::Kick, 63, upperBound);

  const auto restoredLower =
      core.pattern(2, false)
          .steps[static_cast<std::size_t>(hadm::Instrument::Kick)][0];
  const auto restoredUpper =
      core.pattern(2, true)
          .steps[static_cast<std::size_t>(hadm::Instrument::Kick)][63];
  assert(restoredLower.velocity == 1);
  assert(restoredLower.probability == 0);
  assert(restoredLower.ratchet == 1);
  assert(!restoredLower.accent);
  assert(!restoredLower.flam);
  assert(restoredUpper.velocity == 127);
  assert(restoredUpper.probability == 100);
  assert(restoredUpper.ratchet == 8);
  assert(restoredUpper.accent);
  assert(restoredUpper.flam);
  assert(core.pattern(2, false)
             .steps[static_cast<std::size_t>(hadm::Instrument::Kick)][63]
             .velocity == 0);
}

void testPcmPlaybackAndOffset() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  hadm::VoiceParameters parameters;
  parameters.engineMask = 1u << static_cast<unsigned>(hadm::Engine::PCM707);
  parameters.startOffset = 0.25f;
  core.setVoiceParameters(hadm::Instrument::Kick, parameters);
  std::vector<float> sample(4096);
  for (std::size_t i = 0; i < sample.size(); ++i)
    sample[i] = std::sin(static_cast<float>(i) * 0.07f) * 0.6f;
  core.loadSample(hadm::Instrument::Kick, std::move(sample));
  assert(core.hasSample(hadm::Instrument::Kick));
  core.trigger(hadm::Instrument::Kick, 1.0f);
  std::vector<float> left(512), right(512);
  core.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(peak(left) > 0.01f);
}

void testEngineSpecificSampleBanks() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  core.loadFactorySample(hadm::Instrument::Kick, hadm::Engine::PCM707,
                         std::vector<float>(4096, 0.2f), 44100.0);
  core.loadFactorySample(hadm::Instrument::Kick, hadm::Engine::Sampled808,
                         std::vector<float>(4096, 0.5f), 44100.0);
  assert(core.hasSample(hadm::Instrument::Kick, hadm::Engine::PCM707));
  assert(core.hasSample(hadm::Instrument::Kick, hadm::Engine::Sampled808));
  assert(!core.hasSample(hadm::Instrument::Kick, hadm::Engine::Analog808));
  assert(core.copySampleData(hadm::Instrument::Kick, hadm::Engine::PCM707)[0] ==
         0.2f);
  assert(core.copySampleData(hadm::Instrument::Kick,
                             hadm::Engine::Sampled808)[0] == 0.5f);

  hadm::VoiceParameters parameters;
  parameters.engineMask =
      1u << static_cast<unsigned>(hadm::Engine::Sampled808);
  core.setVoiceParameters(hadm::Instrument::Kick, parameters);
  core.trigger(hadm::Instrument::Kick, 1.0f);
  std::vector<float> left(512), right(512);
  core.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(peak(left) > 0.01f);
}

void testSixteenthNoteSequencerTiming() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  hadm::Step kick;
  kick.velocity = 127;
  core.setStep(hadm::Instrument::Kick, 0, kick);
  core.setStep(hadm::Instrument::Kick, 1, kick);
  core.setRunning(true);
  std::vector<float> left(6000), right(6000);
  core.render(left.data(), right.data(), 6000);
  assert(core.currentStep() == 1);
  assert(core.triggerCount() == 1);
  core.render(left.data(), right.data(), 1);
  assert(core.triggerCount() >= 2);
  core.setRunning(false);
}

void testSwingAndPatternLengthBounds() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  core.setPatternLength(32);
  assert(core.patternLength() == 32);
  core.setPatternLength(48);
  assert(core.patternLength() == 32);
  core.setSwing(0.5f);
  core.setRunning(true);
  std::vector<float> left(3000), right(3000);
  core.render(left.data(), right.data(), 3000);
  assert(core.currentStep() == 1);
}

void testSampleRateAndParameterClamping() {
  hadm::DrumMachineCore core;
  core.prepare(192000.0);
  core.setTempo(999.0f);
  core.setSwing(-2.0f);
  assert(std::abs(core.tempo() - 300.0f) < 0.001f);
  assert(std::abs(core.swing()) < 0.001f);
}

void testEveryVoiceAndEngineRemainsFinite() {
  for (std::size_t instrument = 0; instrument < hadm::kInstrumentCount;
       ++instrument) {
    for (std::size_t engine = 0; engine < hadm::kEngineCount; ++engine) {
      hadm::DrumMachineCore core;
      core.prepare(96000.0);
      hadm::VoiceParameters parameters;
      parameters.engineMask = static_cast<std::uint8_t>(1u << engine);
      core.setVoiceParameters(static_cast<hadm::Instrument>(instrument),
                              parameters);
      core.trigger(static_cast<hadm::Instrument>(instrument), 0.85f, true);
      std::vector<float> left(512), right(512);
      core.render(left.data(), right.data(), 512);
      assert(peak(left) > 0.0001f);
      assert(peak(right) > 0.0001f);
      for (float value : left)
        assert(std::isfinite(value));
      for (float value : right)
        assert(std::isfinite(value));
    }
  }
}

void testMuteAndSoloRouting() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  hadm::VoiceParameters kick;
  kick.mute = true;
  core.setVoiceParameters(hadm::Instrument::Kick, kick);
  core.trigger(hadm::Instrument::Kick, 1.0f);
  assert(core.triggerCount() == 0);

  kick.mute = false;
  kick.solo = true;
  core.setVoiceParameters(hadm::Instrument::Kick, kick);
  hadm::VoiceParameters snare;
  core.setVoiceParameters(hadm::Instrument::Snare, snare);
  core.trigger(hadm::Instrument::Snare, 1.0f);
  assert(core.triggerCount() == 0);
}

void testRatchetCountAndProbabilityGate() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  hadm::Step step;
  step.velocity = 100;
  step.ratchet = 4;
  core.setStep(hadm::Instrument::Kick, 0, step);
  core.setRunning(true);
  std::vector<float> left(6000), right(6000);
  core.render(left.data(), right.data(), 6000);
  assert(core.triggerCount() == 4);

  core.reset();
  step.probability = 0;
  core.setStep(hadm::Instrument::Kick, 0, step);
  core.setRunning(true);
  core.render(left.data(), right.data(), 1);
  assert(core.triggerCount() == 0);
}

void testPositiveAndNegativeMicrotiming() {
  hadm::DrumMachineCore positive;
  positive.prepare(48000.0);
  hadm::Step early;
  early.velocity = 100;
  early.microTiming = 24;
  positive.setStep(hadm::Instrument::Kick, 0, early);
  positive.setRunning(true);
  std::vector<float> left(12000), right(12000);
  positive.render(left.data(), right.data(), 1500);
  assert(positive.triggerCount() == 0);
  positive.render(left.data(), right.data(), 1);
  assert(positive.triggerCount() == 1);

  hadm::DrumMachineCore negative;
  negative.prepare(48000.0);
  hadm::Step lateStep;
  lateStep.velocity = 100;
  lateStep.microTiming = -24;
  negative.setStep(hadm::Instrument::Kick, 1, lateStep);
  negative.setRunning(true);
  negative.render(left.data(), right.data(), 4500);
  assert(negative.currentStep() == 0);
  assert(negative.triggerCount() == 0);
  negative.render(left.data(), right.data(), 1);
  assert(negative.triggerCount() == 1);
}

void testPatternVariationsChainingAndSongMode() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  hadm::Pattern first;
  first.steps[static_cast<std::size_t>(hadm::Instrument::Kick)][0].velocity =
      110;
  core.setPattern(0, false, first);
  hadm::Pattern second;
  second.steps[static_cast<std::size_t>(hadm::Instrument::Snare)][0].velocity =
      100;
  core.setPattern(1, false, second);
  hadm::Pattern variation;
  variation.steps[static_cast<std::size_t>(hadm::Instrument::Clap)][2].velocity =
      90;
  core.setPattern(0, true, variation);
  assert(core.pattern(0, true)
             .steps[static_cast<std::size_t>(hadm::Instrument::Clap)][2]
             .velocity == 90);
  assert(core.pattern(0, false)
             .steps[static_cast<std::size_t>(hadm::Instrument::Kick)][0]
             .velocity == 110);

  core.setPatternSlot(0);
  core.setChainLength(2);
  core.setSongMode(true);
  core.setRunning(true);
  std::vector<float> left(192000), right(192000);
  core.render(left.data(), right.data(), 16 * 6000);
  assert(core.patternSlot() == 1);
  assert(core.triggerCount() == 1);
  core.render(left.data(), right.data(), 1);
  assert(core.triggerCount() == 2);
  core.render(left.data(), right.data(), 2 * 16 * 6000 - 16 * 6000 - 1);
  assert(!core.isRunning());
  core.setRunning(false);
  core.setRunning(true);
  assert(core.patternSlot() == 0);
}

void testCustomArrangementLoopsAndFinishesInOrder() {
  hadm::DrumMachineCore chain;
  chain.prepare(48000.0);
  chain.setArrangementPattern(0, 3);
  chain.setArrangementPattern(1, 1);
  chain.setArrangementPattern(2, 6);
  chain.setArrangementPattern(3, 5);
  chain.setChainLength(4);
  chain.setPatternSlot(0);
  chain.setRunning(true);
  assert(chain.patternSlot() == 3);

  std::vector<float> left(16 * 6000), right(16 * 6000);
  chain.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(chain.patternSlot() == 1);
  chain.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(chain.patternSlot() == 6);
  chain.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(chain.patternSlot() == 5);
  chain.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(chain.patternSlot() == 3);
  assert(chain.isRunning());

  hadm::DrumMachineCore song;
  song.prepare(48000.0);
  song.setArrangementPattern(0, 3);
  song.setArrangementPattern(1, 1);
  song.setArrangementPattern(2, 6);
  song.setArrangementPattern(3, 5);
  song.setChainLength(4);
  song.setSongMode(true);
  song.setRunning(true);
  assert(song.patternSlot() == 3);
  for (const auto expected : {1, 6, 5}) {
    song.render(left.data(), right.data(), static_cast<int>(left.size()));
    assert(song.patternSlot() == expected);
  }
  song.render(left.data(), right.data(), static_cast<int>(left.size()));
  assert(song.patternSlot() == 5);
  assert(!song.isRunning());
  song.setRunning(true);
  assert(song.isRunning());
  assert(song.patternSlot() == 3);
}

void testCustomArrangementInMidiAndHostTransports() {
  hadm::DrumMachineCore midi;
  midi.prepare(48000.0);
  midi.setArrangementPattern(0, 4);
  midi.setArrangementPattern(1, 2);
  midi.setChainLength(2);
  midi.setSongMode(true);
  midi.setMidiClockMode(true);
  midi.midiStart();
  assert(midi.patternSlot() == 4);
  for (int tick = 0; tick < 96; ++tick)
    midi.midiClockTick();
  assert(midi.patternSlot() == 2);
  for (int tick = 0; tick < 96; ++tick)
    midi.midiClockTick();
  assert(midi.patternSlot() == 2);
  assert(!midi.isRunning());

  hadm::DrumMachineCore host;
  host.prepare(48000.0);
  host.setArrangementPattern(0, 4);
  host.setArrangementPattern(1, 2);
  host.setChainLength(2);
  host.setSongMode(true);
  host.setHostPosition(true, 0.0, 120.0);
  assert(host.patternSlot() == 4);
  host.setHostPosition(true, 4.0, 120.0);
  assert(host.patternSlot() == 2);
  host.setHostPosition(true, 8.0, 120.0);
  assert(host.patternSlot() == 2);
  assert(!host.isRunning());
}

void testLiveMidiCaptureQuantizesStepAndVelocity() {
  hadm::DrumMachineCore core;
  core.prepare(48000.0);
  core.setLiveCapture(true);
  core.setRunning(true);
  std::vector<float> left(1500), right(1500);
  core.render(left.data(), right.data(), 1500);
  assert(core.captureMidiNote(hadm::Instrument::Snare, 0.5f));
  const auto captured = core.pattern().steps[
      static_cast<std::size_t>(hadm::Instrument::Snare)][0];
  assert(captured.velocity == 64);
  assert(captured.microTiming == 24);
  core.setLiveCapture(false);
  assert(!core.captureMidiNote(hadm::Instrument::Kick, 1.0f));
}

void testMidiClockAndHostTransportResilience() {
  hadm::DrumMachineCore midi;
  midi.prepare(48000.0);
  hadm::Step kick;
  kick.velocity = 100;
  midi.setStep(hadm::Instrument::Kick, 0, kick);
  midi.setMidiClockMode(true);
  midi.midiStart();
  std::vector<float> left(12000), right(12000);
  midi.render(left.data(), right.data(), 1);
  assert(midi.triggerCount() == 1);
  for (int tick = 0; tick < 5; ++tick)
    midi.midiClockTick();
  assert(midi.currentStep() == 0);
  midi.midiClockTick();
  assert(midi.currentStep() == 1);
  midi.render(left.data(), right.data(), 12000);
  assert(midi.currentStep() == 1);
  midi.midiStop();
  assert(!midi.isRunning());
  midi.midiClockTick();
  assert(midi.currentStep() == 1);
  midi.midiContinue();
  for (int tick = 0; tick < 6; ++tick)
    midi.midiClockTick();
  assert(midi.currentStep() == 2);

  hadm::DrumMachineCore host;
  host.prepare(48000.0);
  host.setStep(hadm::Instrument::Kick, 0, kick);
  host.setStep(hadm::Instrument::Kick, 1, kick);
  host.setHostPosition(true, 0.0, 120.0);
  host.render(left.data(), right.data(), 1);
  assert(host.triggerCount() == 1);
  host.setHostPosition(true, 0.0, 120.0);
  host.render(left.data(), right.data(), 1);
  assert(host.triggerCount() == 1);
  host.setHostPosition(true, 0.25, 120.0);
  host.render(left.data(), right.data(), 1);
  assert(host.currentStep() == 1);
  assert(host.triggerCount() == 2);
  host.setHostPosition(false, 0.25, 120.0);
  host.render(left.data(), right.data(), 12000);
  assert(host.currentStep() == 1);
  assert(!host.isRunning());
  host.setHostPosition(true, 0.25, 120.0);
  host.render(left.data(), right.data(), 1);
  assert(host.triggerCount() == 3);
  host.setHostPosition(true, 0.0, 120.0);
  host.render(left.data(), right.data(), 1);
  assert(host.currentStep() == 0);
  assert(host.triggerCount() == 4);

  hadm::DrumMachineCore hostPhase;
  hostPhase.prepare(48000.0);
  kick.microTiming = 24;
  hostPhase.setStep(hadm::Instrument::Kick, 0, kick);
  hostPhase.setHostPosition(true, 0.125, 120.0);
  hostPhase.render(left.data(), right.data(), 1);
  assert(hostPhase.triggerCount() == 1);

  hadm::DrumMachineCore hostCapture;
  hostCapture.prepare(48000.0);
  hostCapture.setLiveCapture(true);
  hostCapture.setHostPosition(true, 0.0, 120.0);
  hostCapture.render(left.data(), right.data(), 1500);
  assert(hostCapture.captureMidiNote(hadm::Instrument::Snare, 0.5f));
  assert(hostCapture.pattern()
             .steps[static_cast<std::size_t>(hadm::Instrument::Snare)][0]
             .microTiming == 24);
}

} // namespace

int main() {
  testInstrumentTriggerProducesAudio();
  testPatternPackingAndPersistenceSurface();
  testPcmPlaybackAndOffset();
  testEngineSpecificSampleBanks();
  testSixteenthNoteSequencerTiming();
  testSwingAndPatternLengthBounds();
  testSampleRateAndParameterClamping();
  testEveryVoiceAndEngineRemainsFinite();
  testMuteAndSoloRouting();
  testRatchetCountAndProbabilityGate();
  testPositiveAndNegativeMicrotiming();
  testPatternVariationsChainingAndSongMode();
  testCustomArrangementLoopsAndFinishesInOrder();
  testCustomArrangementInMidiAndHostTransports();
  testLiveMidiCaptureQuantizesStepAndVelocity();
  testMidiClockAndHostTransportResilience();
  std::cout << "All hybrid drum core tests passed\n";
}
