#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace hadm {

constexpr std::size_t kInstrumentCount = 13;
constexpr std::size_t kMaxPatternSteps = 64;
constexpr std::size_t kEngineCount = 5;
constexpr std::size_t kPatternCount = 8;

enum class Engine : std::uint8_t {
  PCM707 = 0,
  Analog808 = 1,
  Hybrid909 = 2,
  Sampled808 = 3,
  Sampled909 = 4
};

enum class Instrument : std::uint8_t {
  Kick,
  Snare,
  LowTom,
  MidTom,
  HighTom,
  ClosedHat,
  OpenHat,
  Crash,
  Ride,
  Clap,
  Rimshot,
  Cowbell,
  Maracas
};

constexpr std::array<std::string_view, kInstrumentCount> kInstrumentNames{
    "Kick",         "Snare",     "Low Tom",  "Mid Tom", "High Tom",
    "Closed Hi-Hat", "Open Hi-Hat", "Crash", "Ride",    "Clap",
    "Rimshot",      "Cowbell",   "Maracas"};

struct Step {
  std::uint8_t velocity = 0;
  std::uint8_t probability = 100;
  std::uint8_t ratchet = 1;
  std::int8_t microTiming = 0;
  bool accent = false;
  bool flam = false;
};

struct Pattern {
  std::array<std::array<Step, kMaxPatternSteps>, kInstrumentCount> steps{};
  std::uint8_t length = 16;
};

struct VoiceParameters {
  float level = 0.8f;
  float pitch = 0.0f;
  float decay = 0.55f;
  float attack = 0.0f;
  float tune = 0.5f;
  float tone = 0.62f;
  float transient = 0.35f;
  float saturation = 0.12f;
  float filter = 1.0f;
  float startOffset = 0.0f;
  float pan = 0.0f;
  float sendA = 1.0f;
  float sendB = 1.0f;
  bool mute = false;
  bool solo = false;
  std::uint8_t engineMask = 1u << 1u;
};

struct MasterParameters {
  float level = 0.78f;
  float drive = 0.08f;
  float width = 1.0f;
  float delayMix = 0.0f;
  float delayTime = 0.28f;
  float reverbMix = 0.0f;
  float bitCrush = 0.0f;
  float busCompression = 0.0f;
  float lowEQ = 0.5f;
  float highEQ = 0.5f;
  bool limiter = true;
};

class DrumMachineCore {
public:
  DrumMachineCore();

  void prepare(double sampleRate);
  void reset();
  void render(float* left, float* right, int numSamples) noexcept;

  void setRunning(bool running) noexcept;
  bool isRunning() const noexcept { return running_.load(); }
  void setTempo(float bpm) noexcept;
  float tempo() const noexcept { return bpm_; }
  void setSwing(float amount) noexcept;
  float swing() const noexcept { return swing_; }
  void setAnalogDrift(bool enabled) noexcept { analogDrift_ = enabled; }
  void setPatternLength(std::uint8_t length) noexcept;
  std::uint8_t patternLength() const noexcept { return patternLength_.load(); }
  std::uint8_t currentStep() const noexcept { return currentStep_.load(); }
  void setPatternSlot(std::uint8_t slot) noexcept;
  std::uint8_t patternSlot() const noexcept { return patternSlot_.load(); }
  void setArrangementPattern(std::size_t position,
                             std::uint8_t patternSlot) noexcept;
  std::uint8_t arrangementPattern(std::size_t position) const noexcept;
  void setVariation(bool variation) noexcept;
  bool variation() const noexcept { return variation_.load(); }
  void setChainLength(std::uint8_t length) noexcept;
  std::uint8_t chainLength() const noexcept { return chainLength_.load(); }
  void setSongMode(bool enabled) noexcept { songMode_.store(enabled); }
  bool songMode() const noexcept { return songMode_.load(); }
  void setLiveCapture(bool enabled) noexcept { liveCapture_.store(enabled); }
  bool liveCapture() const noexcept { return liveCapture_.load(); }
  bool captureMidiNote(Instrument instrument, float velocity) noexcept;
  std::uint64_t triggerCount() const noexcept { return triggerCount_.load(); }

  Pattern pattern() const noexcept;
  Pattern pattern(std::uint8_t slot, bool variation) const noexcept;
  void setPattern(const Pattern& pattern) noexcept;
  void setPattern(std::uint8_t slot, bool variation,
                  const Pattern& pattern) noexcept;
  void setStep(Instrument instrument, std::size_t step,
               const Step& value) noexcept;
  void setStep(std::uint8_t slot, bool variation, Instrument instrument,
               std::size_t step, const Step& value) noexcept;
  void setVoiceParameters(Instrument instrument,
                          const VoiceParameters& parameters) noexcept;
  const VoiceParameters& voiceParameters(Instrument instrument) const noexcept;
  void setMasterParameters(const MasterParameters& parameters) noexcept;

  void trigger(Instrument instrument, float velocity,
               bool accent = false) noexcept;
  void loadSample(Instrument instrument, std::vector<float> monoSamples,
                  double sourceSampleRate = 48000.0);
  void loadSample(Instrument instrument, Engine engine,
                  std::vector<float> monoSamples,
                  double sourceSampleRate = 48000.0);
  void loadFactorySample(Instrument instrument, Engine engine,
                         std::vector<float> monoSamples,
                         double sourceSampleRate = 48000.0);
  void clearUserSamples() noexcept;
  bool hasSample(Instrument instrument,
                 Engine engine = Engine::PCM707) const noexcept;
  bool hasUserSample(Instrument instrument, Engine engine) const noexcept;
  std::vector<float> copySampleData(
      Instrument instrument, Engine engine = Engine::PCM707) const;
  std::vector<float> copyUserSampleData(Instrument instrument,
                                        Engine engine) const;
  double sampleSourceRate(
      Instrument instrument, Engine engine = Engine::PCM707) const noexcept;
  double userSampleSourceRate(Instrument instrument,
                              Engine engine) const noexcept;

  void setMidiClockMode(bool enabled) noexcept { midiClockMode_ = enabled; }
  void setHostSync(bool enabled) noexcept;
  void midiClockTick() noexcept;
  void midiStart() noexcept;
  void midiContinue() noexcept;
  void midiStop() noexcept;
  void setHostPosition(bool playing, double ppqPosition,
                       double bpm) noexcept;

private:
  struct Sample {
    std::vector<float> data;
    double sampleRate = 48000.0;
  };

  struct VoiceState {
    double phase = 0.0;
    double secondaryPhase = 0.0;
    double samplePosition = 0.0;
    double samplePlaybackRate = 1.0;
    float envelope = 0.0f;
    float noise = 0.0f;
    float filterState = 0.0f;
    float velocity = 0.0f;
    float decayCoefficient = 0.999f;
    float attackSamples = 24.0f;
    std::uint32_t ageSamples = 0;
    float pitchHz = 120.0f;
    int ratchetRemaining = 0;
    int ratchetIndex = 0;
    int ratchetCount = 1;
    int flamDelay = -1;
    bool active = false;
  };

  struct PendingHit {
    int samplesUntilTrigger = -1;
    float velocity = 0.0f;
    std::uint8_t ratchet = 1;
    bool accent = false;
    bool flam = false;
  };

  static constexpr std::size_t kDelayBufferSize = 192000;
  static constexpr std::size_t kStepFlagAccent = 32;
  static constexpr std::size_t kStepFlagFlam = 33;
  using VoiceStates =
      std::array<std::array<VoiceState, kEngineCount>, kInstrumentCount>;

  void advanceSequencer() noexcept;
  void enterStep(std::size_t stepIndex, bool transportSeek = false,
                 bool useHostPhase = false) noexcept;
  void scheduleStep(std::size_t slot, bool variation,
                    std::size_t stepIndex, int delaySamples,
                    bool allowNegativeTiming = false) noexcept;
  void scheduleUpcomingEarlyHit() noexcept;
  void processPendingHits() noexcept;
  void fireImmediateHits() noexcept;
  void firePendingHit(std::size_t instrument,
                      const PendingHit& hit) noexcept;
  void advancePatternCycle() noexcept;
  std::uint8_t slotForCycle(std::uint64_t cycle) const noexcept;
  void startVoice(Instrument instrument, Engine engine, float velocity,
                  bool accent) noexcept;
  static std::uint64_t packStep(const Step& step) noexcept;
  static Step unpackStep(std::uint64_t packed) noexcept;
  float renderVoice(Instrument instrument, Engine engine,
                    VoiceState& state) noexcept;
  float renderOscillator(Instrument instrument, Engine engine,
                         VoiceState& state, float envelope) noexcept;
  const Sample* activeSample(Instrument instrument,
                             Engine engine) const noexcept;
  float nextNoise(VoiceState& state) noexcept;
  static float clamp01(float value) noexcept;

  double sampleRate_ = 48000.0;
  float bpm_ = 120.0f;
  float swing_ = 0.0f;
  float clockPhaseSamples_ = 0.0f;
  float currentStepDuration_ = 6000.0f;
  std::uint64_t midiClockTicks_ = 0;
  std::uint64_t midiTransportStep_ = 0;
  std::int64_t lastHostStep_ = -1;
  std::uint64_t patternCycle_ = 0;
  std::atomic<std::uint64_t> triggerCount_{0};
  std::uint32_t randomState_ = 0x4d595df4u;
  std::atomic<bool> running_{false};
  bool pendingFirstStep_ = false;
  bool analogDrift_ = false;
  bool midiClockMode_ = false;
  bool hostSync_ = false;
  bool hostPlaying_ = false;
  bool songFinished_ = false;
  double hostPpqPosition_ = 0.0;
  double hostBpm_ = 120.0;
  double hostStepFraction_ = 0.0;
  std::atomic<std::uint8_t> currentStep_{0};
  std::atomic<std::uint8_t> patternLength_{16};
  std::atomic<std::uint8_t> patternSlot_{0};
  std::atomic<std::uint8_t> selectedPatternSlot_{0};
  std::atomic<bool> variation_{false};
  std::atomic<std::uint8_t> chainLength_{1};
  std::atomic<bool> songMode_{false};
  std::atomic<bool> liveCapture_{false};
  std::array<std::atomic<std::uint8_t>, kPatternCount> arrangement_{};
  using PatternSteps =
      std::array<std::array<std::atomic<std::uint64_t>, kMaxPatternSteps>,
                 kInstrumentCount>;
  std::array<std::array<PatternSteps, 2>, kPatternCount> patterns_{};
  std::array<std::array<PendingHit, 2>, kInstrumentCount> pendingHits_{};
  bool midiTransportRunning_ = false;
  std::array<VoiceParameters, kInstrumentCount> voices_{};
  std::array<std::array<Sample, kInstrumentCount>, kEngineCount>
      factorySamples_{};
  std::array<std::array<Sample, kInstrumentCount>, kEngineCount>
      userSamples_{};
  VoiceStates voiceStates_{};
  MasterParameters master_{};
  std::array<float, kDelayBufferSize> delayLeft_{};
  std::array<float, kDelayBufferSize> delayRight_{};
  std::size_t delayWritePosition_ = 0;
  std::size_t delayReadOffset_ = 13440;
  std::size_t delaySamples_ = 13440;
  float reverbStateLeft_ = 0.0f;
  float reverbStateRight_ = 0.0f;
  float compressorEnvelope_ = 0.0f;
  float equalizerLowLeft_ = 0.0f;
  float equalizerLowRight_ = 0.0f;
  float compressorAttackCoefficient_ = 0.0f;
  float compressorReleaseCoefficient_ = 0.0f;
  float equalizerLowGain_ = 1.0f;
  float equalizerHighGain_ = 1.0f;
  float bitCrusherLevels_ = 65536.0f;
};

} // namespace hadm
