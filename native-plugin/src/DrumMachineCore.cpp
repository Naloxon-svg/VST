#include "DrumMachineCore.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace hadm {
namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kMaxSampleSeconds = 12.0f;

float engineGain(Engine engine) noexcept {
  switch (engine) {
  case Engine::PCM707:
    return 0.82f;
  case Engine::Analog808:
    return 1.0f;
  case Engine::Hybrid909:
    return 1.08f;
  case Engine::Sampled808:
    return 0.92f;
  case Engine::Sampled909:
    return 1.02f;
  }
  return 1.0f;
}

} // namespace

DrumMachineCore::DrumMachineCore()
    : delayLeft_(kDelayBufferSize, 0.0f), delayRight_(kDelayBufferSize, 0.0f) {
  const auto emptyStep = packStep(Step{});
  for (std::size_t position = 0; position < kPatternCount; ++position)
    arrangement_[position].store(static_cast<std::uint8_t>(position),
                                 std::memory_order_relaxed);
  for (auto& slot : patterns_)
    for (auto& variation : slot)
      for (auto& instrument : variation)
        for (auto& step : instrument)
          step.store(emptyStep, std::memory_order_relaxed);
}

void DrumMachineCore::prepare(double sampleRate) {
  sampleRate_ = std::max(8000.0, sampleRate);
  reset();
}

void DrumMachineCore::reset() {
  voiceStates_ = {};
  std::fill(delayLeft_.begin(), delayLeft_.end(), 0.0f);
  std::fill(delayRight_.begin(), delayRight_.end(), 0.0f);
  delayWritePosition_ = 0;
  delayReadOffset_ =
      std::max<std::size_t>(1, static_cast<std::size_t>(sampleRate_ * 0.28));
  delaySamples_ = delayReadOffset_;
  compressorAttackCoefficient_ =
      std::exp(-1.0f / static_cast<float>(sampleRate_ * 0.003));
  compressorReleaseCoefficient_ =
      std::exp(-1.0f / static_cast<float>(sampleRate_ * 0.12));
  clockPhaseSamples_ = 0.0f;
  currentStep_.store(0);
  for (auto& row : pendingHits_)
    row = {};
  lastHostStep_ = -1;
  midiClockTicks_ = 0;
  midiTransportStep_ = 0;
  patternCycle_ = 0;
  pendingFirstStep_ = running_.load();
  reverbStateLeft_ = 0.0f;
  reverbStateRight_ = 0.0f;
  compressorEnvelope_ = 0.0f;
  equalizerLowLeft_ = 0.0f;
  equalizerLowRight_ = 0.0f;
  triggerCount_.store(0);
}

float DrumMachineCore::clamp01(float value) noexcept {
  return std::max(0.0f, std::min(1.0f, value));
}

void DrumMachineCore::setRunning(bool running) noexcept {
  if (!running) {
    const bool wasRunning = running_.exchange(false);
    songFinished_ = false;
    if (!wasRunning)
      return;
    pendingFirstStep_ = false;
    for (auto& row : pendingHits_)
      row = {};
    return;
  }
  if (running_.exchange(true))
    return;
  pendingFirstStep_ = true;
  clockPhaseSamples_ = 0.0f;
  patternCycle_ = 0;
  songFinished_ = false;
  patternSlot_.store(slotForCycle(0));
  for (auto& row : pendingHits_)
    row = {};
}

void DrumMachineCore::setTempo(float bpm) noexcept {
  bpm_ = std::max(40.0f, std::min(300.0f, bpm));
}

void DrumMachineCore::setSwing(float amount) noexcept {
  swing_ = std::max(0.0f, std::min(0.60f, amount));
}

void DrumMachineCore::setPatternLength(std::uint8_t length) noexcept {
  if (length == 16 || length == 32 || length == 64)
    patternLength_.store(length);
}

void DrumMachineCore::setPatternSlot(std::uint8_t slot) noexcept {
  if (slot >= kPatternCount)
    return;
  selectedPatternSlot_.store(slot);
  if (!running_.load())
    patternSlot_.store(slot);
}

void DrumMachineCore::setArrangementPattern(std::size_t position,
                                            std::uint8_t patternSlot) noexcept {
  if (position >= kPatternCount || patternSlot >= kPatternCount)
    return;
  arrangement_[position].store(patternSlot);
}

std::uint8_t
DrumMachineCore::arrangementPattern(std::size_t position) const noexcept {
  if (position >= kPatternCount)
    return 0;
  return arrangement_[position].load();
}

void DrumMachineCore::setVariation(bool variation) noexcept {
  variation_.store(variation);
}

void DrumMachineCore::setChainLength(std::uint8_t length) noexcept {
  if (length == 1 || length == 2 || length == 4 || length == 8)
    chainLength_.store(length);
}

void DrumMachineCore::setPattern(const Pattern& pattern) noexcept {
  setPattern(selectedPatternSlot_.load(), variation_.load(), pattern);
}

void DrumMachineCore::setPattern(std::uint8_t slot, bool variation,
                                 const Pattern& pattern) noexcept {
  if (slot >= kPatternCount)
    return;
  setPatternLength(pattern.length);
  const auto variationIndex = variation ? 1u : 0u;
  for (std::size_t instrument = 0; instrument < kInstrumentCount; ++instrument)
    for (std::size_t step = 0; step < kMaxPatternSteps; ++step)
      patterns_[slot][variationIndex][instrument][step].store(
          packStep(pattern.steps[instrument][step]));
  if (currentStep_.load() >= patternLength_.load())
    currentStep_.store(0);
}

Pattern DrumMachineCore::pattern() const noexcept {
  return pattern(selectedPatternSlot_.load(), variation_.load());
}

Pattern DrumMachineCore::pattern(std::uint8_t slot,
                                 bool variation) const noexcept {
  Pattern result;
  result.length = patternLength_.load();
  if (slot >= kPatternCount)
    return result;
  const auto variationIndex = variation ? 1u : 0u;
  for (std::size_t instrument = 0; instrument < kInstrumentCount; ++instrument)
    for (std::size_t step = 0; step < kMaxPatternSteps; ++step)
      result.steps[instrument][step] =
          unpackStep(patterns_[slot][variationIndex][instrument][step].load());
  return result;
}

std::uint64_t DrumMachineCore::packStep(const Step& step) noexcept {
  std::uint64_t packed = step.velocity;
  packed |= static_cast<std::uint64_t>(step.probability) << 8u;
  packed |= static_cast<std::uint64_t>(step.ratchet) << 16u;
  packed |= static_cast<std::uint64_t>(
                static_cast<std::uint8_t>(step.microTiming))
            << 24u;
  packed |= static_cast<std::uint64_t>(step.accent) << kStepFlagAccent;
  packed |= static_cast<std::uint64_t>(step.flam) << kStepFlagFlam;
  return packed;
}

Step DrumMachineCore::unpackStep(std::uint64_t packed) noexcept {
  Step result;
  result.velocity = static_cast<std::uint8_t>(packed & 0xffu);
  result.probability = static_cast<std::uint8_t>((packed >> 8u) & 0xffu);
  result.ratchet = static_cast<std::uint8_t>((packed >> 16u) & 0xffu);
  result.microTiming =
      static_cast<std::int8_t>((packed >> 24u) & 0xffu);
  result.accent = ((packed >> kStepFlagAccent) & 1u) != 0;
  result.flam = ((packed >> kStepFlagFlam) & 1u) != 0;
  return result;
}

void DrumMachineCore::setStep(Instrument instrument, std::size_t step,
                              const Step& value) noexcept {
  setStep(selectedPatternSlot_.load(), variation_.load(), instrument, step,
          value);
}

void DrumMachineCore::setStep(std::uint8_t slot, bool variation,
                              Instrument instrument, std::size_t step,
                              const Step& value) noexcept {
  const auto row = static_cast<std::size_t>(instrument);
  if (slot >= kPatternCount || row >= kInstrumentCount ||
      step >= kMaxPatternSteps)
    return;
  patterns_[slot][variation ? 1u : 0u][row][step].store(packStep(value));
}

bool DrumMachineCore::captureMidiNote(Instrument instrument,
                                     float velocity) noexcept {
  if (!liveCapture_.load())
    return false;
  const auto row = static_cast<std::size_t>(instrument);
  if (row >= kInstrumentCount)
    return false;
  const auto length = patternLength_.load();
  const float duration = std::max(1.0f, currentStepDuration_);
  const float phase =
      running_.load() ? std::max(0.0f, clockPhaseSamples_) : 0.0f;
  auto targetStep = static_cast<std::size_t>(currentStep_.load());
  float offset = phase;
  if (phase > duration * 0.5f) {
    targetStep = (targetStep + 1) % length;
    offset = phase - duration;
  }
  auto step = unpackStep(patterns_[patternSlot_.load()]
                                   [variation_.load() ? 1u : 0u][row]
                                   [targetStep]
                                       .load());
  step.velocity = static_cast<std::uint8_t>(
      std::clamp(static_cast<int>(std::lround(clamp01(velocity) * 127.0f)), 1,
                 127));
  step.microTiming = static_cast<std::int8_t>(std::clamp(
      static_cast<int>(std::lround(offset / duration * 96.0f)), -24, 24));
  patterns_[patternSlot_.load()][variation_.load() ? 1u : 0u][row]
           [targetStep]
               .store(packStep(step));
  return true;
}

void DrumMachineCore::setVoiceParameters(
    Instrument instrument, const VoiceParameters& parameters) noexcept {
  const auto index = static_cast<std::size_t>(instrument);
  if (index >= kInstrumentCount)
    return;
  voices_[index] = parameters;
  voices_[index].engineMask &=
      static_cast<std::uint8_t>((1u << kEngineCount) - 1u);
  if (voices_[index].engineMask == 0)
    voices_[index].engineMask = 1u << 1u;
}

const VoiceParameters&
DrumMachineCore::voiceParameters(Instrument instrument) const noexcept {
  return voices_[static_cast<std::size_t>(instrument)];
}

void DrumMachineCore::setMasterParameters(
    const MasterParameters& parameters) noexcept {
  master_ = parameters;
  master_.level = clamp01(master_.level);
  master_.drive = clamp01(master_.drive);
  master_.width = std::max(0.0f, std::min(2.0f, master_.width));
  master_.delayMix = clamp01(master_.delayMix);
  master_.delayTime = std::max(0.02f, std::min(1.5f, master_.delayTime));
  master_.reverbMix = clamp01(master_.reverbMix);
  master_.bitCrush = clamp01(master_.bitCrush);
  master_.busCompression = clamp01(master_.busCompression);
  master_.lowEQ = clamp01(master_.lowEQ);
  master_.highEQ = clamp01(master_.highEQ);
  delaySamples_ = std::max<std::size_t>(
      1, std::min<std::size_t>(kDelayBufferSize - 1,
                               static_cast<std::size_t>(master_.delayTime *
                                                        sampleRate_)));
  equalizerLowGain_ =
      std::pow(2.0f, (master_.lowEQ - 0.5f) * 2.0f);
  equalizerHighGain_ =
      std::pow(2.0f, (master_.highEQ - 0.5f) * 2.0f);
  const float crusherBits = 16.0f - master_.bitCrush * 13.0f;
  bitCrusherLevels_ = std::pow(2.0f, crusherBits);
}

void DrumMachineCore::loadSample(Instrument instrument,
                                 std::vector<float> monoSamples,
                                 double sourceSampleRate) {
  loadSample(instrument, Engine::PCM707, std::move(monoSamples),
             sourceSampleRate);
}

void DrumMachineCore::loadSample(Instrument instrument, Engine engine,
                                 std::vector<float> monoSamples,
                                 double sourceSampleRate) {
  const auto index = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  if (index >= kInstrumentCount || engineIndex >= kEngineCount)
    return;
  if (monoSamples.size() >
      static_cast<std::size_t>(sampleRate_ * kMaxSampleSeconds))
    monoSamples.resize(static_cast<std::size_t>(sampleRate_ *
                                                kMaxSampleSeconds));
  auto& sample = userSamples_[engineIndex][index];
  sample.data = std::move(monoSamples);
  sample.sampleRate = std::max(8000.0, sourceSampleRate);
}

void DrumMachineCore::loadFactorySample(Instrument instrument, Engine engine,
                                        std::vector<float> monoSamples,
                                        double sourceSampleRate) {
  const auto index = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  if (index >= kInstrumentCount || engineIndex >= kEngineCount)
    return;
  if (monoSamples.size() >
      static_cast<std::size_t>(sampleRate_ * kMaxSampleSeconds))
    monoSamples.resize(static_cast<std::size_t>(sampleRate_ *
                                                kMaxSampleSeconds));
  auto& sample = factorySamples_[engineIndex][index];
  sample.data = std::move(monoSamples);
  sample.sampleRate = std::max(8000.0, sourceSampleRate);
}

void DrumMachineCore::clearUserSamples() noexcept {
  for (auto& engineSamples : userSamples_)
    for (auto& sample : engineSamples)
      sample = {};
}

const DrumMachineCore::Sample* DrumMachineCore::activeSample(
    Instrument instrument, Engine engine) const noexcept {
  const auto instrumentIndex = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  if (instrumentIndex >= kInstrumentCount || engineIndex >= kEngineCount)
    return nullptr;

  const auto& userSample = userSamples_[engineIndex][instrumentIndex];
  if (!userSample.data.empty())
    return &userSample;
  const auto& factorySample = factorySamples_[engineIndex][instrumentIndex];
  return factorySample.data.empty() ? nullptr : &factorySample;
}

bool DrumMachineCore::hasSample(Instrument instrument,
                                Engine engine) const noexcept {
  return activeSample(instrument, engine) != nullptr;
}

bool DrumMachineCore::hasUserSample(Instrument instrument,
                                    Engine engine) const noexcept {
  const auto instrumentIndex = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  return instrumentIndex < kInstrumentCount && engineIndex < kEngineCount &&
         !userSamples_[engineIndex][instrumentIndex].data.empty();
}

std::vector<float> DrumMachineCore::copySampleData(Instrument instrument,
                                                   Engine engine) const {
  if (const auto* sample = activeSample(instrument, engine))
    return sample->data;
  return {};
}

std::vector<float> DrumMachineCore::copyUserSampleData(
    Instrument instrument, Engine engine) const {
  const auto instrumentIndex = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  if (instrumentIndex >= kInstrumentCount || engineIndex >= kEngineCount)
    return {};
  return userSamples_[engineIndex][instrumentIndex].data;
}

double DrumMachineCore::sampleSourceRate(Instrument instrument,
                                         Engine engine) const noexcept {
  if (const auto* sample = activeSample(instrument, engine))
    return sample->sampleRate;
  return 48000.0;
}

double DrumMachineCore::userSampleSourceRate(
    Instrument instrument, Engine engine) const noexcept {
  const auto instrumentIndex = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  if (instrumentIndex >= kInstrumentCount || engineIndex >= kEngineCount)
    return 48000.0;
  return userSamples_[engineIndex][instrumentIndex].sampleRate;
}

void DrumMachineCore::trigger(Instrument instrument, float velocity,
                             bool accent) noexcept {
  const auto index = static_cast<std::size_t>(instrument);
  if (index >= kInstrumentCount)
    return;
  const auto& parameters = voices_[index];
  if (parameters.mute)
    return;
  bool anySolo = false;
  for (const auto& voice : voices_)
    anySolo = anySolo || voice.solo;
  if (anySolo && !parameters.solo)
    return;
  if (instrument == Instrument::ClosedHat) {
    for (auto& state :
         voiceStates_[static_cast<std::size_t>(Instrument::OpenHat)])
      state.active = false;
  }

  auto scaledVelocity = clamp01(velocity);
  if (accent)
    scaledVelocity = std::min(1.0f, scaledVelocity * 1.18f + 0.06f);
  triggerCount_.fetch_add(1);

  for (std::size_t engineIndex = 0; engineIndex < kEngineCount;
       ++engineIndex) {
    if ((parameters.engineMask & (1u << engineIndex)) == 0)
      continue;
    startVoice(instrument, static_cast<Engine>(engineIndex), scaledVelocity,
               accent);
  }
}

void DrumMachineCore::startVoice(Instrument instrument, Engine engine,
                                 float velocity, bool accent) noexcept {
  auto& state = voiceStates_[static_cast<std::size_t>(instrument)]
                             [static_cast<std::size_t>(engine)];
  state = {};
  state.active = true;
  state.velocity = velocity;
  state.ageSamples = 0;
  const auto& params = voices_[static_cast<std::size_t>(instrument)];
  const float tune = (params.tune - 0.5f) * 2.0f;
  const float pitch = std::pow(2.0f, params.pitch / 12.0f);

  switch (instrument) {
  case Instrument::Kick:
    state.pitchHz = (engine == Engine::Hybrid909 ? 68.0f : 55.0f) *
                    std::pow(2.0f, tune * 0.8f) * pitch;
    break;
  case Instrument::LowTom:
    state.pitchHz = 92.0f * std::pow(2.0f, tune * 0.8f) * pitch;
    break;
  case Instrument::MidTom:
    state.pitchHz = 145.0f * std::pow(2.0f, tune * 0.8f) * pitch;
    break;
  case Instrument::HighTom:
    state.pitchHz = 220.0f * std::pow(2.0f, tune * 0.8f) * pitch;
    break;
  case Instrument::Cowbell:
    state.pitchHz = 540.0f * std::pow(2.0f, tune * 0.6f) * pitch;
    break;
  case Instrument::Snare:
  case Instrument::ClosedHat:
  case Instrument::OpenHat:
  case Instrument::Crash:
  case Instrument::Ride:
  case Instrument::Clap:
  case Instrument::Rimshot:
  case Instrument::Maracas:
    state.pitchHz = 180.0f * pitch;
    break;
  }
  state.envelope = accent ? 1.0f : 0.92f;
  state.ratchetCount = 1;
  const float decaySeconds =
      0.035f + (params.decay * params.decay) *
                   ((instrument == Instrument::Crash ||
                     instrument == Instrument::Ride)
                        ? 5.5f
                        : 2.4f);
  state.decayCoefficient = std::exp(
      -1.0f / std::max(1.0f, decaySeconds * static_cast<float>(sampleRate_)));
  state.attackSamples =
      std::max(1.0f, (0.0005f + params.attack * 0.2f) *
                         static_cast<float>(sampleRate_));
  const auto* sample = activeSample(instrument, engine);
  if (sample != nullptr && !sample->data.empty()) {
    state.samplePosition =
        clamp01(params.startOffset) *
        static_cast<double>(sample->data.size() - 1);
    state.samplePlaybackRate =
        (sample->sampleRate / sampleRate_) *
        std::pow(2.0, params.pitch / 12.0);
  }
}

float DrumMachineCore::nextNoise(VoiceState& state) noexcept {
  randomState_ ^= randomState_ << 13u;
  randomState_ ^= randomState_ >> 17u;
  randomState_ ^= randomState_ << 5u;
  const float noise = static_cast<float>(randomState_ & 0x00ffffffu) /
                          8388607.5f -
                      1.0f;
  state.noise = noise;
  return noise;
}

float DrumMachineCore::renderOscillator(Instrument instrument, Engine engine,
                                        VoiceState& state,
                                        float envelope) noexcept {
  const auto index = static_cast<std::size_t>(instrument);
  const auto& params = voices_[index];
  const float sr = static_cast<float>(sampleRate_);
  const float drift = analogDrift_ && engine != Engine::PCM707
                          ? 1.0f + 0.0015f * std::sin(
                                                  static_cast<float>(
                                                      triggerCount_.load() + index) *
                                                  0.071f)
                          : 1.0f;
  float frequency = state.pitchHz;
  if (instrument == Instrument::Kick)
    frequency *= 1.0f + envelope *
                              (engine == Engine::Hybrid909 ? 2.7f : 2.35f);
  else if (instrument == Instrument::LowTom ||
           instrument == Instrument::MidTom ||
           instrument == Instrument::HighTom)
    frequency *= 1.0f + envelope * 0.72f;
  frequency = std::max(18.0f, frequency * drift);
  state.phase += static_cast<double>(frequency / sr);
  state.secondaryPhase +=
      static_cast<double>((frequency * 1.503f) / sr);
  state.phase -= std::floor(state.phase);
  state.secondaryPhase -= std::floor(state.secondaryPhase);

  const float phase = static_cast<float>(state.phase);
  const float sine = std::sin(kTwoPi * phase);
  const float secondary = std::sin(kTwoPi *
                                   static_cast<float>(state.secondaryPhase));
  const float noise = nextNoise(state);
  const float engineTone =
      engine == Engine::PCM707
          ? 0.88f
          : (engine == Engine::Hybrid909 || engine == Engine::Sampled909
                 ? 1.07f
                 : (engine == Engine::Sampled808 ? 0.92f : 1.0f));

  float value = 0.0f;
  switch (instrument) {
  case Instrument::Kick: {
    const float sweep = std::exp(-static_cast<float>(1.0 - envelope) * 18.0f);
    const float body = std::sin(kTwoPi * phase) * (0.82f + 0.18f * sweep);
    const float click = noise * params.transient *
                        std::exp(-static_cast<float>(1.0 - envelope) * 130.0f);
    value = body + click;
    break;
  }
  case Instrument::Snare:
    value = 0.42f * sine + 0.27f * secondary + 0.58f * noise *
                                                        (0.45f + params.tone);
    break;
  case Instrument::LowTom:
  case Instrument::MidTom:
  case Instrument::HighTom:
    value = 0.86f * sine + 0.11f * noise * params.transient;
    break;
  case Instrument::ClosedHat:
  case Instrument::OpenHat:
  case Instrument::Crash:
  case Instrument::Ride: {
    const float metallic = std::sin(kTwoPi * phase) +
                           0.62f * std::sin(kTwoPi * phase * 1.414f) +
                           0.41f * std::sin(kTwoPi * phase * 1.732f) +
                           0.25f * std::sin(kTwoPi * phase * 2.236f);
    value = 0.28f * metallic + 0.72f * noise;
    break;
  }
  case Instrument::Clap: {
    const float ageSeconds =
        static_cast<float>(state.ageSamples) / static_cast<float>(sampleRate_);
    const float burstEnvelope =
        std::exp(-ageSeconds * 55.0f) +
        0.64f * std::exp(-std::pow((ageSeconds - 0.018f) * 110.0f, 2.0f)) +
        0.48f * std::exp(-std::pow((ageSeconds - 0.036f) * 100.0f, 2.0f)) +
        0.36f * std::exp(-std::pow((ageSeconds - 0.056f) * 90.0f, 2.0f));
    value = noise * burstEnvelope;
    break;
  }
  case Instrument::Rimshot:
    value = 0.62f * sine + 0.34f * secondary + 0.2f * noise;
    break;
  case Instrument::Cowbell:
    value = 0.55f * std::sin(kTwoPi * phase) +
            0.45f * std::sin(kTwoPi * phase * 1.35f);
    break;
  case Instrument::Maracas:
    value = noise * (0.75f + 0.25f * params.tone);
    break;
  }
  return value * engineTone * engineGain(engine);
}

float DrumMachineCore::renderVoice(Instrument instrument, Engine engine,
                                   VoiceState& state) noexcept {
  if (!state.active)
    return 0.0f;
  const auto index = static_cast<std::size_t>(instrument);
  const auto& params = voices_[index];
  state.envelope *= state.decayCoefficient;
  ++state.ageSamples;
  if (state.envelope < 0.00008f) {
    state.active = false;
    return 0.0f;
  }

  float value = 0.0f;
  const bool hybridSampleVoice =
      engine == Engine::Hybrid909 &&
      (instrument == Instrument::ClosedHat ||
       instrument == Instrument::OpenHat || instrument == Instrument::Crash ||
       instrument == Instrument::Ride);
  const bool sampleEngine =
      engine == Engine::PCM707 || engine == Engine::Sampled808 ||
      engine == Engine::Sampled909;
  const auto* sample = activeSample(instrument, engine);
  const bool sampleVoice =
      sample != nullptr && (sampleEngine || hybridSampleVoice);
  if (sampleVoice) {
    const auto& data = sample->data;
    const auto position =
        static_cast<std::size_t>(std::max(0.0, state.samplePosition));
    if (position >= data.size()) {
      state.active = false;
      return 0.0f;
    }
    const auto next = std::min(position + 1, data.size() - 1);
    const float fraction = static_cast<float>(state.samplePosition - position);
    value = data[position] + (data[next] - data[position]) * fraction;
    state.samplePosition += state.samplePlaybackRate;
  } else {
    value = renderOscillator(instrument, engine, state, state.envelope);
  }

  const float cutoff = 0.015f + params.filter * 0.96f;
  state.filterState += cutoff * (value - state.filterState);
  const float filtered = state.filterState;
  const float transientGain =
      1.0f + params.transient * std::exp(-static_cast<float>(1.0 - state.envelope) *
                                        45.0f);
  const float drive = 1.0f + params.saturation * 9.0f;
  const float saturated = std::tanh(filtered * drive) / std::tanh(drive);
  const float attackGain =
      std::min(1.0f, static_cast<float>(state.ageSamples) /
                         state.attackSamples);
  return saturated * state.envelope * state.velocity * params.level *
         transientGain * attackGain;
}

std::uint8_t DrumMachineCore::slotForCycle(std::uint64_t cycle) const noexcept {
  const auto length = std::max<std::uint8_t>(1, chainLength_.load());
  return arrangement_[static_cast<std::size_t>(cycle % length)].load();
}

void DrumMachineCore::scheduleStep(std::size_t slot, bool variation,
                                   std::size_t stepIndex,
                                   int delaySamples,
                                   bool allowNegativeTiming) noexcept {
  const auto patternStep = stepIndex % patternLength_.load();
  const auto variationIndex = variation ? 1u : 0u;
  for (std::size_t instrument = 0; instrument < kInstrumentCount; ++instrument) {
    const auto step = unpackStep(
        patterns_[slot][variationIndex][instrument][patternStep].load());
    if (step.velocity == 0 ||
        (step.microTiming < 0 && !allowNegativeTiming))
      continue;
    randomState_ ^= randomState_ << 13u;
    randomState_ ^= randomState_ >> 17u;
    randomState_ ^= randomState_ << 5u;
    if (randomState_ % 100u >= std::min<std::uint8_t>(100, step.probability) ||
        voices_[instrument].mute)
      continue;

    auto& queue = pendingHits_[instrument];
    auto available = std::find_if(
        queue.begin(), queue.end(),
        [](const PendingHit& hit) { return hit.samplesUntilTrigger < 0; });
    if (available == queue.end())
      continue;
    const auto timing = allowNegativeTiming
                            ? std::clamp<int>(step.microTiming, -24, 24)
                            : std::clamp<int>(step.microTiming, 0, 24);
    const int timingOffset = static_cast<int>(
        std::lround(static_cast<double>(timing) *
                    static_cast<double>(currentStepDuration_) / 96.0));
    available->samplesUntilTrigger = std::max(0, delaySamples + timingOffset);
    available->velocity = static_cast<float>(step.velocity) / 127.0f;
    available->ratchet = std::clamp<std::uint8_t>(step.ratchet, 1, 8);
    available->accent = step.accent;
    available->flam = step.flam;
  }
}

void DrumMachineCore::firePendingHit(std::size_t instrument,
                                    const PendingHit& hit) noexcept {
  const auto params = voices_[instrument];
  trigger(static_cast<Instrument>(instrument), hit.velocity, hit.accent);
  if (hit.ratchet > 1) {
    for (std::size_t engine = 0; engine < kEngineCount; ++engine) {
      if ((params.engineMask & (1u << engine)) == 0)
        continue;
      auto& state = voiceStates_[instrument][engine];
      state.ratchetCount = hit.ratchet;
      state.ratchetRemaining = static_cast<int>(hit.ratchet) - 1;
      state.ratchetIndex = 1;
    }
  }
  if (hit.flam) {
    for (std::size_t engine = 0; engine < kEngineCount; ++engine) {
      if ((params.engineMask & (1u << engine)) == 0)
        continue;
      voiceStates_[instrument][engine].flamDelay =
          static_cast<int>(sampleRate_ * 0.018);
    }
  }
}

void DrumMachineCore::processPendingHits() noexcept {
  for (std::size_t instrument = 0; instrument < kInstrumentCount; ++instrument) {
    for (auto& hit : pendingHits_[instrument]) {
      if (hit.samplesUntilTrigger < 0)
        continue;
      if (hit.samplesUntilTrigger == 0) {
        const auto dueHit = hit;
        hit.samplesUntilTrigger = -1;
        firePendingHit(instrument, dueHit);
      } else {
        --hit.samplesUntilTrigger;
      }
    }
  }
}

void DrumMachineCore::fireImmediateHits() noexcept {
  for (std::size_t instrument = 0; instrument < kInstrumentCount; ++instrument) {
    for (auto& hit : pendingHits_[instrument]) {
      if (hit.samplesUntilTrigger != 0)
        continue;
      const auto dueHit = hit;
      hit.samplesUntilTrigger = -1;
      firePendingHit(instrument, dueHit);
    }
  }
}

void DrumMachineCore::scheduleUpcomingEarlyHit() noexcept {
  const auto length = patternLength_.load();
  const auto current = static_cast<std::size_t>(currentStep_.load());
  const bool wraps = current + 1 >= length;
  const auto nextStep = wraps ? 0u : current + 1;
  const auto nextCycle = patternCycle_ + (wraps ? 1u : 0u);
  if (songMode_.load() && nextCycle >= chainLength_.load())
    return;

  const auto nextSlot = slotForCycle(nextCycle);
  const auto variation = variation_.load();
  const auto variationIndex = variation ? 1u : 0u;
  const auto delay = std::max(
      0, static_cast<int>(std::lround(currentStepDuration_ -
                                      clockPhaseSamples_)));
  const auto base = static_cast<float>(sampleRate_ * 60.0 / bpm_ / 4.0);
  const auto nextDuration =
      base * ((nextStep % 2u) == 1u ? 1.0f + swing_ : 1.0f - swing_);
  for (std::size_t instrument = 0; instrument < kInstrumentCount; ++instrument) {
    const auto step = unpackStep(
        patterns_[nextSlot][variationIndex][instrument][nextStep].load());
    if (step.velocity == 0 || step.microTiming >= 0 ||
        voices_[instrument].mute)
      continue;
    randomState_ ^= randomState_ << 13u;
    randomState_ ^= randomState_ >> 17u;
    randomState_ ^= randomState_ << 5u;
    if (randomState_ % 100u >= std::min<std::uint8_t>(100, step.probability))
      continue;
    auto& queue = pendingHits_[instrument];
    auto available = std::find_if(
        queue.begin(), queue.end(),
        [](const PendingHit& hit) { return hit.samplesUntilTrigger < 0; });
    if (available == queue.end())
      continue;
    const int offset = static_cast<int>(std::lround(
        static_cast<double>(std::clamp<int>(step.microTiming, -24, 0)) *
        static_cast<double>(nextDuration) / 96.0));
    available->samplesUntilTrigger = std::max(0, delay + offset);
    available->velocity = static_cast<float>(step.velocity) / 127.0f;
    available->ratchet = std::clamp<std::uint8_t>(step.ratchet, 1, 8);
    available->accent = step.accent;
    available->flam = step.flam;
  }
}

void DrumMachineCore::enterStep(std::size_t stepIndex, bool transportSeek,
                                bool useHostPhase) noexcept {
  const auto slot = patternSlot_.load();
  const auto variant = variation_.load();
  const auto step = static_cast<std::uint8_t>(stepIndex % patternLength_.load());
  currentStep_.store(step);
  const auto base = static_cast<float>(sampleRate_ * 60.0 / bpm_ / 4.0);
  currentStepDuration_ =
      base * ((step % 2u) == 1u ? 1.0f + swing_ : 1.0f - swing_);
  if (useHostPhase && hostSync_ && hostPlaying_)
    clockPhaseSamples_ =
        static_cast<float>(hostStepFraction_ * currentStepDuration_);
  else
    clockPhaseSamples_ = 0.0f;
  // Negative timing is scheduled by the preceding step, except on a seek or
  // transport start where there is no preceding audio interval.
  const int elapsed = useHostPhase
                          ? static_cast<int>(std::lround(clockPhaseSamples_))
                          : 0;
  scheduleStep(slot, variant, step, -elapsed, transportSeek);
  scheduleUpcomingEarlyHit();
}

void DrumMachineCore::advancePatternCycle() noexcept {
  ++patternCycle_;
  if (songMode_.load() && patternCycle_ >= chainLength_.load()) {
    running_.store(false);
    songFinished_ = true;
    pendingFirstStep_ = false;
    for (auto& row : pendingHits_)
      row = {};
    return;
  }
  patternSlot_.store(slotForCycle(patternCycle_));
}

void DrumMachineCore::advanceSequencer() noexcept {
  const auto length = patternLength_.load();
  const auto current = currentStep_.load();
  clockPhaseSamples_ = 0.0f;
  if (current + 1 >= length) {
    advancePatternCycle();
    if (!running_.load())
      return;
    enterStep(0);
  } else {
    enterStep(current + 1);
  }
}

void DrumMachineCore::midiClockTick() noexcept {
  if (!midiClockMode_ || !midiTransportRunning_)
    return;
  ++midiClockTicks_;
  if (midiClockTicks_ % 6u != 0u)
    return;
  ++midiTransportStep_;
  const auto length = patternLength_.load();
  const auto step = static_cast<std::uint8_t>(midiTransportStep_ % length);
  if (step == 0) {
    patternCycle_ = (midiTransportStep_ / length);
    if (songMode_.load() && patternCycle_ >= chainLength_.load()) {
      running_.store(false);
      midiTransportRunning_ = false;
      return;
    }
    patternSlot_.store(slotForCycle(patternCycle_));
  }
  if (clockPhaseSamples_ > 0.0f) {
    const auto previousStep = currentStep_.load();
    const float swingFactor =
        (previousStep % 2u) == 1u ? 1.0f + swing_ : 1.0f - swing_;
    const double baseStepSamples =
        static_cast<double>(clockPhaseSamples_) / swingFactor;
    bpm_ = std::clamp(
        static_cast<float>(sampleRate_ * 60.0 / (baseStepSamples * 4.0)),
        40.0f, 300.0f);
  }
  clockPhaseSamples_ = 0.0f;
  enterStep(step);
}

void DrumMachineCore::midiStart() noexcept {
  midiClockTicks_ = 0;
  midiTransportStep_ = 0;
  patternCycle_ = 0;
  patternSlot_.store(slotForCycle(0));
  midiTransportRunning_ = true;
  songFinished_ = false;
  running_.store(true);
  pendingFirstStep_ = false;
  clockPhaseSamples_ = 0.0f;
  for (auto& row : pendingHits_)
    row = {};
  enterStep(0, true);
}

void DrumMachineCore::midiContinue() noexcept {
  midiTransportRunning_ = true;
  running_.store(true);
  pendingFirstStep_ = false;
}

void DrumMachineCore::midiStop() noexcept {
  midiTransportRunning_ = false;
  setRunning(false);
}

void DrumMachineCore::setHostSync(bool enabled) noexcept {
  const bool wasEnabled = hostSync_;
  hostSync_ = enabled;
  if (wasEnabled && !enabled) {
    hostPlaying_ = false;
    lastHostStep_ = -1;
    for (auto& row : pendingHits_)
      row = {};
  }
}

void DrumMachineCore::setHostPosition(bool playing, double ppqPosition,
                                      double bpm) noexcept {
  const bool wasPlaying = hostPlaying_;
  hostSync_ = true;
  hostPlaying_ = playing;
  hostPpqPosition_ =
      std::isfinite(ppqPosition) ? std::max(0.0, ppqPosition) : 0.0;
  hostBpm_ = std::isfinite(bpm) ? std::max(40.0, std::min(300.0, bpm))
                                : static_cast<double>(bpm_);
  if (!hostPlaying_) {
    running_.store(false);
    for (auto& row : pendingHits_)
      row = {};
    return;
  }
  if (!wasPlaying)
    lastHostStep_ = -1;
  bpm_ = static_cast<float>(hostBpm_);
  const double maximumPpq =
      static_cast<double>(std::numeric_limits<std::int64_t>::max()) / 4.0;
  const double totalStep =
      std::min(hostPpqPosition_, maximumPpq) * 4.0;
  const auto absoluteStep = static_cast<std::int64_t>(
      std::floor(totalStep + 1.0e-8));
  hostStepFraction_ = std::clamp(totalStep - absoluteStep, 0.0, 0.999999);
  if (absoluteStep == lastHostStep_) {
    const auto cycle =
        static_cast<std::uint64_t>(absoluteStep) / patternLength_.load();
    if (songMode_.load() && cycle >= chainLength_.load()) {
      running_.store(false);
      return;
    }
    running_.store(true);
    const auto current = currentStep_.load();
    const auto base = static_cast<float>(sampleRate_ * 60.0 / bpm_ / 4.0);
    currentStepDuration_ =
        base * ((current % 2u) == 1u ? 1.0f + swing_ : 1.0f - swing_);
    clockPhaseSamples_ =
        static_cast<float>(hostStepFraction_ * currentStepDuration_);
    return;
  }
  const bool sequential =
      lastHostStep_ >= 0 && absoluteStep == lastHostStep_ + 1;
  lastHostStep_ = absoluteStep;
  const auto length = patternLength_.load();
  const auto cycle = static_cast<std::uint64_t>(absoluteStep) / length;
  const auto step = static_cast<std::uint8_t>(absoluteStep % length);
  patternCycle_ = cycle;
  if (songMode_.load() && cycle >= chainLength_.load()) {
    patternSlot_.store(slotForCycle(
        static_cast<std::uint64_t>(chainLength_.load()) - 1u));
    running_.store(false);
    for (auto& row : pendingHits_)
      row = {};
    return;
  }
  running_.store(true);
  patternSlot_.store(slotForCycle(cycle));
  if (!sequential) {
    for (auto& row : pendingHits_)
      row = {};
  }
  clockPhaseSamples_ = 0.0f;
  enterStep(step, !sequential, true);
}

void DrumMachineCore::render(float* left, float* right,
                             int numSamples) noexcept {
  if (left == nullptr || right == nullptr || numSamples <= 0)
    return;

  if (hostSync_ && hostPlaying_)
    bpm_ = static_cast<float>(hostBpm_);

  std::array<float, kInstrumentCount> panLeft{};
  std::array<float, kInstrumentCount> panRight{};
  for (std::size_t instrument = 0; instrument < kInstrumentCount; ++instrument) {
    const float pan = std::max(-1.0f, std::min(1.0f, voices_[instrument].pan));
    panLeft[instrument] = std::sqrt(0.5f * (1.0f - pan));
    panRight[instrument] = std::sqrt(0.5f * (1.0f + pan));
  }
  delayReadOffset_ = delaySamples_;

  for (int sample = 0; sample < numSamples; ++sample) {
    if (pendingFirstStep_ && running_.load() && !hostSync_ &&
        !midiClockMode_) {
      patternCycle_ = 0;
      patternSlot_.store(slotForCycle(0));
      enterStep(0, true);
      fireImmediateHits();
      pendingFirstStep_ = false;
    }

    processPendingHits();
    float mixedLeft = 0.0f;
    float mixedRight = 0.0f;
    float delaySendLeft = 0.0f;
    float delaySendRight = 0.0f;
    float reverbSendLeft = 0.0f;
    float reverbSendRight = 0.0f;
    for (std::size_t instrument = 0; instrument < kInstrumentCount;
         ++instrument) {
      const auto& params = voices_[instrument];
      float voiceSample = 0.0f;
      for (std::size_t engine = 0; engine < kEngineCount; ++engine) {
        auto& state = voiceStates_[instrument][engine];
        if (state.flamDelay == 0) {
          const auto savedVelocity = state.velocity;
          startVoice(static_cast<Instrument>(instrument),
                     static_cast<Engine>(engine), savedVelocity * 0.78f, false);
          state.flamDelay = -1;
          triggerCount_.fetch_add(1);
        } else if (state.flamDelay > 0) {
          --state.flamDelay;
        }

        if (state.ratchetRemaining > 0 && state.active) {
          const auto interval = std::max(
              1, static_cast<int>(currentStepDuration_ /
                                 static_cast<float>(state.ratchetCount)));
          if (static_cast<int>(clockPhaseSamples_) >=
              interval * state.ratchetIndex) {
            const int remaining = state.ratchetRemaining;
            const int count = state.ratchetCount;
            const int nextIndex = state.ratchetIndex + 1;
            const float velocity = state.velocity * 0.82f;
            startVoice(static_cast<Instrument>(instrument),
                       static_cast<Engine>(engine), velocity, false);
            auto& restarted = voiceStates_[instrument][engine];
            restarted.ratchetRemaining = remaining - 1;
            restarted.ratchetCount = count;
            restarted.ratchetIndex = nextIndex;
            triggerCount_.fetch_add(1);
          }
        }
        voiceSample += renderVoice(static_cast<Instrument>(instrument),
                                   static_cast<Engine>(engine), state);
      }

      if (params.mute)
        continue;
      const float leftGain = panLeft[instrument];
      const float rightGain = panRight[instrument];
      mixedLeft += voiceSample * leftGain;
      mixedRight += voiceSample * rightGain;
      delaySendLeft += voiceSample * leftGain * clamp01(params.sendB);
      delaySendRight += voiceSample * rightGain * clamp01(params.sendB);
      reverbSendLeft += voiceSample * leftGain * clamp01(params.sendA);
      reverbSendRight += voiceSample * rightGain * clamp01(params.sendA);
    }

    const auto readIndex =
        (delayWritePosition_ + kDelayBufferSize - delayReadOffset_) %
        kDelayBufferSize;
    const float delayedLeft = delayLeft_[readIndex];
    const float delayedRight = delayRight_[readIndex];
    delayLeft_[delayWritePosition_] = delaySendLeft + delayedRight * 0.26f;
    delayRight_[delayWritePosition_] = delaySendRight + delayedLeft * 0.26f;
    delayWritePosition_ = (delayWritePosition_ + 1) % kDelayBufferSize;

    reverbStateLeft_ =
        0.72f * reverbStateLeft_ + reverbSendLeft * 0.12f;
    reverbStateRight_ =
        0.72f * reverbStateRight_ + reverbSendRight * 0.12f;
    float outLeft =
        (mixedLeft + delayedLeft * master_.delayMix +
         reverbStateRight_ * 0.6f) *
        master_.level;
    float outRight =
        (mixedRight + delayedRight * master_.delayMix +
         reverbStateLeft_ * 0.6f) *
        master_.level;

    const float compressorLevel =
        std::max(std::abs(outLeft), std::abs(outRight));
    const float compressorCoefficient =
        compressorLevel > compressorEnvelope_ ? compressorAttackCoefficient_
                                                : compressorReleaseCoefficient_;
    compressorEnvelope_ =
        compressorCoefficient * compressorEnvelope_ +
        (1.0f - compressorCoefficient) * compressorLevel;
    const float ratio = 1.0f + master_.busCompression * 7.0f;
    const float threshold = 0.58f;
    const float compressionGain =
        compressorEnvelope_ > threshold
            ? std::pow(threshold / compressorEnvelope_, 1.0f - 1.0f / ratio)
            : 1.0f;
    outLeft *= compressionGain;
    outRight *= compressionGain;

    equalizerLowLeft_ += 0.08f * (outLeft - equalizerLowLeft_);
    equalizerLowRight_ += 0.08f * (outRight - equalizerLowRight_);
    outLeft = equalizerLowLeft_ * equalizerLowGain_ +
              (outLeft - equalizerLowLeft_) * equalizerHighGain_;
    outRight = equalizerLowRight_ * equalizerLowGain_ +
               (outRight - equalizerLowRight_) * equalizerHighGain_;

    if (master_.bitCrush > 0.001f) {
      outLeft = std::round(outLeft * bitCrusherLevels_) / bitCrusherLevels_;
      outRight = std::round(outRight * bitCrusherLevels_) / bitCrusherLevels_;
    }

    const float mid = 0.5f * (outLeft + outRight);
    const float side = 0.5f * (outLeft - outRight) * master_.width;
    outLeft = mid + side;
    outRight = mid - side;
    const float drive = 1.0f + master_.drive * 7.0f;
    outLeft = std::tanh(outLeft * drive);
    outRight = std::tanh(outRight * drive);
    if (master_.limiter) {
      outLeft = std::max(-0.98f, std::min(0.98f, outLeft));
      outRight = std::max(-0.98f, std::min(0.98f, outRight));
    }

    left[sample] = outLeft;
    right[sample] = outRight;

    if (running_.load() && (!hostSync_ || hostPlaying_)) {
      clockPhaseSamples_ += 1.0f;
      if (!hostSync_ && !midiClockMode_ &&
          clockPhaseSamples_ >= currentStepDuration_)
        advanceSequencer();
    }
  }
}

} // namespace hadm
