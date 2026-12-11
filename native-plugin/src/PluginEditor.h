#pragma once

#include "PluginProcessor.h"

#include <functional>
#include <memory>

class HybridAnalogDrumMachineEditor final : public juce::AudioProcessorEditor,
                                            private juce::Timer {
public:
  explicit HybridAnalogDrumMachineEditor(
      HybridAnalogDrumMachineProcessor& processor);
  ~HybridAnalogDrumMachineEditor() override;

  void paint(juce::Graphics& graphics) override;
  void resized() override;

private:
  static constexpr std::size_t kVoiceCardCount = 9;
  static constexpr std::size_t kVoiceControlCount = 13;
  static constexpr std::size_t kGlobalControlCount = 11;

  void timerCallback() override;
  void loadSelectedVoice();
  void refreshSampleButton();
  void refreshVoiceCards();
  void refreshVoiceCard(std::size_t card);
  void showFilesMenu();
  void openFileChooser(int operation);
  void updateStepButtons();
  void editSelectedStep(const std::function<void(hadm::Step&)>& edit);
  std::uint8_t selectedPatternSlot() const;
  bool selectedVariation() const;
  bool buttonState(std::size_t index) const;
  void setParameter(const juce::String& id, float value);
  float getParameter(const juce::String& id, float fallback = 0.0f) const;
  juce::String selectedVoiceParameter(const juce::String& name) const;

  HybridAnalogDrumMachineProcessor& processor_;
  std::unique_ptr<juce::LookAndFeel_V4> lookAndFeel_;
  juce::Label title_;
  juce::Label subtitle_;
  juce::Label voiceLabel_;
  juce::Label microTimingLabel_;
  juce::Label probabilityLabel_;
  juce::Label ratchetLabel_;
  juce::Label selectedStepLabel_;
  juce::Slider microTimingSlider_;
  juce::Slider probabilitySlider_;
  juce::ComboBox voiceSelector_;
  juce::ComboBox engineSelector_;
  juce::ComboBox presetSelector_;
  juce::ComboBox patternSelector_;
  juce::ComboBox lengthSelector_;
  juce::ComboBox pageSelector_;
  juce::ComboBox chainSelector_;
  juce::ComboBox ratchetSelector_;
  std::array<juce::ComboBox, hadm::kPatternCount> arrangementSelectors_;
  std::array<juce::Label, hadm::kPatternCount> arrangementLabels_;
  juce::TextButton runButton_{"RUN"};
  juce::TextButton sampleButton_{"LOAD WAV"};
  juce::TextButton filesButton_{"FILES"};
  juce::ToggleButton driftButton_{"ANALOG DRIFT"};
  juce::ToggleButton variationButton_{"VAR B"};
  juce::ToggleButton songModeButton_{"SONG"};
  juce::ToggleButton captureButton_{"CAPTURE"};
  juce::ToggleButton midiClockButton_{"MIDI CLK"};
  juce::ToggleButton hostSyncButton_{"DAW SYNC"};
  juce::ToggleButton accentButton_{"ACCENT"};
  juce::ToggleButton flamButton_{"FLAM"};
  juce::ToggleButton muteButton_{"MUTE"};
  juce::ToggleButton soloButton_{"SOLO"};
  std::array<juce::ComboBox, kVoiceCardCount> voiceCardSelectors_;
  std::array<std::array<juce::Slider, kVoiceControlCount>, kVoiceCardCount>
      voiceCardControls_;
  std::array<std::array<juce::Label, kVoiceControlCount>, kVoiceCardCount>
      voiceCardControlLabels_;
  std::array<juce::Rectangle<int>, kVoiceCardCount> voiceCardBounds_;
  std::array<juce::Slider, kGlobalControlCount> globalControls_;
  std::array<juce::Label, kGlobalControlCount> globalControlLabels_;
  std::array<juce::TextButton, 16> stepButtons_;
  std::unique_ptr<juce::FileChooser> fileChooser_;
  std::array<int, kVoiceCardCount> voiceCardInstrumentIndices_{
      0, 1, 2, 3, 4, 5, 6, 7, 8};
  int selectedInstrument_ = 0;
  int selectedPage_ = 0;
  std::size_t selectedStep_ = 0;
  int lastDisplayedBpm_ = 120;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HybridAnalogDrumMachineEditor)
};
