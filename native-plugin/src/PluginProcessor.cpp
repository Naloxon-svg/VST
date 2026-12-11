#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <thread>

namespace {
constexpr int kFirstMidiNote = 36;
constexpr int kMaxSampleRate = 192000;
constexpr int kMaxSampleDurationSeconds = 12;
constexpr std::size_t kMaxEmbeddedSampleFrames =
    static_cast<std::size_t>(kMaxSampleRate * kMaxSampleDurationSeconds);
constexpr const char* kEmbeddedSampleFormat = "pcm16le-base64-v1";

struct FactorySampleDefinition {
  hadm::Engine engine;
  hadm::Instrument instrument;
  const char* resourceName;
  const char* displayName;
};

constexpr std::array<FactorySampleDefinition, 41> kFactorySampleDefinitions{{
    {hadm::Engine::PCM707, hadm::Instrument::Kick, "factory_707_kick_wav",
     "TR-707 Kick"},
    {hadm::Engine::PCM707, hadm::Instrument::Snare, "factory_707_snare_wav",
     "TR-707 Snare"},
    {hadm::Engine::PCM707, hadm::Instrument::LowTom, "factory_707_low_tom_wav",
     "TR-707 Low Tom"},
    {hadm::Engine::PCM707, hadm::Instrument::MidTom, "factory_707_mid_tom_wav",
     "TR-707 Mid Tom"},
    {hadm::Engine::PCM707, hadm::Instrument::HighTom,
     "factory_707_high_tom_wav", "TR-707 High Tom"},
    {hadm::Engine::PCM707, hadm::Instrument::ClosedHat,
     "factory_707_closed_hat_wav", "TR-707 Closed Hat"},
    {hadm::Engine::PCM707, hadm::Instrument::OpenHat,
     "factory_707_open_hat_wav", "TR-707 Open Hat"},
    {hadm::Engine::PCM707, hadm::Instrument::Crash, "factory_707_crash_wav",
     "TR-707 Crash"},
    {hadm::Engine::PCM707, hadm::Instrument::Ride, "factory_707_ride_wav",
     "TR-707 Ride"},
    {hadm::Engine::PCM707, hadm::Instrument::Clap, "factory_707_clap_wav",
     "TR-707 Hand Clap"},
    {hadm::Engine::PCM707, hadm::Instrument::Rimshot,
     "factory_707_rimshot_wav", "TR-707 Rimshot"},
    {hadm::Engine::PCM707, hadm::Instrument::Cowbell,
     "factory_707_cowbell_wav", "TR-707 Cowbell"},
    {hadm::Engine::PCM707, hadm::Instrument::Maracas,
     "factory_707_maracas_wav", "TR-707 Tambourine"},

    {hadm::Engine::Sampled808, hadm::Instrument::Kick, "factory_808_kick_wav",
     "TR-808 Kick Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::Snare,
     "factory_808_snare_wav", "TR-808 Snare Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::LowTom,
     "factory_808_low_tom_wav", "TR-808 Low Tom Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::MidTom,
     "factory_808_mid_tom_wav", "TR-808 Mid Tom Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::HighTom,
     "factory_808_high_tom_wav", "TR-808 High Tom Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::ClosedHat,
     "factory_808_closed_hat_wav", "TR-808 Closed Hat Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::OpenHat,
     "factory_808_open_hat_wav", "TR-808 Open Hat Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::Crash,
     "factory_808_crash_wav", "TR-808 Cymbal Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::Ride,
     "factory_808_ride_wav", "TR-808 Cymbal Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::Clap,
     "factory_808_clap_wav", "TR-808 Clap Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::Rimshot,
     "factory_808_rimshot_wav", "TR-808 Rimshot Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::Cowbell,
     "factory_808_cowbell_wav", "TR-808 Cowbell Sample"},
    {hadm::Engine::Sampled808, hadm::Instrument::Maracas,
     "factory_808_maracas_wav", "TR-808 Maracas Sample"},

    {hadm::Engine::Sampled909, hadm::Instrument::Kick, "factory_909_kick_wav",
     "TR-909 Kick"},
    {hadm::Engine::Sampled909, hadm::Instrument::Snare,
     "factory_909_snare_wav", "TR-909 Snare"},
    {hadm::Engine::Sampled909, hadm::Instrument::LowTom,
     "factory_909_low_tom_wav", "TR-909 Low Tom"},
    {hadm::Engine::Sampled909, hadm::Instrument::MidTom,
     "factory_909_mid_tom_wav", "TR-909 Mid Tom"},
    {hadm::Engine::Sampled909, hadm::Instrument::HighTom,
     "factory_909_high_tom_wav", "TR-909 High Tom"},
    {hadm::Engine::Sampled909, hadm::Instrument::ClosedHat,
     "factory_909_closed_hat_wav", "TR-909 Closed Hat"},
    {hadm::Engine::Sampled909, hadm::Instrument::OpenHat,
     "factory_909_open_hat_wav", "TR-909 Open Hat"},
    {hadm::Engine::Sampled909, hadm::Instrument::Crash,
     "factory_909_crash_wav", "TR-909 Crash"},
    {hadm::Engine::Sampled909, hadm::Instrument::Ride, "factory_909_ride_wav",
     "TR-909 Ride"},
    {hadm::Engine::Sampled909, hadm::Instrument::Clap, "factory_909_clap_wav",
     "TR-909 Hand Clap"},
    {hadm::Engine::Sampled909, hadm::Instrument::Rimshot,
     "factory_909_rimshot_wav", "TR-909 Rimshot"},

    {hadm::Engine::Hybrid909, hadm::Instrument::ClosedHat,
     "factory_909_closed_hat_wav", "TR-909 Closed Hat"},
    {hadm::Engine::Hybrid909, hadm::Instrument::OpenHat,
     "factory_909_open_hat_wav", "TR-909 Open Hat"},
    {hadm::Engine::Hybrid909, hadm::Instrument::Crash,
     "factory_909_crash_wav", "TR-909 Crash"},
    {hadm::Engine::Hybrid909, hadm::Instrument::Ride,
     "factory_909_ride_wav", "TR-909 Ride"},
}};

constexpr std::array<const char*, 16> kVoiceParameterNames{
    "engine", "level", "pitch", "decay", "attack", "tune", "tone",
    "transient", "saturation", "filter", "startOffset", "pan", "sendA",
    "sendB", "mute", "solo"};

class ScopedAudioPause {
public:
  ScopedAudioPause(juce::AudioProcessor& processor,
                   std::atomic<unsigned>& activeCallbacks)
      : processor_(processor), resumeAfterPause_(!processor.isSuspended()) {
    if (resumeAfterPause_)
      processor_.suspendProcessing(true);
    while (activeCallbacks.load(std::memory_order_acquire) != 0)
      std::this_thread::yield();
  }

  ~ScopedAudioPause() {
    if (resumeAfterPause_)
      processor_.suspendProcessing(false);
  }

private:
  juce::AudioProcessor& processor_;
  bool resumeAfterPause_;
};

juce::ValueTree patternToTree(const hadm::Pattern& pattern, int slot,
                              int variation) {
  juce::ValueTree patternTree("PATTERN");
  patternTree.setProperty("slot", slot, nullptr);
  patternTree.setProperty("variation", variation, nullptr);
  patternTree.setProperty("length", pattern.length, nullptr);
  for (std::size_t row = 0; row < hadm::kInstrumentCount; ++row) {
    for (std::size_t stepIndex = 0; stepIndex < hadm::kMaxPatternSteps;
         ++stepIndex) {
      const auto& step = pattern.steps[row][stepIndex];
      if (step.velocity == 0 && step.probability == 100 &&
          step.ratchet == 1 && step.microTiming == 0 && !step.accent &&
          !step.flam)
        continue;
      juce::ValueTree stepTree("STEP");
      stepTree.setProperty("row", static_cast<int>(row), nullptr);
      stepTree.setProperty("index", static_cast<int>(stepIndex), nullptr);
      stepTree.setProperty("velocity", step.velocity, nullptr);
      stepTree.setProperty("probability", step.probability, nullptr);
      stepTree.setProperty("ratchet", step.ratchet, nullptr);
      stepTree.setProperty("microTiming", step.microTiming, nullptr);
      stepTree.setProperty("accent", step.accent, nullptr);
      stepTree.setProperty("flam", step.flam, nullptr);
      patternTree.addChild(stepTree, -1, nullptr);
    }
  }
  return patternTree;
}

hadm::Pattern patternFromTree(const juce::ValueTree& tree) {
  hadm::Pattern pattern;
  const int length = static_cast<int>(tree.getProperty("length", 16));
  pattern.length =
      length == 32 || length == 64 ? static_cast<std::uint8_t>(length) : 16;
  for (const auto stepTree : tree) {
    if (!stepTree.hasType("STEP"))
      continue;
    const int row = static_cast<int>(stepTree.getProperty("row", -1));
    const int index = static_cast<int>(stepTree.getProperty("index", -1));
    if (row < 0 || row >= static_cast<int>(hadm::kInstrumentCount) ||
        index < 0 || index >= static_cast<int>(hadm::kMaxPatternSteps))
      continue;
    auto& step = pattern.steps[static_cast<std::size_t>(row)]
                              [static_cast<std::size_t>(index)];
    step.velocity = static_cast<std::uint8_t>(
        std::clamp(static_cast<int>(stepTree.getProperty("velocity", 0)), 0,
                   127));
    step.probability = static_cast<std::uint8_t>(
        std::clamp(static_cast<int>(stepTree.getProperty("probability", 100)),
                   0, 100));
    step.ratchet = static_cast<std::uint8_t>(
        std::clamp(static_cast<int>(stepTree.getProperty("ratchet", 1)), 1, 8));
    step.microTiming = static_cast<std::int8_t>(
        std::clamp(static_cast<int>(stepTree.getProperty("microTiming", 0)),
                   -24, 24));
    step.accent = static_cast<bool>(stepTree.getProperty("accent", false));
    step.flam = static_cast<bool>(stepTree.getProperty("flam", false));
  }
  return pattern;
}

juce::String encodePcm16(const std::vector<float>& samples) {
  juce::MemoryBlock bytes(samples.size() * 2);
  auto* output = static_cast<std::uint8_t*>(bytes.getData());
  for (std::size_t i = 0; i < samples.size(); ++i) {
    const auto bounded = std::clamp(std::isfinite(samples[i]) ? samples[i] : 0.0f,
                                    -1.0f, 1.0f);
    const auto signedSample = static_cast<std::int16_t>(
        std::lround(bounded * (bounded < 0.0f ? 32768.0f : 32767.0f)));
    const auto bits = static_cast<std::uint16_t>(signedSample);
    output[i * 2] = static_cast<std::uint8_t>(bits & 0xffu);
    output[i * 2 + 1] = static_cast<std::uint8_t>((bits >> 8u) & 0xffu);
  }
  return bytes.toBase64Encoding();
}

bool decodePcm16(const juce::String& encoded, std::vector<float>& samples) {
  if (encoded.isEmpty() ||
      encoded.length() > static_cast<int>(kMaxEmbeddedSampleFrames * 4))
    return false;
  juce::MemoryBlock bytes;
  if (!bytes.fromBase64Encoding(encoded) || bytes.getSize() == 0 ||
      bytes.getSize() % 2 != 0 ||
      bytes.getSize() / 2 > kMaxEmbeddedSampleFrames)
    return false;
  const auto* input = static_cast<const std::uint8_t*>(bytes.getData());
  samples.resize(bytes.getSize() / 2);
  for (std::size_t i = 0; i < samples.size(); ++i) {
    const auto bits = static_cast<std::uint16_t>(input[i * 2]) |
                      (static_cast<std::uint16_t>(input[i * 2 + 1]) << 8u);
    const auto value = static_cast<std::int16_t>(bits);
    samples[i] = value < 0 ? static_cast<float>(value) / 32768.0f
                           : static_cast<float>(value) / 32767.0f;
  }
  return true;
}

juce::String instrumentPrefix(std::size_t instrument) {
  return "voice" + juce::String(static_cast<int>(instrument)) + "_";
}

std::uint8_t engineMaskFromChoice(int choice) noexcept {
  switch (choice) {
  case 0:
    return 1u << static_cast<unsigned>(hadm::Engine::PCM707);
  case 1:
    return 1u << static_cast<unsigned>(hadm::Engine::Analog808);
  case 2:
    return 1u << static_cast<unsigned>(hadm::Engine::Hybrid909);
  case 3:
    return 0x07u;
  case 4:
    return 1u << static_cast<unsigned>(hadm::Engine::Sampled808);
  case 5:
    return 1u << static_cast<unsigned>(hadm::Engine::Sampled909);
  default:
    return static_cast<std::uint8_t>((1u << hadm::kEngineCount) - 1u);
  }
}

} // namespace

juce::String HybridAnalogDrumMachineProcessor::voiceParameterId(
    std::size_t instrument, const juce::String& name) {
  return instrumentPrefix(instrument) + name;
}

juce::AudioProcessorValueTreeState::ParameterLayout
HybridAnalogDrumMachineProcessor::createParameterLayout() {
  using namespace juce;
  AudioProcessorValueTreeState::ParameterLayout layout;
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"bpm", 1}, "Tempo", NormalisableRange<float>(40.0f, 300.0f),
      120.0f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"swing", 1}, "Swing",
      NormalisableRange<float>(0.0f, 0.6f), 0.0f));
  layout.add(std::make_unique<AudioParameterChoice>(
      ParameterID{"patternLength", 1}, "Pattern Length",
      StringArray{"16", "32", "64"}, 0));
  layout.add(std::make_unique<AudioParameterBool>(
      ParameterID{"running", 1}, "Sequencer Running", false));
  layout.add(std::make_unique<AudioParameterBool>(
      ParameterID{"analogDrift", 1}, "Analog Drift", true));
  layout.add(std::make_unique<AudioParameterBool>(
      ParameterID{"midiClock", 1}, "MIDI Clock Input", false));
  layout.add(std::make_unique<AudioParameterBool>(
      ParameterID{"hostSync", 1}, "DAW Transport Sync", true));
  layout.add(std::make_unique<AudioParameterChoice>(
      ParameterID{"patternSlot", 1}, "Pattern",
      StringArray{"1", "2", "3", "4", "5", "6", "7", "8"}, 0));
  layout.add(std::make_unique<AudioParameterBool>(
      ParameterID{"variation", 1}, "Pattern Variation B", false));
  layout.add(std::make_unique<AudioParameterChoice>(
      ParameterID{"chainLength", 1}, "Pattern Chain Length",
      StringArray{"1", "2", "4", "8"}, 0));
  layout.add(std::make_unique<AudioParameterBool>(
      ParameterID{"songMode", 1}, "Song Mode", false));
  layout.add(std::make_unique<AudioParameterBool>(
      ParameterID{"liveCapture", 1}, "Live MIDI Capture", false));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"masterLevel", 1}, "Master Level",
      NormalisableRange<float>(0.0f, 1.0f), 0.78f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"masterDrive", 1}, "Master Saturation",
      NormalisableRange<float>(0.0f, 1.0f), 0.08f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"masterWidth", 1}, "Stereo Width",
      NormalisableRange<float>(0.0f, 2.0f), 1.0f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"delayMix", 1}, "Delay",
      NormalisableRange<float>(0.0f, 1.0f), 0.0f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"delayTime", 1}, "Delay Time",
      NormalisableRange<float>(0.02f, 1.5f), 0.28f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"reverbMix", 1}, "Reverb",
      NormalisableRange<float>(0.0f, 1.0f), 0.0f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"bitCrush", 1}, "Bit Crusher",
      NormalisableRange<float>(0.0f, 1.0f), 0.0f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"busCompression", 1}, "Bus Compression",
      NormalisableRange<float>(0.0f, 1.0f), 0.0f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"lowEQ", 1}, "Master Low EQ",
      NormalisableRange<float>(0.0f, 1.0f), 0.5f));
  layout.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"highEQ", 1}, "Master High EQ",
      NormalisableRange<float>(0.0f, 1.0f), 0.5f));

  const StringArray engines{"707 PCM", "808 Circuit", "909 Hybrid",
                            "Layered", "808 Samples", "909 Samples"};
  for (std::size_t i = 0; i < hadm::kInstrumentCount; ++i) {
    const auto prefix = instrumentPrefix(i);
    const auto label = String(hadm::kInstrumentNames[i].data());
    layout.add(std::make_unique<AudioParameterChoice>(
        ParameterID{prefix + "engine", 1}, label + " Engine", engines, 1));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "level", 1}, label + " Level",
        NormalisableRange<float>(0.0f, 1.0f), 0.8f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "pitch", 1}, label + " Pitch",
        NormalisableRange<float>(-24.0f, 24.0f), 0.0f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "decay", 1}, label + " Decay",
        NormalisableRange<float>(0.0f, 1.0f), 0.55f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "attack", 1}, label + " Attack",
        NormalisableRange<float>(0.0f, 1.0f), 0.0f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "tune", 1}, label + " Tune",
        NormalisableRange<float>(0.0f, 1.0f), 0.5f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "tone", 1}, label + " Tone",
        NormalisableRange<float>(0.0f, 1.0f), 0.62f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "transient", 1}, label + " Transient",
        NormalisableRange<float>(0.0f, 1.0f), 0.35f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "saturation", 1}, label + " Saturation",
        NormalisableRange<float>(0.0f, 1.0f), 0.12f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "filter", 1}, label + " Filter",
        NormalisableRange<float>(0.0f, 1.0f), 1.0f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "startOffset", 1}, label + " Sample Start",
        NormalisableRange<float>(0.0f, 1.0f), 0.0f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "pan", 1}, label + " Pan",
        NormalisableRange<float>(-1.0f, 1.0f), 0.0f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "sendA", 1}, label + " Send A",
        NormalisableRange<float>(0.0f, 1.0f), 1.0f));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{prefix + "sendB", 1}, label + " Send B",
        NormalisableRange<float>(0.0f, 1.0f), 1.0f));
    layout.add(std::make_unique<AudioParameterBool>(
        ParameterID{prefix + "mute", 1}, label + " Mute", false));
    layout.add(std::make_unique<AudioParameterBool>(
        ParameterID{prefix + "solo", 1}, label + " Solo", false));
  }
  return layout;
}

HybridAnalogDrumMachineProcessor::HybridAnalogDrumMachineProcessor()
    : AudioProcessor(BusesProperties().withOutput(
          "Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout()) {
  formatManager_.registerBasicFormats();
  loadFactorySamples();
  const auto raw = [this](const juce::String& id) {
    return parameters.getRawParameterValue(id);
  };
  bpmParameter_ = raw("bpm");
  swingParameter_ = raw("swing");
  lengthParameter_ = raw("patternLength");
  runningParameter_ = raw("running");
  driftParameter_ = raw("analogDrift");
  midiClockParameter_ = raw("midiClock");
  hostSyncParameter_ = raw("hostSync");
  patternSlotParameter_ = raw("patternSlot");
  variationParameter_ = raw("variation");
  chainLengthParameter_ = raw("chainLength");
  songModeParameter_ = raw("songMode");
  liveCaptureParameter_ = raw("liveCapture");
  masterLevelParameter_ = raw("masterLevel");
  masterDriveParameter_ = raw("masterDrive");
  masterWidthParameter_ = raw("masterWidth");
  delayMixParameter_ = raw("delayMix");
  delayTimeParameter_ = raw("delayTime");
  reverbMixParameter_ = raw("reverbMix");
  bitCrushParameter_ = raw("bitCrush");
  busCompressionParameter_ = raw("busCompression");
  lowEQParameter_ = raw("lowEQ");
  highEQParameter_ = raw("highEQ");

  for (std::size_t i = 0; i < hadm::kInstrumentCount; ++i) {
    auto& refs = voiceParameters_[i];
    const auto prefix = instrumentPrefix(i);
    refs.level = raw(prefix + "level");
    refs.pitch = raw(prefix + "pitch");
    refs.decay = raw(prefix + "decay");
    refs.attack = raw(prefix + "attack");
    refs.tune = raw(prefix + "tune");
    refs.tone = raw(prefix + "tone");
    refs.transient = raw(prefix + "transient");
    refs.saturation = raw(prefix + "saturation");
    refs.filter = raw(prefix + "filter");
    refs.startOffset = raw(prefix + "startOffset");
    refs.pan = raw(prefix + "pan");
    refs.sendA = raw(prefix + "sendA");
    refs.sendB = raw(prefix + "sendB");
    refs.mute = raw(prefix + "mute");
    refs.solo = raw(prefix + "solo");
    refs.engine = raw(prefix + "engine");
  }
}

void HybridAnalogDrumMachineProcessor::loadFactorySamples() {
  for (const auto& definition : kFactorySampleDefinitions) {
    int resourceSize = 0;
    const auto* resource =
        BinaryData::getNamedResource(definition.resourceName, resourceSize);
    if (resource == nullptr || resourceSize <= 0)
      continue;

    auto stream = std::make_unique<juce::MemoryInputStream>(
        resource, static_cast<std::size_t>(resourceSize), false);
    std::unique_ptr<juce::AudioFormatReader> reader(
        formatManager_.createReaderFor(std::move(stream)));
    if (reader == nullptr || reader->sampleRate < 8000.0 ||
        reader->sampleRate > kMaxSampleRate || reader->numChannels == 0)
      continue;

    const auto frames = static_cast<int>(std::min<juce::int64>(
        reader->lengthInSamples,
        static_cast<juce::int64>(reader->sampleRate * 12.0)));
    if (frames <= 0)
      continue;
    juce::AudioBuffer<float> decoded(static_cast<int>(reader->numChannels),
                                     frames);
    if (!reader->read(&decoded, 0, frames, 0, true, true))
      continue;

    const int channels = std::max(1, decoded.getNumChannels());
    std::vector<float> mono(static_cast<std::size_t>(frames), 0.0f);
    for (int frame = 0; frame < frames; ++frame) {
      float total = 0.0f;
      for (int channel = 0; channel < channels; ++channel)
        total += decoded.getSample(channel, frame);
      mono[static_cast<std::size_t>(frame)] =
          total / static_cast<float>(channels);
    }

    const auto engineIndex = static_cast<std::size_t>(definition.engine);
    const auto instrumentIndex =
        static_cast<std::size_t>(definition.instrument);
    core_.loadFactorySample(definition.instrument, definition.engine,
                            std::move(mono), reader->sampleRate);
    factorySampleNames_[engineIndex][instrumentIndex] = definition.displayName;
  }
}

float HybridAnalogDrumMachineProcessor::parameterValue(
    std::atomic<float>* parameter, float fallback) const noexcept {
  return parameter != nullptr ? parameter->load() : fallback;
}

void HybridAnalogDrumMachineProcessor::prepareToPlay(double sampleRate,
                                                     int) {
  core_.prepare(sampleRate);
}

void HybridAnalogDrumMachineProcessor::releaseResources() { core_.reset(); }

bool HybridAnalogDrumMachineProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const {
  const auto output = layouts.getMainOutputChannelSet();
  return output == juce::AudioChannelSet::stereo() ||
         output == juce::AudioChannelSet::mono();
}

void HybridAnalogDrumMachineProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
  juce::ScopedNoDenormals noDenormals;
  buffer.clear();
  activeAudioCallbacks_.fetch_add(1, std::memory_order_acq_rel);
  struct CallbackExit {
    std::atomic<unsigned>& active;
    ~CallbackExit() { active.fetch_sub(1, std::memory_order_acq_rel); }
  } callbackExit{activeAudioCallbacks_};
  if (isSuspended() || buffer.getNumChannels() == 0)
    return;

  core_.setTempo(parameterValue(bpmParameter_, 120.0f));
  core_.setSwing(parameterValue(swingParameter_));
  const int lengthChoice =
      static_cast<int>(parameterValue(lengthParameter_, 0.0f));
  core_.setPatternLength(lengthChoice == 0 ? 16 : (lengthChoice == 1 ? 32 : 64));
  core_.setAnalogDrift(parameterValue(driftParameter_) >= 0.5f);
  core_.setMidiClockMode(parameterValue(midiClockParameter_) >= 0.5f);
  const int selectedPattern = std::clamp(
      static_cast<int>(parameterValue(patternSlotParameter_)), 0,
      static_cast<int>(hadm::kPatternCount) - 1);
  if (selectedPattern != lastPatternSlotParameter_) {
    core_.setPatternSlot(static_cast<std::uint8_t>(selectedPattern));
    lastPatternSlotParameter_ = selectedPattern;
  }
  core_.setVariation(parameterValue(variationParameter_) >= 0.5f);
  const int chainChoice =
      static_cast<int>(parameterValue(chainLengthParameter_));
  core_.setChainLength(chainChoice == 0 ? 1 : (chainChoice == 1 ? 2
                                            : chainChoice == 2 ? 4
                                                               : 8));
  core_.setSongMode(parameterValue(songModeParameter_) >= 0.5f);
  core_.setLiveCapture(parameterValue(liveCaptureParameter_) >= 0.5f);

  hadm::MasterParameters master;
  master.level = parameterValue(masterLevelParameter_, 0.78f);
  master.drive = parameterValue(masterDriveParameter_, 0.08f);
  master.width = parameterValue(masterWidthParameter_, 1.0f);
  master.delayMix = parameterValue(delayMixParameter_);
  master.delayTime = parameterValue(delayTimeParameter_, 0.28f);
  master.reverbMix = parameterValue(reverbMixParameter_);
  master.bitCrush = parameterValue(bitCrushParameter_);
  master.busCompression = parameterValue(busCompressionParameter_);
  master.lowEQ = parameterValue(lowEQParameter_, 0.5f);
  master.highEQ = parameterValue(highEQParameter_, 0.5f);
  core_.setMasterParameters(master);

  for (std::size_t i = 0; i < hadm::kInstrumentCount; ++i) {
    const auto& refs = voiceParameters_[i];
    hadm::VoiceParameters voice;
    voice.level = parameterValue(refs.level, 0.8f);
    voice.pitch = parameterValue(refs.pitch);
    voice.decay = parameterValue(refs.decay, 0.55f);
    voice.attack = parameterValue(refs.attack);
    voice.tune = parameterValue(refs.tune, 0.5f);
    voice.tone = parameterValue(refs.tone, 0.62f);
    voice.transient = parameterValue(refs.transient, 0.35f);
    voice.saturation = parameterValue(refs.saturation, 0.12f);
    voice.filter = parameterValue(refs.filter, 1.0f);
    voice.startOffset = parameterValue(refs.startOffset);
    voice.pan = parameterValue(refs.pan);
    voice.sendA = parameterValue(refs.sendA);
    voice.sendB = parameterValue(refs.sendB);
    voice.mute = parameterValue(refs.mute) >= 0.5f;
    voice.solo = parameterValue(refs.solo) >= 0.5f;
    voice.engineMask = engineMaskFromChoice(
        static_cast<int>(parameterValue(refs.engine, 1.0f)));
    core_.setVoiceParameters(static_cast<hadm::Instrument>(i), voice);
  }

  bool hostPositionAvailable = false;
  if (parameterValue(hostSyncParameter_, 1.0f) >= 0.5f) {
    if (auto* audioPlayHead = getPlayHead()) {
      if (const auto position = audioPlayHead->getPosition()) {
        const auto bpm = position->getBpm();
        const auto ppq = position->getPpqPosition();
        if (bpm.hasValue() && ppq.hasValue()) {
          core_.setHostPosition(position->getIsPlaying(), *ppq, *bpm);
          hostPositionAvailable = true;
        }
      }
    }
  }
  if (!hostPositionAvailable) {
    core_.setHostSync(false);
    core_.setRunning(parameterValue(runningParameter_) >= 0.5f ||
                     midiTransportRunning_);
  }

  auto* left = buffer.getWritePointer(0);
  auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : left;
  int rendered = 0;
  for (const auto metadata : midiMessages) {
    const int eventPosition =
        std::max(rendered, std::min(buffer.getNumSamples(),
                                    metadata.samplePosition));
    if (eventPosition > rendered) {
      core_.render(left + rendered, right + rendered, eventPosition - rendered);
      rendered = eventPosition;
    }
    const auto message = metadata.getMessage();
    if (message.isNoteOn()) {
      const int note = message.getNoteNumber() - kFirstMidiNote;
      if (note >= 0 && note < static_cast<int>(hadm::kInstrumentCount)) {
        core_.captureMidiNote(static_cast<hadm::Instrument>(note),
                              message.getFloatVelocity());
        core_.trigger(static_cast<hadm::Instrument>(note),
                      message.getFloatVelocity());
      }
    } else if (message.isMidiClock()) {
      core_.midiClockTick();
    } else if (message.isMidiStart()) {
      core_.midiStart();
      midiTransportRunning_ = true;
    } else if (message.isMidiContinue()) {
      core_.midiContinue();
      midiTransportRunning_ = true;
    } else if (message.isMidiStop()) {
      core_.midiStop();
      midiTransportRunning_ = false;
    }
  }
  if (rendered < buffer.getNumSamples())
    core_.render(left + rendered, right + rendered,
                 buffer.getNumSamples() - rendered);
  midiMessages.clear();
}

juce::AudioProcessorEditor*
HybridAnalogDrumMachineProcessor::createEditor() {
  return new HybridAnalogDrumMachineEditor(*this);
}

const juce::String
HybridAnalogDrumMachineProcessor::getProgramName(int index) {
  static const std::array<const char*, 4> names{
      "Basic 4/4", "Four on Floor", "Break Pattern", "Sparse Electro"};
  return juce::String(names[static_cast<std::size_t>(
      std::clamp(index, 0, static_cast<int>(names.size()) - 1))]);
}

void HybridAnalogDrumMachineProcessor::setCurrentProgram(int index) {
  currentProgram_ = std::clamp(index, 0, 3);
  hadm::Pattern pattern;
  pattern.length = 16;
  const auto hit = [&pattern](hadm::Instrument instrument, int step,
                              std::uint8_t velocity, bool accent = false,
                              std::uint8_t probability = 100,
                              std::uint8_t ratchet = 1) {
    auto& cell =
        pattern.steps[static_cast<std::size_t>(instrument)]
                     [static_cast<std::size_t>(step)];
    cell.velocity = velocity;
    cell.accent = accent;
    cell.probability = probability;
    cell.ratchet = ratchet;
  };

  switch (currentProgram_) {
  case 0:
    hit(hadm::Instrument::Kick, 0, 120, true);
    hit(hadm::Instrument::Kick, 8, 112);
    hit(hadm::Instrument::Snare, 4, 112, true);
    hit(hadm::Instrument::Snare, 12, 116, true);
    for (int step = 0; step < 16; step += 2)
      hit(hadm::Instrument::ClosedHat, step, 74, step == 0 || step == 8);
    break;
  case 1:
    for (int step = 0; step < 16; step += 4)
      hit(hadm::Instrument::Kick, step, 118, step == 0 || step == 8);
    hit(hadm::Instrument::Snare, 4, 110, true);
    hit(hadm::Instrument::Snare, 12, 110, true);
    for (int step = 0; step < 16; ++step)
      hit(hadm::Instrument::ClosedHat, step,
          static_cast<std::uint8_t>(step % 4 == 2 ? 68 : 88),
          step % 4 == 0);
    break;
  case 2:
    hit(hadm::Instrument::Kick, 0, 118, true);
    hit(hadm::Instrument::Kick, 7, 82, false, 78);
    hit(hadm::Instrument::Kick, 10, 106);
    hit(hadm::Instrument::Snare, 4, 116, true);
    hit(hadm::Instrument::Snare, 12, 118, true);
    hit(hadm::Instrument::Snare, 15, 56, false, 66);
    for (int step = 0; step < 16; step += 2)
      hit(hadm::Instrument::ClosedHat, step,
          static_cast<std::uint8_t>(step % 4 == 2 ? 62 : 86));
    break;
  case 3:
    hit(hadm::Instrument::Kick, 0, 116, true);
    hit(hadm::Instrument::Kick, 10, 104);
    hit(hadm::Instrument::Snare, 6, 108, true);
    hit(hadm::Instrument::Snare, 14, 114, true);
    hit(hadm::Instrument::OpenHat, 3, 82);
    hit(hadm::Instrument::OpenHat, 11, 88, true);
    hit(hadm::Instrument::Cowbell, 2, 80, false, 92, 2);
    hit(hadm::Instrument::Cowbell, 10, 84, false, 92, 2);
    break;
  }
  core_.setPattern(pattern);
  if (auto* length = parameters.getParameter("patternLength"))
    length->setValueNotifyingHost(0.0f);
}

void HybridAnalogDrumMachineProcessor::getStateInformation(
    juce::MemoryBlock& destinationData) {
  const auto state = createFullStateTree();
  if (const auto xml = state.createXml())
    copyXmlToBinary(*xml, destinationData);
}

void HybridAnalogDrumMachineProcessor::setStateInformation(const void* data,
                                                           int sizeInBytes) {
  const auto xml = getXmlFromBinary(data, sizeInBytes);
  if (xml == nullptr)
    return;
  auto state = juce::ValueTree::fromXml(*xml);
  if (state.isValid())
    restoreFullStateTree(state);
}

juce::ValueTree HybridAnalogDrumMachineProcessor::createSequencerTree() const {
  juce::ValueTree sequencerTree("HADM_SEQUENCER");
  for (std::uint8_t slot = 0; slot < hadm::kPatternCount; ++slot)
    for (int variation = 0; variation < 2; ++variation)
      sequencerTree.addChild(
          patternToTree(core_.pattern(slot, variation != 0),
                        static_cast<int>(slot), variation),
          -1, nullptr);
  return sequencerTree;
}

juce::ValueTree HybridAnalogDrumMachineProcessor::createSampleTree() const {
  juce::ValueTree sampleBank("HADM_SAMPLES");
  sampleBank.setProperty("format", kEmbeddedSampleFormat, nullptr);
  for (std::size_t engine = 0; engine < hadm::kEngineCount; ++engine) {
    for (std::size_t i = 0; i < hadm::kInstrumentCount; ++i) {
      const auto instrument = static_cast<hadm::Instrument>(i);
      const auto engineType = static_cast<hadm::Engine>(engine);
      if (!core_.hasUserSample(instrument, engineType))
        continue;
      const auto samples = core_.copyUserSampleData(instrument, engineType);
      juce::ValueTree sampleTree("SAMPLE");
      sampleTree.setProperty("engine", static_cast<int>(engine), nullptr);
      sampleTree.setProperty("instrument", static_cast<int>(i), nullptr);
      sampleTree.setProperty(
          "sampleRate", core_.userSampleSourceRate(instrument, engineType),
          nullptr);
      sampleTree.setProperty("name", sampleNames_[engine][i], nullptr);
      sampleTree.setProperty("data", encodePcm16(samples), nullptr);
      sampleBank.addChild(sampleTree, -1, nullptr);
    }
  }
  return sampleBank;
}

juce::ValueTree HybridAnalogDrumMachineProcessor::createFullStateTree() {
  const juce::ScopedLock stateLock(sampleStateLock_);
  ScopedAudioPause audioPause(*this, activeAudioCallbacks_);
  auto state = parameters.copyState();
  state.setProperty("factoryProgram", currentProgram_, nullptr);
  state.addChild(createSequencerTree(), -1, nullptr);
  state.addChild(createSampleTree(), -1, nullptr);
  juce::ValueTree arrangementTree("HADM_ARRANGEMENT");
  for (std::size_t position = 0; position < hadm::kPatternCount; ++position) {
    juce::ValueTree positionTree("POSITION");
    positionTree.setProperty("index", static_cast<int>(position), nullptr);
    positionTree.setProperty(
        "pattern", static_cast<int>(core_.arrangementPattern(position)), nullptr);
    arrangementTree.addChild(positionTree, -1, nullptr);
  }
  state.addChild(arrangementTree, -1, nullptr);
  return state;
}

bool HybridAnalogDrumMachineProcessor::restoreSamples(
    const juce::ValueTree& sampleTree) {
  using EngineSamples = std::array<std::vector<float>, hadm::kInstrumentCount>;
  std::array<EngineSamples, hadm::kEngineCount> decodedSamples;
  std::array<std::array<double, hadm::kInstrumentCount>, hadm::kEngineCount>
      sampleRates{};
  std::array<std::array<juce::String, hadm::kInstrumentCount>,
             hadm::kEngineCount>
      names{};
  std::array<std::array<bool, hadm::kInstrumentCount>, hadm::kEngineCount>
      seen{};

  if (sampleTree.isValid()) {
    if (sampleTree.getProperty("format").toString() != kEmbeddedSampleFormat)
      return false;
    for (const auto child : sampleTree) {
      if (!child.hasType("SAMPLE"))
        continue;
      const int engine =
          static_cast<int>(child.getProperty("engine", 0));
      const int instrument =
          static_cast<int>(child.getProperty("instrument", -1));
      const double sampleRate =
          static_cast<double>(child.getProperty("sampleRate", 0.0));
      if (engine < 0 || engine >= static_cast<int>(hadm::kEngineCount) ||
          instrument < 0 ||
          instrument >= static_cast<int>(hadm::kInstrumentCount) ||
          seen[static_cast<std::size_t>(engine)]
              [static_cast<std::size_t>(instrument)] ||
          !std::isfinite(sampleRate) ||
          sampleRate < 8000.0 || sampleRate > kMaxSampleRate)
        return false;
      auto& samples =
          decodedSamples[static_cast<std::size_t>(engine)]
                        [static_cast<std::size_t>(instrument)];
      if (!decodePcm16(child.getProperty("data").toString(), samples))
        return false;
      seen[static_cast<std::size_t>(engine)]
          [static_cast<std::size_t>(instrument)] = true;
      sampleRates[static_cast<std::size_t>(engine)]
                 [static_cast<std::size_t>(instrument)] = sampleRate;
      names[static_cast<std::size_t>(engine)]
           [static_cast<std::size_t>(instrument)] =
          child.getProperty("name").toString();
    }
  }

  core_.clearUserSamples();
  for (std::size_t engine = 0; engine < hadm::kEngineCount; ++engine) {
    for (std::size_t i = 0; i < hadm::kInstrumentCount; ++i) {
      sampleNames_[engine][i].clear();
      if (!seen[engine][i])
        continue;
      core_.loadSample(static_cast<hadm::Instrument>(i),
                       static_cast<hadm::Engine>(engine),
                       std::move(decodedSamples[engine][i]),
                       sampleRates[engine][i]);
      sampleNames_[engine][i] = names[engine][i];
    }
  }
  return true;
}

bool HybridAnalogDrumMachineProcessor::restoreFullStateTree(
    juce::ValueTree state) {
  if (!state.hasType("PARAMETERS"))
    return false;
  const juce::ScopedLock stateLock(sampleStateLock_);
  ScopedAudioPause audioPause(*this, activeAudioCallbacks_);

  if (!restoreSamples(state.getChildWithName("HADM_SAMPLES")))
    return false;
  for (std::size_t position = 0; position < hadm::kPatternCount; ++position)
    core_.setArrangementPattern(position, static_cast<std::uint8_t>(position));
  const auto arrangementTree = state.getChildWithName("HADM_ARRANGEMENT");
  if (arrangementTree.isValid()) {
    for (const auto positionTree : arrangementTree) {
      if (!positionTree.hasType("POSITION"))
        continue;
      const int position = static_cast<int>(positionTree.getProperty("index", -1));
      const int pattern = static_cast<int>(positionTree.getProperty("pattern", -1));
      if (position < 0 || position >= static_cast<int>(hadm::kPatternCount) ||
          pattern < 0 || pattern >= static_cast<int>(hadm::kPatternCount))
        continue;
      core_.setArrangementPattern(static_cast<std::size_t>(position),
                                  static_cast<std::uint8_t>(pattern));
    }
    state.removeChild(arrangementTree, nullptr);
  }
  currentProgram_ = std::clamp(
      static_cast<int>(state.getProperty("factoryProgram", 0)), 0, 3);
  const auto sequencerTree = state.getChildWithName("HADM_SEQUENCER");
  if (sequencerTree.isValid()) {
    for (const auto patternTree : sequencerTree) {
      if (!patternTree.hasType("PATTERN"))
        continue;
      const int slot = static_cast<int>(patternTree.getProperty("slot", -1));
      const int variation =
          static_cast<int>(patternTree.getProperty("variation", 0));
      if (slot < 0 || slot >= static_cast<int>(hadm::kPatternCount) ||
          variation < 0 || variation > 1)
        continue;
      core_.setPattern(static_cast<std::uint8_t>(slot), variation != 0,
                       patternFromTree(patternTree));
    }
    state.removeChild(state.getChildWithName("HADM_SEQUENCER"), nullptr);
  } else {
    const auto legacyPatternTree = state.getChildWithName("HADM_PATTERN");
    if (legacyPatternTree.isValid()) {
      const int slot = std::clamp(
          static_cast<int>(state.getProperty("patternSlot", 0)), 0,
          static_cast<int>(hadm::kPatternCount) - 1);
      const bool variation =
          static_cast<bool>(state.getProperty("variation", false));
      core_.setPattern(static_cast<std::uint8_t>(slot), variation,
                       patternFromTree(legacyPatternTree));
      state.removeChild(legacyPatternTree, nullptr);
    }
  }

  const auto sampleTree = state.getChildWithName("HADM_SAMPLES");
  if (sampleTree.isValid())
    state.removeChild(sampleTree, nullptr);
  parameters.replaceState(state);
  lastPatternSlotParameter_ = -1;
  return true;
}

bool HybridAnalogDrumMachineProcessor::restoreKitTree(
    const juce::ValueTree& kitTree) {
  if (!kitTree.hasType("HADM_KIT") ||
      static_cast<int>(kitTree.getProperty("version", 0)) != 1)
    return false;
  const juce::ScopedLock stateLock(sampleStateLock_);
  ScopedAudioPause audioPause(*this, activeAudioCallbacks_);
  if (!restoreSamples(kitTree.getChildWithName("HADM_SAMPLES")))
    return false;

  for (const auto voiceTree : kitTree) {
    if (!voiceTree.hasType("VOICE"))
      continue;
    const int instrument =
        static_cast<int>(voiceTree.getProperty("instrument", -1));
    if (instrument < 0 ||
        instrument >= static_cast<int>(hadm::kInstrumentCount))
      continue;
    for (const auto voiceParameterTree : voiceTree) {
      if (!voiceParameterTree.hasType("PARAM"))
        continue;
      const auto name = voiceParameterTree.getProperty("name").toString();
      if (std::find_if(kVoiceParameterNames.begin(), kVoiceParameterNames.end(),
                       [&name](const char* candidate) {
                         return name == candidate;
                       }) == kVoiceParameterNames.end())
        continue;
      const auto id = voiceParameterId(static_cast<std::size_t>(instrument), name);
      if (auto* parameter = parameters.getParameter(id)) {
        const auto value =
            static_cast<float>(voiceParameterTree.getProperty("value", 0.0f));
        parameter->setValueNotifyingHost(
            parameter->getNormalisableRange().convertTo0to1(value));
      }
    }
  }
  return true;
}

bool HybridAnalogDrumMachineProcessor::restorePatternPresetTree(
    const juce::ValueTree& presetTree) {
  if (!presetTree.hasType("HADM_PATTERN_PRESET") ||
      static_cast<int>(presetTree.getProperty("version", 0)) != 1)
    return false;
  const auto patternTree = presetTree.getChildWithName("PATTERN");
  if (!patternTree.isValid())
    return false;
  const int slot = static_cast<int>(patternTree.getProperty("slot", -1));
  const int variation =
      static_cast<int>(patternTree.getProperty("variation", 0));
  if (slot < 0 || slot >= static_cast<int>(hadm::kPatternCount) ||
      variation < 0 || variation > 1)
    return false;
  core_.setPattern(static_cast<std::uint8_t>(slot), variation != 0,
                   patternFromTree(patternTree));
  if (auto* slotParameter = parameters.getParameter("patternSlot")) {
    slotParameter->setValueNotifyingHost(
        slotParameter->getNormalisableRange().convertTo0to1(
            static_cast<float>(slot)));
  }
  if (auto* variationParameter = parameters.getParameter("variation")) {
    variationParameter->setValueNotifyingHost(
        variationParameter->getNormalisableRange().convertTo0to1(
            static_cast<float>(variation)));
  }
  lastPatternSlotParameter_ = -1;
  return true;
}

bool HybridAnalogDrumMachineProcessor::writeTreeToFile(
    const juce::ValueTree& tree, const juce::File& file) const {
  const auto xml = tree.createXml();
  return xml != nullptr && xml->writeTo(file);
}

juce::ValueTree
HybridAnalogDrumMachineProcessor::readTreeFromFile(const juce::File& file) const {
  if (!file.existsAsFile() || file.getSize() <= 0 ||
      file.getSize() > 128LL * 1024LL * 1024LL)
    return {};
  juce::XmlDocument document(file);
  std::unique_ptr<juce::XmlElement> xml(document.getDocumentElement());
  return xml != nullptr ? juce::ValueTree::fromXml(*xml) : juce::ValueTree{};
}

bool HybridAnalogDrumMachineProcessor::saveUserPreset(const juce::File& file) {
  return writeTreeToFile(createFullStateTree(), file);
}

bool HybridAnalogDrumMachineProcessor::loadUserPreset(const juce::File& file) {
  return restoreFullStateTree(readTreeFromFile(file));
}

bool HybridAnalogDrumMachineProcessor::saveDrumKit(const juce::File& file) {
  const juce::ScopedLock stateLock(sampleStateLock_);
  ScopedAudioPause audioPause(*this, activeAudioCallbacks_);
  juce::ValueTree kitTree("HADM_KIT");
  kitTree.setProperty("version", 1, nullptr);
  for (std::size_t instrument = 0; instrument < hadm::kInstrumentCount;
       ++instrument) {
    juce::ValueTree voiceTree("VOICE");
    voiceTree.setProperty("instrument", static_cast<int>(instrument), nullptr);
    for (const auto* name : kVoiceParameterNames) {
      const auto id = voiceParameterId(instrument, name);
      const auto* value = parameters.getRawParameterValue(id);
      if (value == nullptr)
        continue;
      juce::ValueTree voiceParameterTree("PARAM");
      voiceParameterTree.setProperty("name", name, nullptr);
      voiceParameterTree.setProperty("value", value->load(), nullptr);
      voiceTree.addChild(voiceParameterTree, -1, nullptr);
    }
    kitTree.addChild(voiceTree, -1, nullptr);
  }
  kitTree.addChild(createSampleTree(), -1, nullptr);
  return writeTreeToFile(kitTree, file);
}

bool HybridAnalogDrumMachineProcessor::loadDrumKit(const juce::File& file) {
  return restoreKitTree(readTreeFromFile(file));
}

bool HybridAnalogDrumMachineProcessor::savePatternPreset(
    const juce::File& file) {
  const int slot = std::clamp(
      static_cast<int>(parameterValue(patternSlotParameter_)), 0,
      static_cast<int>(hadm::kPatternCount) - 1);
  const bool variation = parameterValue(variationParameter_) >= 0.5f;
  juce::ValueTree presetTree("HADM_PATTERN_PRESET");
  presetTree.setProperty("version", 1, nullptr);
  presetTree.addChild(
      patternToTree(core_.pattern(static_cast<std::uint8_t>(slot), variation),
                    slot, variation ? 1 : 0),
      -1, nullptr);
  return writeTreeToFile(presetTree, file);
}

bool HybridAnalogDrumMachineProcessor::loadPatternPreset(
    const juce::File& file) {
  return restorePatternPresetTree(readTreeFromFile(file));
}

bool HybridAnalogDrumMachineProcessor::loadSampleFromFile(
    hadm::Instrument instrument, const juce::File& file) {
  return loadSampleFromFile(instrument, hadm::Engine::PCM707, file);
}

bool HybridAnalogDrumMachineProcessor::loadSampleFromFile(
    hadm::Instrument instrument, hadm::Engine engine,
    const juce::File& file) {
  const auto instrumentIndex = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  if (instrumentIndex >= hadm::kInstrumentCount ||
      engineIndex >= hadm::kEngineCount || engine == hadm::Engine::Analog808)
    return false;
  if (engine == hadm::Engine::Hybrid909 &&
      instrument != hadm::Instrument::ClosedHat &&
      instrument != hadm::Instrument::OpenHat &&
      instrument != hadm::Instrument::Crash &&
      instrument != hadm::Instrument::Ride)
    return false;

  std::unique_ptr<juce::AudioFormatReader> reader(
      formatManager_.createReaderFor(file));
  if (reader == nullptr || reader->sampleRate < 8000.0 ||
      reader->sampleRate > kMaxSampleRate)
    return false;

  const auto frames = static_cast<int>(std::min<juce::int64>(
      static_cast<juce::int64>(reader->lengthInSamples),
      static_cast<juce::int64>(reader->sampleRate * 12.0)));
  if (frames <= 0)
    return false;
  juce::AudioBuffer<float> decoded(static_cast<int>(reader->numChannels),
                                   frames);
  if (!reader->read(&decoded, 0, frames, 0, true, true))
    return false;

  std::vector<float> mono(static_cast<std::size_t>(frames), 0.0f);
  const int channels = std::max(1, decoded.getNumChannels());
  for (int frame = 0; frame < frames; ++frame) {
    float total = 0.0f;
    for (int channel = 0; channel < channels; ++channel)
      total += decoded.getSample(channel, frame);
    mono[static_cast<std::size_t>(frame)] = total / static_cast<float>(channels);
  }

  const juce::ScopedLock stateLock(sampleStateLock_);
  ScopedAudioPause audioPause(*this, activeAudioCallbacks_);
  core_.loadSample(instrument, engine, std::move(mono), reader->sampleRate);
  sampleNames_[engineIndex][instrumentIndex] = file.getFileName();
  return true;
}

juce::String HybridAnalogDrumMachineProcessor::sampleName(
    hadm::Instrument instrument, hadm::Engine engine) const {
  const auto instrumentIndex = static_cast<std::size_t>(instrument);
  const auto engineIndex = static_cast<std::size_t>(engine);
  if (instrumentIndex >= hadm::kInstrumentCount ||
      engineIndex >= hadm::kEngineCount)
    return {};
  if (sampleNames_[engineIndex][instrumentIndex].isNotEmpty())
    return sampleNames_[engineIndex][instrumentIndex];
  return factorySampleNames_[engineIndex][instrumentIndex];
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new HybridAnalogDrumMachineProcessor();
}
