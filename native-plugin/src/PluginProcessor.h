#pragma once

#include "DrumMachineCore.h"

#include <JuceHeader.h>
#include <array>
#include <atomic>

class HybridAnalogDrumMachineProcessor final : public juce::AudioProcessor {
public:
  HybridAnalogDrumMachineProcessor();
  ~HybridAnalogDrumMachineProcessor() override = default;
  using juce::AudioProcessor::processBlock;

  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override;
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }

  const juce::String getName() const override {
    return "Hybrid Analog Drum Machine";
  }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 8.0; }

  int getNumPrograms() override { return 4; }
  int getCurrentProgram() override { return currentProgram_; }
  void setCurrentProgram(int index) override;
  const juce::String getProgramName(int index) override;
  void changeProgramName(int, const juce::String&) override {}

  void getStateInformation(juce::MemoryBlock& destinationData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  bool saveUserPreset(const juce::File& file);
  bool loadUserPreset(const juce::File& file);
  bool saveDrumKit(const juce::File& file);
  bool loadDrumKit(const juce::File& file);
  bool savePatternPreset(const juce::File& file);
  bool loadPatternPreset(const juce::File& file);

  bool loadSampleFromFile(hadm::Instrument instrument,
                          const juce::File& file);
  bool loadSampleFromFile(hadm::Instrument instrument, hadm::Engine engine,
                          const juce::File& file);
  juce::String sampleName(
      hadm::Instrument instrument,
      hadm::Engine engine = hadm::Engine::PCM707) const;
  hadm::DrumMachineCore& core() noexcept { return core_; }
  const hadm::DrumMachineCore& core() const noexcept { return core_; }

  static juce::String voiceParameterId(std::size_t instrument,
                                       const juce::String& name);

  juce::AudioProcessorValueTreeState parameters;

private:
  struct VoiceParameterRefs {
    std::atomic<float>* level = nullptr;
    std::atomic<float>* pitch = nullptr;
    std::atomic<float>* decay = nullptr;
    std::atomic<float>* attack = nullptr;
    std::atomic<float>* tune = nullptr;
    std::atomic<float>* tone = nullptr;
    std::atomic<float>* transient = nullptr;
    std::atomic<float>* saturation = nullptr;
    std::atomic<float>* filter = nullptr;
    std::atomic<float>* startOffset = nullptr;
    std::atomic<float>* pan = nullptr;
    std::atomic<float>* sendA = nullptr;
    std::atomic<float>* sendB = nullptr;
    std::atomic<float>* mute = nullptr;
    std::atomic<float>* solo = nullptr;
    std::atomic<float>* engine = nullptr;
  };

  static juce::AudioProcessorValueTreeState::ParameterLayout
  createParameterLayout();
  float parameterValue(std::atomic<float>* parameter,
                       float fallback = 0.0f) const noexcept;
  juce::ValueTree createFullStateTree();
  juce::ValueTree createSequencerTree() const;
  juce::ValueTree createSampleTree() const;
  void loadFactorySamples();
  bool restoreFullStateTree(juce::ValueTree state);
  bool restoreKitTree(const juce::ValueTree& kitTree);
  bool restorePatternPresetTree(const juce::ValueTree& patternTree);
  bool restoreSamples(const juce::ValueTree& sampleTree);
  bool writeTreeToFile(const juce::ValueTree& tree, const juce::File& file) const;
  juce::ValueTree readTreeFromFile(const juce::File& file) const;

  hadm::DrumMachineCore core_;
  std::array<VoiceParameterRefs, hadm::kInstrumentCount> voiceParameters_{};
  std::array<std::array<juce::String, hadm::kInstrumentCount>,
             hadm::kEngineCount>
      sampleNames_{};
  std::array<std::array<juce::String, hadm::kInstrumentCount>,
             hadm::kEngineCount>
      factorySampleNames_{};
  int currentProgram_ = 0;
  int lastPatternSlotParameter_ = -1;
  bool midiTransportRunning_ = false;
  std::atomic<unsigned> activeAudioCallbacks_{0};
  juce::CriticalSection sampleStateLock_;
  juce::AudioFormatManager formatManager_;
  std::atomic<float>* bpmParameter_ = nullptr;
  std::atomic<float>* swingParameter_ = nullptr;
  std::atomic<float>* lengthParameter_ = nullptr;
  std::atomic<float>* runningParameter_ = nullptr;
  std::atomic<float>* driftParameter_ = nullptr;
  std::atomic<float>* midiClockParameter_ = nullptr;
  std::atomic<float>* hostSyncParameter_ = nullptr;
  std::atomic<float>* patternSlotParameter_ = nullptr;
  std::atomic<float>* variationParameter_ = nullptr;
  std::atomic<float>* chainLengthParameter_ = nullptr;
  std::atomic<float>* songModeParameter_ = nullptr;
  std::atomic<float>* liveCaptureParameter_ = nullptr;
  std::atomic<float>* masterLevelParameter_ = nullptr;
  std::atomic<float>* masterDriveParameter_ = nullptr;
  std::atomic<float>* masterWidthParameter_ = nullptr;
  std::atomic<float>* delayMixParameter_ = nullptr;
  std::atomic<float>* delayTimeParameter_ = nullptr;
  std::atomic<float>* reverbMixParameter_ = nullptr;
  std::atomic<float>* bitCrushParameter_ = nullptr;
  std::atomic<float>* busCompressionParameter_ = nullptr;
  std::atomic<float>* lowEQParameter_ = nullptr;
  std::atomic<float>* highEQParameter_ = nullptr;
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
      HybridAnalogDrumMachineProcessor)
};
