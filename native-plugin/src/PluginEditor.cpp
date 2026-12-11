#include "PluginEditor.h"

#include <algorithm>

namespace {
const juce::Colour kBackground{0xff1f2225};
const juce::Colour kPanel{0xffc6c8c5};
const juce::Colour kPanelLight{0xffd9dad7};
const juce::Colour kPanelInset{0xffb9bbb8};
const juce::Colour kPanelEdge{0xff4f5356};
const juce::Colour kPanelDark{0xff1d2023};
const juce::Colour kSlateStrip{0xff3d4247};
const juce::Colour kSlateStripBorder{0xff282c30};
const juce::Colour kText{0xff171a1c};
const juce::Colour kTextLight{0xffeceee9};
const juce::Colour kMuted{0xff4b4f52};
const juce::Colour kOrange{0xffe86a24};
const juce::Colour kLedRed{0xffff3426};
const juce::Colour kLedOrange{0xfff26522};
const juce::Colour kLedDark{0xff471a18};
const juce::Colour kDisplayBg{0xff140908};
const juce::Colour kKeyFace{0xffd4d6d2};
const juce::Colour kButtonFace{0xffcfd1ce};

constexpr int kStepMargin = 52;
constexpr int kStepGap = 8;

int computeStepWidth(int editorWidth) {
  return std::max(24, (editorWidth - 2 * kStepMargin - 15 * kStepGap) / 16);
}

void drawSevenSegmentDigit(juce::Graphics& g, juce::Rectangle<float> r,
                           int digit, juce::Colour onColour,
                           juce::Colour offColour) {
  // Segments: 0=top, 1=topRight, 2=botRight, 3=bot, 4=botLeft, 5=topLeft, 6=mid
  static constexpr std::array<unsigned int, 10> kMasks{
      0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const unsigned int mask =
      (digit >= 0 && digit <= 9) ? kMasks[static_cast<std::size_t>(digit)] : 0;

  const float t = std::max(2.2f, r.getWidth() * 0.16f);
  const float x = r.getX();
  const float y = r.getY();
  const float w = r.getWidth();
  const float h = r.getHeight();
  const float midY = y + h * 0.5f;
  const float pad = t * 0.55f;

  auto drawH = [&](float sy, bool on) {
    g.setColour(on ? onColour : offColour);
    g.fillRoundedRectangle(x + pad, sy - t * 0.5f, w - 2.0f * pad, t, t * 0.4f);
  };
  auto drawV = [&](float sx, float topY, float botY, bool on) {
    g.setColour(on ? onColour : offColour);
    g.fillRoundedRectangle(sx - t * 0.5f, topY + pad, t,
                           (botY - topY) - 2.0f * pad, t * 0.4f);
  };

  drawH(y + t * 0.5f, (mask & 0x01u) != 0);
  drawV(x + w - t * 0.5f, y, midY, (mask & 0x02u) != 0);
  drawV(x + w - t * 0.5f, midY, y + h, (mask & 0x04u) != 0);
  drawH(y + h - t * 0.5f, (mask & 0x08u) != 0);
  drawV(x + t * 0.5f, midY, y + h, (mask & 0x10u) != 0);
  drawV(x + t * 0.5f, y, midY, (mask & 0x20u) != 0);
  drawH(midY, (mask & 0x40u) != 0);
}

class HybridDrumLookAndFeel final : public juce::LookAndFeel_V4 {
public:
  HybridDrumLookAndFeel() {
    setColour(juce::TextButton::buttonColourId, kButtonFace);
    setColour(juce::TextButton::textColourOffId, kText);
    setColour(juce::TextButton::textColourOnId, kText);
    setColour(juce::ToggleButton::textColourId, kText);
    setColour(juce::ComboBox::backgroundColourId, kPanelLight);
    setColour(juce::ComboBox::outlineColourId, kPanelEdge);
    setColour(juce::ComboBox::textColourId, kText);
    setColour(juce::ComboBox::arrowColourId, kText);
    setColour(juce::PopupMenu::backgroundColourId, kPanelLight);
    setColour(juce::PopupMenu::textColourId, kText);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, kOrange);
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::Slider::textBoxTextColourId, kText);
    setColour(juce::Slider::textBoxBackgroundColourId, kPanelLight);
    setColour(juce::Slider::textBoxOutlineColourId, kPanelEdge);
  }

  void drawButtonBackground(juce::Graphics& graphics, juce::Button& button,
                            const juce::Colour& backgroundColour,
                            bool highlighted, bool pressed) override {
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool stepKey = button.getName().startsWith("step-key");
    if (stepKey) {
      auto face = kKeyFace;
      if (!button.isEnabled())
        face = face.darker(0.22f);
      else if (pressed)
        face = face.darker(0.12f);
      else if (highlighted)
        face = face.brighter(0.05f);

      // Subtle keycap well shadow
      graphics.setColour(kPanelDark.withAlpha(0.55f));
      graphics.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), 3.0f);

      // Sculpted TR-909 keycap body
      graphics.setGradientFill(juce::ColourGradient(
          face.brighter(0.09f), bounds.getX(), bounds.getY(),
          face.darker(0.10f), bounds.getX(), bounds.getBottom(), false));
      graphics.fillRoundedRectangle(bounds, 2.5f);

      // Crisp top highlight bevel & bottom lip
      graphics.setColour(
          juce::Colours::white.withAlpha(button.isEnabled() ? 0.65f : 0.2f));
      graphics.drawLine(bounds.getX() + 2.0f, bounds.getY() + 1.2f,
                        bounds.getRight() - 2.0f, bounds.getY() + 1.2f, 1.0f);
      graphics.setColour(kPanelDark.withAlpha(0.35f));
      graphics.drawLine(bounds.getX() + 2.0f, bounds.getBottom() - 2.0f,
                        bounds.getRight() - 2.0f, bounds.getBottom() - 2.0f,
                        1.5f);
      graphics.setColour(kPanelEdge);
      graphics.drawRoundedRectangle(bounds, 2.5f, 1.0f);

      // Recessed TR-909 LED lens bar at top of keycap
      const auto stateColour =
          button.findColour(juce::TextButton::buttonColourId);
      const bool ledOn = stateColour != kKeyFace && button.isEnabled();
      const auto ledWell = juce::Rectangle<float>(
          bounds.getCentreX() - 9.0f, bounds.getY() + 6.0f, 18.0f, 6.5f);
      graphics.setColour(kPanelDark);
      graphics.fillRoundedRectangle(ledWell, 2.0f);
      const auto ledLens = ledWell.reduced(1.2f);
      graphics.setColour(ledOn ? stateColour : kLedDark);
      graphics.fillRoundedRectangle(ledLens, 1.4f);
      if (ledOn) {
        graphics.setColour(stateColour.brighter(0.55f).withAlpha(0.75f));
        graphics.fillRoundedRectangle(ledLens.reduced(2.0f, 1.0f), 1.0f);
        graphics.setColour(stateColour.withAlpha(0.35f));
        graphics.drawRoundedRectangle(ledWell.expanded(1.2f), 2.5f, 1.2f);
      }
      return;
    }

    const bool isRunButton = button.getName() == "run-key";
    if (isRunButton) {
      const bool running = button.getToggleState();
      auto face = running ? kOrange : kKeyFace;
      if (pressed)
        face = face.darker(0.12f);
      else if (highlighted)
        face = face.brighter(0.06f);
      graphics.setColour(kPanelDark.withAlpha(0.5f));
      graphics.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), 3.0f);
      graphics.setGradientFill(juce::ColourGradient(
          face.brighter(0.10f), bounds.getX(), bounds.getY(),
          face.darker(0.09f), bounds.getX(), bounds.getBottom(), false));
      graphics.fillRoundedRectangle(bounds, 3.0f);
      graphics.setColour(kPanelDark);
      graphics.drawRoundedRectangle(bounds, 3.0f, 1.2f);
      // Small status LED on left of START/STOP button
      const auto led = juce::Rectangle<float>(
          bounds.getX() + 8.0f, bounds.getCentreY() - 3.5f, 7.0f, 7.0f);
      graphics.setColour(kPanelDark);
      graphics.fillEllipse(led.expanded(1.0f));
      graphics.setColour(running ? kLedRed : kLedDark);
      graphics.fillEllipse(led);
      return;
    }

    auto fill = button.getToggleState() ? kOrange : backgroundColour;
    if (!button.isEnabled())
      fill = fill.withMultipliedAlpha(0.48f);
    else if (pressed)
      fill = fill.darker(0.12f);
    else if (highlighted)
      fill = fill.brighter(0.08f);
    graphics.setGradientFill(juce::ColourGradient(
        fill.brighter(0.07f), bounds.getX(), bounds.getY(), fill.darker(0.06f),
        bounds.getX(), bounds.getBottom(), false));
    graphics.fillRoundedRectangle(bounds, 2.5f);
    graphics.setColour(juce::Colours::white.withAlpha(0.45f));
    graphics.drawLine(bounds.getX() + 2.0f, bounds.getY() + 1.0f,
                      bounds.getRight() - 2.0f, bounds.getY() + 1.0f, 1.0f);
    graphics.setColour(kPanelEdge);
    graphics.drawRoundedRectangle(bounds, 2.5f, 1.0f);
  }

  void drawButtonText(juce::Graphics& graphics, juce::TextButton& button,
                      bool, bool) override {
    if (button.getName().startsWith("step-key")) {
      graphics.setFont(juce::Font(11.0f, juce::Font::bold));
      graphics.setColour(kText.withAlpha(button.isEnabled() ? 0.92f : 0.40f));
      graphics.drawText(button.getButtonText(),
                        button.getLocalBounds().withTrimmedTop(16).reduced(2),
                        juce::Justification::centred, true);
      return;
    }
    if (button.getName() == "run-key") {
      graphics.setFont(juce::Font(11.0f, juce::Font::bold));
      graphics.setColour(button.getToggleState() ? juce::Colours::white : kText);
      graphics.drawText(button.getButtonText(),
                        button.getLocalBounds().withTrimmedLeft(14),
                        juce::Justification::centred, true);
      return;
    }
    graphics.setFont(juce::Font(10.5f, juce::Font::bold));
    graphics.setColour(button.findColour(button.getToggleState()
                                             ? juce::TextButton::textColourOnId
                                             : juce::TextButton::textColourOffId)
                           .withAlpha(button.isEnabled() ? 1.0f : 0.45f));
    graphics.drawText(button.getButtonText(), button.getLocalBounds().reduced(4, 1),
                      juce::Justification::centred, true);
  }

  void drawToggleButton(juce::Graphics& graphics, juce::ToggleButton& button,
                        bool highlighted, bool pressed) override {
    const auto bounds = button.getLocalBounds().toFloat();
    const bool onDarkStrip = button.getName() == "strip-toggle";
    if (highlighted || pressed) {
      graphics.setColour((onDarkStrip ? juce::Colours::white : kPanelDark)
                             .withAlpha(0.08f));
      graphics.fillRoundedRectangle(bounds.reduced(1.0f), 2.5f);
    }
    const auto led = juce::Rectangle<float>(
        3.0f, bounds.getCentreY() - 5.5f, 11.0f, 11.0f);
    graphics.setColour(kPanelDark);
    graphics.fillRoundedRectangle(led, 2.0f);
    graphics.setColour(onDarkStrip ? juce::Colour(0xff6b7075) : kPanelEdge);
    graphics.drawRoundedRectangle(led, 2.0f, 1.0f);
    const bool isOn = button.getToggleState();
    graphics.setColour(isOn ? kLedRed : kLedDark);
    graphics.fillRoundedRectangle(led.reduced(2.5f), 1.4f);
    if (isOn) {
      graphics.setColour(kOrange.brighter(0.4f).withAlpha(0.65f));
      graphics.fillRoundedRectangle(led.reduced(4.0f), 1.0f);
    }
    graphics.setColour(button.findColour(juce::ToggleButton::textColourId)
                           .withAlpha(button.isEnabled() ? 1.0f : 0.45f));
    graphics.setFont(juce::Font(9.5f, juce::Font::bold));
    graphics.drawText(button.getButtonText(),
                      juce::Rectangle<int>(18, 0, button.getWidth() - 19,
                                           button.getHeight()),
                      juce::Justification::centredLeft, true);
  }

  void drawComboBox(juce::Graphics& graphics, int width, int height,
                    bool buttonDown, int buttonX, int buttonY, int buttonW,
                    int buttonH, juce::ComboBox& box) override {
    auto bounds = juce::Rectangle<float>(0.5f, 0.5f,
                                          static_cast<float>(width) - 1.0f,
                                          static_cast<float>(height) - 1.0f);
    auto fill = box.findColour(juce::ComboBox::backgroundColourId);
    if (buttonDown)
      fill = fill.darker(0.08f);
    graphics.setGradientFill(juce::ColourGradient(
        fill.brighter(0.04f), 0.0f, 0.0f, fill.darker(0.05f), 0.0f,
        static_cast<float>(height), false));
    graphics.fillRoundedRectangle(bounds, 2.5f);
    graphics.setColour(box.findColour(juce::ComboBox::outlineColourId));
    graphics.drawRoundedRectangle(bounds, 2.5f, 1.0f);
    juce::Path arrow;
    const auto centreX = static_cast<float>(buttonX + buttonW / 2);
    const auto centreY = static_cast<float>(buttonY + buttonH / 2);
    arrow.startNewSubPath(centreX - 3.5f, centreY - 1.5f);
    arrow.lineTo(centreX + 3.5f, centreY - 1.5f);
    arrow.lineTo(centreX, centreY + 2.5f);
    arrow.closeSubPath();
    graphics.setColour(box.findColour(juce::ComboBox::arrowColourId));
    graphics.fillPath(arrow);
  }

  void drawRotarySlider(juce::Graphics& graphics, int x, int y, int width,
                        int height, float position, float startAngle,
                        float endAngle, juce::Slider&) override {
    const auto side = static_cast<float>(std::min(width, height));
    const float radius = side * 0.31f;
    const float centreX =
        static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float centreY = static_cast<float>(y) + side * 0.50f;
    const float tickInner = radius + 3.0f;
    const float tickOuter = radius + 6.5f;

    // TR-909 silkscreen radial dial ticks
    constexpr int kTicks = 11;
    for (int t = 0; t < kTicks; ++t) {
      const float frac = static_cast<float>(t) / static_cast<float>(kTicks - 1);
      const float a = startAngle + frac * (endAngle - startAngle);
      const bool major = (t == 0 || t == 5 || t == kTicks - 1);
      const float len = major ? tickOuter + 1.5f : tickOuter;
      graphics.setColour(major ? kText.withAlpha(0.85f) : kMuted.withAlpha(0.65f));
      graphics.drawLine(centreX + std::sin(a) * tickInner,
                        centreY - std::cos(a) * tickInner,
                        centreX + std::sin(a) * len,
                        centreY - std::cos(a) * len, major ? 1.4f : 1.0f);
    }

    // Active orange arc just inside ticks
    const auto angle = startAngle + position * (endAngle - startAngle);
    const float arcRadius = radius + 2.0f;
    juce::Path valueArc;
    valueArc.addCentredArc(centreX, centreY, arcRadius, arcRadius, 0.0f,
                           startAngle, angle, true);
    graphics.setColour(kOrange);
    graphics.strokePath(valueArc, juce::PathStrokeType(2.0f));

    // Knob drop shadow + dark fluted outer skirt
    auto knob = juce::Rectangle<float>(centreX - radius, centreY - radius,
                                        radius * 2.0f, radius * 2.0f);
    graphics.setColour(kPanelDark.withAlpha(0.38f));
    graphics.fillEllipse(knob.translated(0.0f, 2.2f));
    graphics.setGradientFill(juce::ColourGradient(
        juce::Colour(0xff4a4e52), centreX, centreY - radius,
        juce::Colour(0xff1e2124), centreX, centreY + radius, false));
    graphics.fillEllipse(knob);
    graphics.setColour(juce::Colour(0xff121416));
    graphics.drawEllipse(knob, 1.0f);

    // Classic TR-909 light-grey inset top cap
    auto cap = knob.reduced(radius * 0.24f);
    graphics.setGradientFill(juce::ColourGradient(
        juce::Colour(0xff787c80), cap.getX(), cap.getY(),
        juce::Colour(0xff4c5054), cap.getRight(), cap.getBottom(), false));
    graphics.fillEllipse(cap);
    graphics.setColour(juce::Colour(0xff2c3033));
    graphics.drawEllipse(cap, 0.9f);

    // Crisp TR-909 pointer line (orange-white)
    const float pointerStart = radius * 0.14f;
    const float pointerEnd = radius * 0.88f;
    graphics.setColour(kOrange);
    graphics.drawLine(centreX + std::sin(angle) * pointerStart,
                      centreY - std::cos(angle) * pointerStart,
                      centreX + std::sin(angle) * pointerEnd,
                      centreY - std::cos(angle) * pointerEnd, 2.2f);
  }

  void drawLinearSlider(juce::Graphics& graphics, int x, int y, int width,
                        int height, float sliderPosition, float, float,
                        juce::Slider::SliderStyle style,
                        juce::Slider& slider) override {
    if (style != juce::Slider::LinearHorizontal) {
      juce::LookAndFeel_V4::drawLinearSlider(
          graphics, x, y, width, height, sliderPosition, 0.0f, 0.0f, style,
          slider);
      return;
    }
    const float centreY =
        static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float left = static_cast<float>(x) + 6.0f;
    const float right = static_cast<float>(x + width) - 6.0f;
    // Recessed fader slot
    graphics.setColour(kPanelDark);
    graphics.fillRoundedRectangle(left, centreY - 2.5f, right - left, 5.0f,
                                  2.0f);
    // Center zero tick
    const float midX = (left + right) * 0.5f;
    graphics.setColour(kMuted);
    graphics.drawVerticalLine(static_cast<int>(midX), centreY - 8.0f,
                              centreY + 8.0f);
    // Orange fill from center to thumb
    const float fillStart = std::min(midX, sliderPosition);
    const float fillWidth = std::abs(sliderPosition - midX);
    graphics.setColour(kOrange);
    graphics.fillRoundedRectangle(fillStart, centreY - 1.2f, fillWidth, 2.4f,
                                  1.0f);
    // Fader cap
    auto thumb = juce::Rectangle<float>(sliderPosition - 6.0f, centreY - 8.5f,
                                        12.0f, 17.0f);
    graphics.setColour(kPanelDark);
    graphics.fillRoundedRectangle(thumb, 2.0f);
    graphics.setColour(kPanelLight);
    graphics.drawRoundedRectangle(thumb, 2.0f, 1.0f);
    graphics.setColour(kOrange);
    graphics.drawVerticalLine(static_cast<int>(sliderPosition),
                              thumb.getY() + 3.0f, thumb.getBottom() - 3.0f);
  }
};

constexpr std::size_t kVoiceRotaryCount = 6;
constexpr std::array<const char*, 13> kVoiceControlIds{
    "level",   "pitch",   "decay",  "attack", "tune",   "tone", "transient",
    "saturation", "filter", "startOffset", "pan", "sendA", "sendB"};
constexpr std::array<const char*, 13> kVoiceControlLabels{
    "LEVEL", "PITCH", "DECAY", "ATTACK", "TUNE", "TONE", "TRANS", "DRIVE",
    "FILTER", "START", "PAN", "SEND A", "SEND B"};
constexpr std::array<std::array<double, 2>, 13> kVoiceControlRanges{{
    {{0.0, 1.0}}, {{-24.0, 24.0}}, {{0.0, 1.0}}, {{0.0, 1.0}},
    {{0.0, 1.0}}, {{0.0, 1.0}}, {{0.0, 1.0}}, {{0.0, 1.0}},
    {{0.0, 1.0}}, {{0.0, 1.0}}, {{-1.0, 1.0}}, {{0.0, 1.0}},
    {{0.0, 1.0}}}};
constexpr std::array<const char*, 11> kGlobalControlIds{
    "bpm", "swing", "masterLevel", "masterWidth", "delayMix", "delayTime",
    "reverbMix", "bitCrush", "busCompression", "lowEQ", "highEQ"};
constexpr std::array<const char*, 11> kGlobalControlLabels{
    "TEMPO", "SWING", "MASTER", "WIDTH", "DELAY", "TIME", "REVERB",
    "CRUSH", "COMP", "LOW EQ", "HIGH EQ"};
constexpr std::array<std::array<double, 2>, 11> kGlobalControlRanges{{
    {{40.0, 300.0}}, {{0.0, 0.6}}, {{0.0, 1.0}}, {{0.0, 2.0}},
    {{0.0, 1.0}}, {{0.02, 1.5}}, {{0.0, 1.0}}, {{0.0, 1.0}},
    {{0.0, 1.0}}, {{0.0, 1.0}}, {{0.0, 1.0}}}};

constexpr int kVoiceGridLeft = 44;
constexpr int kVoiceGridTop = 430;
constexpr int kVoiceCardHeight = 162;
constexpr int kVoiceCardGap = 10;
constexpr int kGlobalPanelTop = 946;
} // namespace

HybridAnalogDrumMachineEditor::HybridAnalogDrumMachineEditor(
    HybridAnalogDrumMachineProcessor& processorToUse)
    : AudioProcessorEditor(&processorToUse), processor_(processorToUse) {
  lookAndFeel_ = std::make_unique<HybridDrumLookAndFeel>();
  setLookAndFeel(lookAndFeel_.get());
  setSize(1520, 1072);
  setResizable(true, true);
  setResizeLimits(1280, 1072, 1920, 1400);

  title_.setText("HYBRID ANALOG DRUM MACHINE", juce::dontSendNotification);
  title_.setFont(juce::Font(22.0f, juce::Font::bold));
  title_.setColour(juce::Label::textColourId, kText);
  addAndMakeVisible(title_);
  subtitle_.setText("PCM  /  CIRCUIT-INSPIRED VOICES  /  RHYTHM COMPOSER",
                    juce::dontSendNotification);
  subtitle_.setFont(juce::Font(11.0f, juce::Font::bold));
  subtitle_.setColour(juce::Label::textColourId, kMuted);
  addAndMakeVisible(subtitle_);
  voiceLabel_.setText("SAMPLE / ENGINE TARGET", juce::dontSendNotification);
  voiceLabel_.setColour(juce::Label::textColourId, kMuted);
  voiceLabel_.setFont(juce::Font(10.0f, juce::Font::bold));
  addAndMakeVisible(voiceLabel_);
  microTimingLabel_.setText("MICROTIMING", juce::dontSendNotification);
  microTimingLabel_.setFont(
      juce::Font(10.0f, juce::Font::bold));
  microTimingLabel_.setColour(juce::Label::textColourId, kMuted);
  microTimingLabel_.setJustificationType(juce::Justification::centredLeft);
  addAndMakeVisible(microTimingLabel_);
  microTimingSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  microTimingSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 20);
  microTimingSlider_.setRange(-24.0, 24.0, 1.0);
  microTimingSlider_.setValue(0.0, juce::dontSendNotification);
  microTimingSlider_.setColour(juce::Slider::trackColourId, kPanelEdge);
  microTimingSlider_.setColour(juce::Slider::thumbColourId, kOrange);
  microTimingSlider_.setColour(juce::Slider::textBoxTextColourId, kText);
  microTimingSlider_.setColour(juce::Slider::textBoxBackgroundColourId,
                               kPanelLight);
  microTimingSlider_.setColour(juce::Slider::textBoxOutlineColourId, kPanelEdge);
  microTimingSlider_.onValueChange = [this] {
    editSelectedStep([this](hadm::Step& step) {
      step.microTiming = static_cast<std::int8_t>(std::clamp(
          static_cast<int>(std::lround(microTimingSlider_.getValue())), -24,
          24));
    });
  };
  addAndMakeVisible(microTimingSlider_);
  probabilityLabel_.setText("PROB", juce::dontSendNotification);
  probabilityLabel_.setFont(juce::Font(9.0f, juce::Font::bold));
  probabilityLabel_.setColour(juce::Label::textColourId, kMuted);
  probabilityLabel_.setJustificationType(juce::Justification::centredLeft);
  addAndMakeVisible(probabilityLabel_);
  probabilitySlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  probabilitySlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 42, 20);
  probabilitySlider_.setRange(0.0, 100.0, 1.0);
  probabilitySlider_.setColour(juce::Slider::trackColourId, kPanelEdge);
  probabilitySlider_.setColour(juce::Slider::thumbColourId, kOrange);
  probabilitySlider_.setColour(juce::Slider::textBoxTextColourId, kText);
  probabilitySlider_.setColour(juce::Slider::textBoxBackgroundColourId,
                               kPanelLight);
  probabilitySlider_.setColour(juce::Slider::textBoxOutlineColourId,
                               kPanelEdge);
  probabilitySlider_.onValueChange = [this] {
    editSelectedStep([this](hadm::Step& step) {
      step.probability = static_cast<std::uint8_t>(std::clamp(
          static_cast<int>(std::lround(probabilitySlider_.getValue())), 0,
          100));
    });
  };
  addAndMakeVisible(probabilitySlider_);
  ratchetLabel_.setText("RATCHET", juce::dontSendNotification);
  ratchetLabel_.setFont(juce::Font(9.0f, juce::Font::bold));
  ratchetLabel_.setColour(juce::Label::textColourId, kMuted);
  ratchetLabel_.setJustificationType(juce::Justification::centredLeft);
  addAndMakeVisible(ratchetLabel_);
  for (int ratchet = 1; ratchet <= 8; ++ratchet)
    ratchetSelector_.addItem(juce::String(ratchet) + "x", ratchet);
  ratchetSelector_.onChange = [this] {
    const int ratchet = ratchetSelector_.getSelectedId();
    if (ratchet >= 1 && ratchet <= 8)
      editSelectedStep([ratchet](hadm::Step& step) {
        step.ratchet = static_cast<std::uint8_t>(ratchet);
      });
  };
  addAndMakeVisible(ratchetSelector_);
  for (auto* toggle : {&accentButton_, &flamButton_}) {
    toggle->setClickingTogglesState(true);
    toggle->setColour(juce::ToggleButton::textColourId, kText);
    addAndMakeVisible(*toggle);
  }
  accentButton_.onClick = [this] {
    const bool enabled = accentButton_.getToggleState();
    editSelectedStep([enabled](hadm::Step& step) { step.accent = enabled; });
  };
  flamButton_.onClick = [this] {
    const bool enabled = flamButton_.getToggleState();
    editSelectedStep([enabled](hadm::Step& step) { step.flam = enabled; });
  };
  selectedStepLabel_.setFont(juce::Font(9.0f, juce::Font::bold));
  selectedStepLabel_.setColour(juce::Label::textColourId, kMuted);
  selectedStepLabel_.setJustificationType(juce::Justification::centredRight);
  addAndMakeVisible(selectedStepLabel_);

  for (std::size_t i = 0; i < hadm::kInstrumentCount; ++i)
  voiceSelector_.addItem(
        juce::String(hadm::kInstrumentNames[i].data()),
        static_cast<int>(i + 1));
  voiceSelector_.setSelectedId(1);
  voiceSelector_.onChange = [this] {
    selectedInstrument_ = voiceSelector_.getSelectedId() - 1;
    loadSelectedVoice();
  };
  addAndMakeVisible(voiceSelector_);

  engineSelector_.addItem("707 PCM", 1);
  engineSelector_.addItem("808 CIRCUIT", 2);
  engineSelector_.addItem("909 HYBRID", 3);
  engineSelector_.addItem("LAYERED", 4);
  engineSelector_.addItem("808 SAMPLES", 5);
  engineSelector_.addItem("909 SAMPLES", 6);
  engineSelector_.setSelectedId(2);
  engineSelector_.onChange = [this] {
    if (engineSelector_.getSelectedId() > 0)
      setParameter(selectedVoiceParameter("engine"),
                   static_cast<float>(engineSelector_.getSelectedId() - 1));
    refreshSampleButton();
  };
  addAndMakeVisible(engineSelector_);

  presetSelector_.addItem("BASIC", 1);
  presetSelector_.addItem("4 ON FLOOR", 2);
  presetSelector_.addItem("BREAK", 3);
  presetSelector_.addItem("ELECTRO", 4);
  presetSelector_.setSelectedId(1);
  presetSelector_.onChange = [this] {
    const int program = presetSelector_.getSelectedId() - 1;
    if (program >= 0)
      processor_.setCurrentProgram(program);
    updateStepButtons();
  };
  addAndMakeVisible(presetSelector_);

  for (int pattern = 1; pattern <= static_cast<int>(hadm::kPatternCount);
       ++pattern)
    patternSelector_.addItem("PATTERN " + juce::String(pattern), pattern);
  patternSelector_.setSelectedId(1);
  patternSelector_.onChange = [this] {
    if (patternSelector_.getSelectedId() > 0)
      setParameter("patternSlot",
                   static_cast<float>(patternSelector_.getSelectedId() - 1));
    updateStepButtons();
  };
  addAndMakeVisible(patternSelector_);

  variationButton_.setName("strip-toggle");
  variationButton_.setColour(juce::ToggleButton::textColourId, kTextLight);
  variationButton_.setClickingTogglesState(true);
  variationButton_.onClick = [this] {
    setParameter("variation",
                 variationButton_.getToggleState() ? 1.0f : 0.0f);
    updateStepButtons();
  };
  addAndMakeVisible(variationButton_);

  lengthSelector_.addItem("16 STEPS", 1);
  lengthSelector_.addItem("32 STEPS", 2);
  lengthSelector_.addItem("64 STEPS", 3);
  lengthSelector_.setSelectedId(1);
  lengthSelector_.onChange = [this] {
    const auto choice = lengthSelector_.getSelectedId() - 1;
    setParameter("patternLength", static_cast<float>(choice));
    const int pageCount = choice == 0 ? 1 : (choice == 1 ? 2 : 4);
    pageSelector_.clear(juce::dontSendNotification);
    for (int page = 0; page < pageCount; ++page)
      pageSelector_.addItem("PAGE " + juce::String(page + 1), page + 1);
    selectedPage_ = std::min(selectedPage_, pageCount - 1);
    pageSelector_.setSelectedId(selectedPage_ + 1,
                                juce::dontSendNotification);
    updateStepButtons();
  };
  addAndMakeVisible(lengthSelector_);

  pageSelector_.addItem("PAGE 1", 1);
  pageSelector_.setSelectedId(1);
  pageSelector_.onChange = [this] {
    if (pageSelector_.getSelectedId() > 0)
      selectedPage_ = pageSelector_.getSelectedId() - 1;
    updateStepButtons();
  };
  addAndMakeVisible(pageSelector_);

  chainSelector_.addItem("CHAIN 1", 1);
  chainSelector_.addItem("CHAIN 2", 2);
  chainSelector_.addItem("CHAIN 4", 3);
  chainSelector_.addItem("CHAIN 8", 4);
  chainSelector_.setSelectedId(1);
  chainSelector_.onChange = [this] {
    if (chainSelector_.getSelectedId() > 0)
      setParameter("chainLength",
                   static_cast<float>(chainSelector_.getSelectedId() - 1));
  };
  addAndMakeVisible(chainSelector_);
  for (std::size_t position = 0; position < hadm::kPatternCount; ++position) {
    auto& label = arrangementLabels_[position];
    label.setText("POSITION " + juce::String(static_cast<int>(position + 1)),
                  juce::dontSendNotification);
    label.setColour(juce::Label::textColourId, kMuted);
    label.setFont(juce::Font(9.0f, juce::Font::bold));
    label.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(label);

    auto& selector = arrangementSelectors_[position];
    for (int pattern = 1; pattern <= static_cast<int>(hadm::kPatternCount);
         ++pattern)
      selector.addItem("PATTERN " + juce::String(pattern), pattern);
    selector.setSelectedId(
        static_cast<int>(processor_.core().arrangementPattern(position)) + 1,
        juce::dontSendNotification);
    selector.onChange = [this, position] {
      const int pattern = arrangementSelectors_[position].getSelectedId() - 1;
      if (pattern >= 0)
        processor_.core().setArrangementPattern(
            position, static_cast<std::uint8_t>(pattern));
    };
    addAndMakeVisible(selector);
  }

  songModeButton_.setName("strip-toggle");
  songModeButton_.setColour(juce::ToggleButton::textColourId, kTextLight);
  songModeButton_.setClickingTogglesState(true);
  songModeButton_.onClick = [this] {
    setParameter("songMode", songModeButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(songModeButton_);
  captureButton_.setName("strip-toggle");
  captureButton_.setColour(juce::ToggleButton::textColourId, kTextLight);
  captureButton_.setClickingTogglesState(true);
  captureButton_.onClick = [this] {
    setParameter("liveCapture", captureButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(captureButton_);
  midiClockButton_.setName("strip-toggle");
  midiClockButton_.setColour(juce::ToggleButton::textColourId, kTextLight);
  midiClockButton_.setClickingTogglesState(true);
  midiClockButton_.onClick = [this] {
    setParameter("midiClock", midiClockButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(midiClockButton_);
  hostSyncButton_.setName("strip-toggle");
  hostSyncButton_.setColour(juce::ToggleButton::textColourId, kTextLight);
  hostSyncButton_.setClickingTogglesState(true);
  hostSyncButton_.onClick = [this] {
    setParameter("hostSync", hostSyncButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(hostSyncButton_);

  runButton_.setName("run-key");
  runButton_.setButtonText("START");
  runButton_.setClickingTogglesState(true);
  runButton_.setColour(juce::TextButton::buttonColourId, kKeyFace);
  runButton_.setColour(juce::TextButton::textColourOffId, kText);
  runButton_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
  runButton_.onClick = [this] {
    setParameter("running", runButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(runButton_);

  driftButton_.setClickingTogglesState(true);
  driftButton_.setColour(juce::ToggleButton::textColourId, kText);
  driftButton_.onClick = [this] {
    setParameter("analogDrift", driftButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(driftButton_);
  muteButton_.setClickingTogglesState(true);
  muteButton_.onClick = [this] {
    setParameter(selectedVoiceParameter("mute"),
                 muteButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(muteButton_);
  soloButton_.setClickingTogglesState(true);
  soloButton_.onClick = [this] {
    setParameter(selectedVoiceParameter("solo"),
                 soloButton_.getToggleState() ? 1.0f : 0.0f);
  };
  addAndMakeVisible(soloButton_);

  sampleButton_.setColour(juce::TextButton::buttonColourId, kButtonFace);
  sampleButton_.setColour(juce::TextButton::textColourOffId, kText);
  sampleButton_.onClick = [this] {
    const int selectedChoice = engineSelector_.getSelectedId() - 1;
    const auto selectedEngine =
        selectedChoice == 0
            ? hadm::Engine::PCM707
            : (selectedChoice == 2
                   ? hadm::Engine::Hybrid909
                   : (selectedChoice == 4
                          ? hadm::Engine::Sampled808
                          : (selectedChoice == 5 ? hadm::Engine::Sampled909
                                                 : hadm::Engine::Analog808)));
    if (selectedChoice < 0 || selectedChoice == 1 || selectedChoice == 3 ||
        selectedChoice > 5 ||
        (selectedEngine == hadm::Engine::Hybrid909 &&
         selectedInstrument_ !=
             static_cast<int>(hadm::Instrument::ClosedHat) &&
         selectedInstrument_ != static_cast<int>(hadm::Instrument::OpenHat) &&
         selectedInstrument_ != static_cast<int>(hadm::Instrument::Crash) &&
         selectedInstrument_ != static_cast<int>(hadm::Instrument::Ride))) {
      refreshSampleButton();
      return;
    }
    juce::Component::SafePointer<HybridAnalogDrumMachineEditor> safeEditor(this);
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Load a mono or stereo WAV/AIFF sample",
        juce::File::getSpecialLocation(juce::File::userHomeDirectory),
        "*.wav;*.aif;*.aiff");
    fileChooser_->launchAsync(
        juce::FileBrowserComponent::openMode |
            juce::FileBrowserComponent::canSelectFiles,
        [safeEditor](const juce::FileChooser& chooser) {
          if (safeEditor == nullptr)
            return;
          const auto file = chooser.getResult();
          const int currentChoice =
              safeEditor->engineSelector_.getSelectedId() - 1;
          const auto currentEngine =
              currentChoice == 0
                  ? hadm::Engine::PCM707
                  : (currentChoice == 2
                         ? hadm::Engine::Hybrid909
                         : (currentChoice == 4
                                ? hadm::Engine::Sampled808
                                : hadm::Engine::Sampled909));
          if (file.existsAsFile() &&
              (currentChoice == 0 || currentChoice == 2 ||
               currentChoice == 4 || currentChoice == 5) &&
              safeEditor->processor_.loadSampleFromFile(
                  static_cast<hadm::Instrument>(
                      safeEditor->selectedInstrument_),
                  currentEngine,
                  file)) {
            safeEditor->refreshSampleButton();
          }
        });
  };
  addAndMakeVisible(sampleButton_);

  filesButton_.setColour(juce::TextButton::buttonColourId, kButtonFace);
  filesButton_.setColour(juce::TextButton::textColourOffId, kText);
  filesButton_.onClick = [this] { showFilesMenu(); };
  addAndMakeVisible(filesButton_);

  const auto configureSlider = [](juce::Slider& slider, double minimum,
                                  double maximum, bool rotary,
                                  int textBoxWidth, int textBoxHeight) {
    const auto interval = maximum - minimum > 10.0 ? 0.01 : 0.001;
    slider.setSliderStyle(rotary ? juce::Slider::RotaryHorizontalVerticalDrag
                                 : juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, textBoxWidth,
                           textBoxHeight);
    slider.setRange(minimum, maximum, interval);
    slider.setColour(juce::Slider::rotarySliderFillColourId, kOrange);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, kPanelEdge);
    slider.setColour(juce::Slider::trackColourId, kPanelEdge);
    slider.setColour(juce::Slider::thumbColourId, kOrange);
    slider.setColour(juce::Slider::textBoxTextColourId, kText);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, kPanelLight);
    slider.setColour(juce::Slider::textBoxOutlineColourId, kPanelEdge);
  };

  for (std::size_t card = 0; card < voiceCardSelectors_.size(); ++card) {
    auto& selector = voiceCardSelectors_[card];
    for (std::size_t instrument = 0; instrument < hadm::kInstrumentCount;
         ++instrument) {
      selector.addItem(juce::String(hadm::kInstrumentNames[instrument].data()),
                       static_cast<int>(instrument + 1));
    }
    selector.setSelectedId(static_cast<int>(card + 1),
                           juce::dontSendNotification);
    selector.setColour(juce::ComboBox::backgroundColourId, kSlateStrip);
    selector.setColour(juce::ComboBox::outlineColourId, kSlateStripBorder);
    selector.setColour(juce::ComboBox::textColourId, kTextLight);
    selector.setColour(juce::ComboBox::arrowColourId, kOrange);
    selector.onChange = [this, card] {
      const int selectedId = voiceCardSelectors_[card].getSelectedId();
      if (selectedId <= 0)
        return;
      voiceCardInstrumentIndices_[card] = selectedId - 1;
      refreshVoiceCard(card);
    };
    addAndMakeVisible(selector);

    for (std::size_t control = 0; control < kVoiceControlCount; ++control) {
      auto& slider = voiceCardControls_[card][control];
      const bool rotary = control < kVoiceRotaryCount;
      configureSlider(slider, kVoiceControlRanges[control][0],
                      kVoiceControlRanges[control][1], rotary,
                      rotary ? 54 : 44, 13);
      slider.onValueChange = [this, card, control] {
        const auto instrument = static_cast<std::size_t>(
            voiceCardInstrumentIndices_[card]);
        const auto parameterId = HybridAnalogDrumMachineProcessor::voiceParameterId(
            instrument, juce::String(kVoiceControlIds[control]));
        setParameter(parameterId,
                     static_cast<float>(
                         voiceCardControls_[card][control].getValue()));
      };

      auto& label = voiceCardControlLabels_[card][control];
      label.setText(kVoiceControlLabels[control], juce::dontSendNotification);
      label.setJustificationType(juce::Justification::centred);
      label.setFont(juce::Font(rotary ? 8.5f : 7.5f, juce::Font::bold));
      label.setColour(juce::Label::textColourId, kMuted);
      addAndMakeVisible(label);
      addAndMakeVisible(slider);
    }
    refreshVoiceCard(card);
  }

  for (std::size_t i = 0; i < globalControls_.size(); ++i) {
    configureSlider(globalControls_[i], kGlobalControlRanges[i][0],
                     kGlobalControlRanges[i][1], true, 72, 14);
    globalControls_[i].onValueChange = [this, i] {
      setParameter(kGlobalControlIds[i],
                   static_cast<float>(globalControls_[i].getValue()));
    };
    auto& label = globalControlLabels_[i];
    label.setText(kGlobalControlLabels[i], juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setFont(juce::Font(8.5f, juce::Font::bold));
    label.setColour(juce::Label::textColourId, kMuted);
    addAndMakeVisible(label);
    addAndMakeVisible(globalControls_[i]);
  }

  for (std::size_t i = 0; i < stepButtons_.size(); ++i) {
    auto& button = stepButtons_[i];
    button.setClickingTogglesState(true);
    button.setName("step-key-" + juce::String(static_cast<int>(i + 1)));
    button.setButtonText(juce::String(i + 1));
    button.setColour(juce::TextButton::buttonColourId, kKeyFace);
    button.setColour(juce::TextButton::textColourOffId, kText);
    button.setColour(juce::TextButton::textColourOnId, kText);
    button.onClick = [this, i] {
      const auto stepIndex = static_cast<std::size_t>(selectedPage_ * 16) + i;
      selectedStep_ = stepIndex;
      auto pattern = processor_.core().pattern(selectedPatternSlot(),
                                               selectedVariation());
      auto& step = pattern.steps[static_cast<std::size_t>(selectedInstrument_)]
                                [stepIndex];
      step.velocity = buttonState(i) ? 96 : 0;
      processor_.core().setStep(
          selectedPatternSlot(), selectedVariation(),
          static_cast<hadm::Instrument>(selectedInstrument_), stepIndex, step);
      microTimingSlider_.setValue(step.microTiming,
                                  juce::dontSendNotification);
      updateStepButtons();
    };
    addAndMakeVisible(button);
  }

  loadSelectedVoice();
  setParameter("bpm", 120.0f);
  startTimerHz(24);
}

HybridAnalogDrumMachineEditor::~HybridAnalogDrumMachineEditor() {
  setLookAndFeel(nullptr);
}

bool HybridAnalogDrumMachineEditor::buttonState(std::size_t index) const {
  return index < stepButtons_.size() && stepButtons_[index].getToggleState();
}

void HybridAnalogDrumMachineEditor::editSelectedStep(
    const std::function<void(hadm::Step&)>& edit) {
  if (selectedStep_ >= hadm::kMaxPatternSteps)
    return;
  auto pattern = processor_.core().pattern(selectedPatternSlot(),
                                           selectedVariation());
  auto& step = pattern.steps[static_cast<std::size_t>(selectedInstrument_)]
                            [selectedStep_];
  edit(step);
  processor_.core().setStep(
      selectedPatternSlot(), selectedVariation(),
      static_cast<hadm::Instrument>(selectedInstrument_), selectedStep_, step);
}

std::uint8_t HybridAnalogDrumMachineEditor::selectedPatternSlot() const {
  const auto slot = static_cast<int>(getParameter("patternSlot"));
  return static_cast<std::uint8_t>(std::clamp(
      slot, 0, static_cast<int>(hadm::kPatternCount) - 1));
}

bool HybridAnalogDrumMachineEditor::selectedVariation() const {
  return getParameter("variation") >= 0.5f;
}

juce::String HybridAnalogDrumMachineEditor::selectedVoiceParameter(
    const juce::String& name) const {
  return HybridAnalogDrumMachineProcessor::voiceParameterId(
      static_cast<std::size_t>(selectedInstrument_), name);
}

void HybridAnalogDrumMachineEditor::setParameter(const juce::String& id,
                                                 float value) {
  if (auto* parameter = processor_.parameters.getParameter(id)) {
    const auto range = parameter->getNormalisableRange();
    parameter->setValueNotifyingHost(range.convertTo0to1(value));
  }
}

float HybridAnalogDrumMachineEditor::getParameter(const juce::String& id,
                                                  float fallback) const {
  if (const auto* value = processor_.parameters.getRawParameterValue(id))
    return value->load();
  return fallback;
}

void HybridAnalogDrumMachineEditor::loadSelectedVoice() {
  const auto engine = static_cast<int>(
      getParameter(selectedVoiceParameter("engine"), 1.0f));
  engineSelector_.setSelectedId(engine + 1, juce::dontSendNotification);
  muteButton_.setToggleState(
      getParameter(selectedVoiceParameter("mute")) >= 0.5f,
      juce::dontSendNotification);
  soloButton_.setToggleState(
      getParameter(selectedVoiceParameter("solo")) >= 0.5f,
      juce::dontSendNotification);
  refreshSampleButton();
  refreshVoiceCards();
  updateStepButtons();
}

void HybridAnalogDrumMachineEditor::refreshSampleButton() {
  const int engineChoice = engineSelector_.getSelectedId() - 1;
  const bool validEngine = engineChoice == 0 || engineChoice == 2 ||
                           engineChoice == 4 || engineChoice == 5;
  const auto engine =
      engineChoice == 0
          ? hadm::Engine::PCM707
          : (engineChoice == 2
                 ? hadm::Engine::Hybrid909
                 : (engineChoice == 4 ? hadm::Engine::Sampled808
                                      : hadm::Engine::Sampled909));
  const bool hybridVoiceSupported =
      engine != hadm::Engine::Hybrid909 ||
      selectedInstrument_ ==
          static_cast<int>(hadm::Instrument::ClosedHat) ||
      selectedInstrument_ == static_cast<int>(hadm::Instrument::OpenHat) ||
      selectedInstrument_ == static_cast<int>(hadm::Instrument::Crash) ||
      selectedInstrument_ == static_cast<int>(hadm::Instrument::Ride);
  const bool canLoad = validEngine && engine != hadm::Engine::Analog808 &&
                       hybridVoiceSupported;
  sampleButton_.setEnabled(canLoad);
  if (!canLoad) {
    sampleButton_.setButtonText(
        engine == hadm::Engine::Hybrid909 ? "909 HATS / CYMBALS ONLY"
                                          : "SELECT A SAMPLE ENGINE");
    return;
  }

  const auto name = processor_.sampleName(
      static_cast<hadm::Instrument>(selectedInstrument_), engine);
  sampleButton_.setButtonText(name.isNotEmpty() ? "SAMPLE: " + name
                                                : "LOAD WAV");
}

void HybridAnalogDrumMachineEditor::refreshVoiceCards() {
  for (std::size_t card = 0; card < voiceCardControls_.size(); ++card)
    refreshVoiceCard(card);
}

void HybridAnalogDrumMachineEditor::refreshVoiceCard(std::size_t card) {
  if (card >= voiceCardControls_.size())
    return;
  const auto instrument =
      static_cast<std::size_t>(voiceCardInstrumentIndices_[card]);
  for (std::size_t control = 0; control < kVoiceControlCount; ++control) {
    const auto parameterId =
        HybridAnalogDrumMachineProcessor::voiceParameterId(
            instrument, juce::String(kVoiceControlIds[control]));
    float fallback = 0.0f;
    if (control == 0)
      fallback = 0.8f;
    else if (control == 2)
      fallback = 0.55f;
    else if (control == 4)
      fallback = 0.5f;
    else if (control == 5)
      fallback = 0.62f;
    else if (control == 8)
      fallback = 1.0f;
    else if (control == 11 || control == 12)
      fallback = 1.0f;
    voiceCardControls_[card][control].setValue(
        getParameter(parameterId, fallback), juce::dontSendNotification);
  }
}

void HybridAnalogDrumMachineEditor::showFilesMenu() {
  juce::PopupMenu menu;
  menu.addItem(1, "Save user preset...");
  menu.addItem(2, "Load user preset...");
  menu.addSeparator();
  menu.addItem(3, "Save drum kit...");
  menu.addItem(4, "Load drum kit...");
  menu.addSeparator();
  menu.addItem(5, "Save selected pattern...");
  menu.addItem(6, "Load pattern preset...");
  juce::Component::SafePointer<HybridAnalogDrumMachineEditor> safeEditor(this);
  menu.showMenuAsync(juce::PopupMenu::Options(),
                     [safeEditor](int result) {
                       if (safeEditor != nullptr && result > 0)
                         safeEditor->openFileChooser(result);
                     });
}

void HybridAnalogDrumMachineEditor::openFileChooser(int operation) {
  const bool saving = operation == 1 || operation == 3 || operation == 5;
  const juce::String extension =
      operation == 3 || operation == 4
          ? ".hadmkit"
          : (operation == 5 || operation == 6 ? ".hadmpat" : ".hadmpreset");
  const juce::String description =
      operation == 1 || operation == 2
          ? juce::String("Hybrid Analog Drum Machine preset")
          : (operation == 3 || operation == 4
                 ? juce::String("Hybrid Analog Drum Kit")
                 : juce::String("Hybrid Analog Pattern"));
  const auto startFile =
      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
          .getChildFile("My " + description + extension);
  fileChooser_ = std::make_unique<juce::FileChooser>(
      saving ? "Save " + description : "Load " + description,
      saving ? startFile
             : juce::File::getSpecialLocation(juce::File::userHomeDirectory),
      "*.hadmpreset;*.hadmkit;*.hadmpat");
  juce::Component::SafePointer<HybridAnalogDrumMachineEditor> safeEditor(this);
  const int mode =
      (saving ? juce::FileBrowserComponent::saveMode
              : juce::FileBrowserComponent::openMode) |
      juce::FileBrowserComponent::canSelectFiles;
  fileChooser_->launchAsync(
      mode, [safeEditor, operation, extension](const juce::FileChooser& chooser) {
        if (safeEditor == nullptr)
          return;
        auto file = chooser.getResult();
        if (file == juce::File{})
          return;
        if (operation == 1 || operation == 3 || operation == 5) {
          if (!file.hasFileExtension(extension))
            file = file.withFileExtension(extension);
        }
        bool success = false;
        switch (operation) {
        case 1:
          success = safeEditor->processor_.saveUserPreset(file);
          break;
        case 2:
          success = safeEditor->processor_.loadUserPreset(file);
          break;
        case 3:
          success = safeEditor->processor_.saveDrumKit(file);
          break;
        case 4:
          success = safeEditor->processor_.loadDrumKit(file);
          break;
        case 5:
          success = safeEditor->processor_.savePatternPreset(file);
          break;
        case 6:
          success = safeEditor->processor_.loadPatternPreset(file);
          break;
        default:
          break;
        }
        if (!success) {
          juce::AlertWindow::showMessageBoxAsync(
              juce::AlertWindow::WarningIcon, "File operation failed",
              "The selected file could not be saved or loaded.");
          return;
        }
        safeEditor->loadSelectedVoice();
        safeEditor->updateStepButtons();
      });
}

void HybridAnalogDrumMachineEditor::updateStepButtons() {
  const auto pattern = processor_.core().pattern(selectedPatternSlot(),
                                                 selectedVariation());
  const auto selectedRow = static_cast<std::size_t>(selectedInstrument_);
  const auto currentStep = processor_.core().currentStep();
  if (selectedStep_ < pattern.length)
    microTimingSlider_.setValue(
        pattern.steps[selectedRow][selectedStep_].microTiming,
        juce::dontSendNotification);
  const auto selectedStepIsValid = selectedStep_ < pattern.length;
  const auto selected = selectedStepIsValid
                            ? pattern.steps[selectedRow][selectedStep_]
                            : hadm::Step{};
  probabilitySlider_.setValue(selected.probability,
                              juce::dontSendNotification);
  ratchetSelector_.setSelectedId(selected.ratchet,
                                 juce::dontSendNotification);
  accentButton_.setToggleState(selected.accent, juce::dontSendNotification);
  flamButton_.setToggleState(selected.flam, juce::dontSendNotification);
  selectedStepLabel_.setText(
      selectedStepIsValid
          ? "STEP " + juce::String(static_cast<int>(selectedStep_ + 1))
          : "NO STEP",
      juce::dontSendNotification);
  microTimingSlider_.setEnabled(selectedStepIsValid);
  probabilitySlider_.setEnabled(selectedStepIsValid);
  ratchetSelector_.setEnabled(selectedStepIsValid);
  accentButton_.setEnabled(selectedStepIsValid);
  flamButton_.setEnabled(selectedStepIsValid);
  for (std::size_t i = 0; i < stepButtons_.size(); ++i) {
    const auto absoluteStep = static_cast<std::size_t>(selectedPage_ * 16) + i;
    const auto active = absoluteStep < pattern.length &&
                        pattern.steps[selectedRow][absoluteStep].velocity > 0;
    const auto playing = absoluteStep == currentStep &&
                         processor_.core().isRunning();
    stepButtons_[i].setToggleState(active, juce::dontSendNotification);
    stepButtons_[i].setColour(juce::TextButton::buttonColourId,
                              playing ? kLedRed : (active ? kLedOrange : kKeyFace));
    stepButtons_[i].setColour(juce::TextButton::textColourOffId, kText);
    stepButtons_[i].setColour(juce::TextButton::textColourOnId, kText);
    stepButtons_[i].setEnabled(absoluteStep < pattern.length);
  }
}

void HybridAnalogDrumMachineEditor::timerCallback() {
  const bool running = processor_.core().isRunning();
  runButton_.setToggleState(running, juce::dontSendNotification);
  runButton_.setButtonText(running ? "STOP" : "START");
  const int currentBpm =
      static_cast<int>(std::lround(getParameter("bpm", 120.0f)));
  if (currentBpm != lastDisplayedBpm_) {
    lastDisplayedBpm_ = currentBpm;
    repaint(getWidth() - 220, 22, 180, 70);
  }
  for (std::size_t i = 0; i < globalControls_.size(); ++i) {
    float fallback = 0.0f;
    if (i == 0)
      fallback = 120.0f;
    else if (i == 2)
      fallback = 0.8f;
    else if (i == 3)
      fallback = 1.0f;
    else if (i == 5)
      fallback = 0.28f;
    else if (i == 9 || i == 10)
      fallback = 0.5f;
    globalControls_[i].setValue(getParameter(kGlobalControlIds[i], fallback),
                                juce::dontSendNotification);
  }
  refreshVoiceCards();
  driftButton_.setToggleState(getParameter("analogDrift", 1.0f) >= 0.5f,
                              juce::dontSendNotification);
  variationButton_.setToggleState(
      getParameter("variation") >= 0.5f, juce::dontSendNotification);
  songModeButton_.setToggleState(
      getParameter("songMode") >= 0.5f, juce::dontSendNotification);
  captureButton_.setToggleState(
      getParameter("liveCapture") >= 0.5f, juce::dontSendNotification);
  midiClockButton_.setToggleState(
      getParameter("midiClock") >= 0.5f, juce::dontSendNotification);
  hostSyncButton_.setToggleState(
      getParameter("hostSync", 1.0f) >= 0.5f, juce::dontSendNotification);
  patternSelector_.setSelectedId(
      static_cast<int>(getParameter("patternSlot")) + 1,
      juce::dontSendNotification);
  const int chainChoice = static_cast<int>(getParameter("chainLength"));
  chainSelector_.setSelectedId(chainChoice + 1, juce::dontSendNotification);
  for (std::size_t position = 0; position < hadm::kPatternCount; ++position)
    arrangementSelectors_[position].setSelectedId(
        static_cast<int>(processor_.core().arrangementPattern(position)) + 1,
        juce::dontSendNotification);
  const int lengthChoice = static_cast<int>(getParameter("patternLength"));
  lengthSelector_.setSelectedId(lengthChoice + 1, juce::dontSendNotification);
  const int pageCount = lengthChoice == 0 ? 1 : (lengthChoice == 1 ? 2 : 4);
  if (pageSelector_.getNumItems() != pageCount) {
    pageSelector_.clear(juce::dontSendNotification);
    for (int page = 0; page < pageCount; ++page)
      pageSelector_.addItem("PAGE " + juce::String(page + 1), page + 1);
  }
  selectedPage_ = std::min(selectedPage_, pageCount - 1);
  pageSelector_.setSelectedId(selectedPage_ + 1,
                              juce::dontSendNotification);
  updateStepButtons();
}

void HybridAnalogDrumMachineEditor::paint(juce::Graphics& graphics) {
  graphics.fillAll(kBackground);
  const auto faceplate = getLocalBounds().toFloat().reduced(16.0f);

  // Outer dark hardware chassis rim + brushed aluminum faceplate
  graphics.setColour(kPanelDark);
  graphics.fillRoundedRectangle(faceplate.expanded(3.0f), 8.0f);
  graphics.setGradientFill(juce::ColourGradient(
      kPanelLight, faceplate.getX(), faceplate.getY(), kPanel,
      faceplate.getX(), faceplate.getBottom(), false));
  graphics.fillRoundedRectangle(faceplate, 6.0f);
  graphics.setColour(juce::Colours::white.withAlpha(0.55f));
  graphics.drawLine(faceplate.getX() + 6.0f, faceplate.getY() + 1.0f,
                    faceplate.getRight() - 6.0f, faceplate.getY() + 1.0f, 1.2f);
  graphics.setColour(kPanelEdge);
  graphics.drawRoundedRectangle(faceplate, 6.0f, 1.5f);

  // Subtle horizontal brushed-metal grain
  for (int y = static_cast<int>(faceplate.getY()) + 10;
       y < static_cast<int>(faceplate.getBottom()) - 6; y += 4) {
    graphics.setColour(juce::Colours::white.withAlpha(0.03f));
    graphics.drawHorizontalLine(y, faceplate.getX() + 6.0f,
                                faceplate.getRight() - 6.0f);
  }

  // Corner chassis screws
  for (const auto point :
       {juce::Point<float>(28.0f, 28.0f),
        juce::Point<float>(static_cast<float>(getWidth()) - 28.0f, 28.0f),
        juce::Point<float>(28.0f, static_cast<float>(getHeight()) - 28.0f),
        juce::Point<float>(static_cast<float>(getWidth()) - 28.0f,
                           static_cast<float>(getHeight()) - 28.0f)}) {
    graphics.setColour(kPanelEdge);
    graphics.fillEllipse(point.x - 4.0f, point.y - 4.0f, 8.0f, 8.0f);
    graphics.setColour(kPanelDark);
    graphics.drawEllipse(point.x - 4.0f, point.y - 4.0f, 8.0f, 8.0f, 0.9f);
    graphics.setColour(kPanelLight);
    graphics.drawLine(point.x - 2.2f, point.y, point.x + 2.2f, point.y, 1.0f);
  }

  // TR-909 iconic header badge + double rule (charcoal + signature orange)
  const auto modelBadge = juce::Rectangle<float>(50.0f, 34.0f, 54.0f, 26.0f);
  graphics.setColour(kPanelDark);
  graphics.fillRoundedRectangle(modelBadge, 2.5f);
  graphics.setColour(kOrange);
  graphics.drawRoundedRectangle(modelBadge, 2.5f, 1.2f);
  graphics.setColour(kTextLight);
  graphics.setFont(juce::Font(14.0f, juce::Font::bold));
  graphics.drawText("909", modelBadge.toNearestInt(),
                    juce::Justification::centred);

  graphics.setColour(kText);
  graphics.fillRect(36.0f, 84.0f, static_cast<float>(getWidth() - 72), 2.5f);
  graphics.setColour(kOrange);
  graphics.fillRect(36.0f, 88.0f, static_cast<float>(getWidth() - 72), 2.5f);

  // TR-909 3-digit red 7-segment LED BPM display window
  const auto display = juce::Rectangle<float>(
      static_cast<float>(getWidth() - 208), 28.0f, 156.0f, 48.0f);
  graphics.setColour(kPanelDark);
  graphics.fillRoundedRectangle(display, 3.0f);
  graphics.setColour(kPanelEdge);
  graphics.drawRoundedRectangle(display, 3.0f, 1.2f);
  const auto screen = display.reduced(4.0f);
  graphics.setColour(kDisplayBg);
  graphics.fillRoundedRectangle(screen, 2.0f);

  const int bpm = std::clamp(
      static_cast<int>(std::lround(getParameter("bpm", 120.0f))), 0, 999);
  const int digits[3] = {(bpm / 100) % 10, (bpm / 10) % 10, bpm % 10};
  const float digitW = 22.0f;
  const float digitH = 30.0f;
  const float digitY = screen.getCentreY() - digitH * 0.5f;
  for (int d = 0; d < 3; ++d) {
    const float digitX = screen.getX() + 14.0f + static_cast<float>(d) * 29.0f;
    const bool leadingZero = (d == 0 && bpm < 100);
    drawSevenSegmentDigit(
        graphics, juce::Rectangle<float>(digitX, digitY, digitW, digitH),
        leadingZero ? -1 : digits[d], kLedRed, kLedDark.withAlpha(0.45f));
  }
  graphics.setColour(kOrange);
  graphics.setFont(juce::Font(9.5f, juce::Font::bold));
  graphics.drawText("TEMPO",
                    juce::Rectangle<int>(static_cast<int>(screen.getRight()) - 46,
                                         static_cast<int>(screen.getY()) + 6,
                                         42, 14),
                    juce::Justification::centred);
  graphics.setColour(juce::Colour(0xfff0a088));
  graphics.setFont(juce::Font(9.0f, juce::Font::bold));
  graphics.drawText("BPM",
                    juce::Rectangle<int>(static_cast<int>(screen.getRight()) - 46,
                                         static_cast<int>(screen.getY()) + 20,
                                         42, 14),
                    juce::Justification::centred);

  // TR-909 dark slate programmer control strip (classic mid-panel dark band)
  const auto strip = juce::Rectangle<float>(
      36.0f, 160.0f, static_cast<float>(getWidth() - 72), 34.0f);
  graphics.setColour(kSlateStrip);
  graphics.fillRoundedRectangle(strip, 3.0f);
  graphics.setColour(kSlateStripBorder);
  graphics.drawRoundedRectangle(strip, 3.0f, 1.2f);
  // Subtle orange SHIFT-style accent line on top of the dark strip
  graphics.setColour(kOrange.withAlpha(0.85f));
  graphics.fillRect(strip.getX() + 2.0f, strip.getY() + 1.0f,
                    strip.getWidth() - 4.0f, 1.5f);

  // Arrangement section silkscreen header
  graphics.setColour(kMuted);
  graphics.setFont(juce::Font(9.0f, juce::Font::bold));
  graphics.drawText("ARRANGEMENT / ACTIVE POSITIONS = CHAIN LENGTH", 52, 198,
                    420, 14, juce::Justification::left);

  // Sequencer / 16 Main Keys section
  const auto sequencer = juce::Rectangle<float>(
      36.0f, 256.0f, static_cast<float>(getWidth() - 72), 160.0f);
  graphics.setColour(kPanelInset);
  graphics.fillRoundedRectangle(sequencer, 4.0f);
  graphics.setColour(kPanelEdge);
  graphics.drawRoundedRectangle(sequencer, 4.0f, 1.2f);

  graphics.setColour(kText);
  graphics.setFont(juce::Font(11.0f, juce::Font::bold));
  graphics.drawText("PATTERN PROGRAMMER  /  16 STEP MAIN KEYS", 52, 261, 360, 16,
                    juce::Justification::left);
  graphics.setColour(kMuted);
  graphics.setFont(juce::Font(9.0f, juce::Font::bold));
  graphics.drawText("MIDI NOTES 36-48 TRIGGER VOICES", getWidth() - 310, 261,
                    258, 16, juce::Justification::right);

  graphics.setColour(kPanelEdge.withAlpha(0.55f));
  graphics.drawHorizontalLine(280, 52.0f,
                              static_cast<float>(getWidth() - 52));

  // Aligned 4-beat group brackets and beat labels above the 16 step keys
  const int stepWidth = computeStepWidth(getWidth());
  for (int group = 0; group < 4; ++group) {
    const float gLeft = static_cast<float>(
        kStepMargin + group * 4 * (stepWidth + kStepGap));
    const float gRight = static_cast<float>(
        kStepMargin + (group * 4 + 3) * (stepWidth + kStepGap) + stepWidth);
    const float gWidth = gRight - gLeft;
    // Orange/charcoal beat bar
    graphics.setColour(group % 2 == 0 ? kOrange : kPanelEdge);
    graphics.fillRect(gLeft, 285.0f, gWidth, 2.5f);
    graphics.setColour(kMuted);
    graphics.setFont(juce::Font(8.5f, juce::Font::bold));
    graphics.drawText("BEAT " + juce::String(group + 1),
                      static_cast<int>(gLeft), 288, static_cast<int>(gWidth),
                      10, juce::Justification::centred);
    if (group > 0) {
      const float divX = gLeft - static_cast<float>(kStepGap) * 0.5f;
      graphics.setColour(kPanelEdge.withAlpha(0.5f));
      graphics.drawVerticalLine(static_cast<int>(divX), 285.0f, 355.0f);
    }
  }

  // Nine simultaneously editable instrument cards
  graphics.setColour(kText);
  graphics.setFont(juce::Font(10.5f, juce::Font::bold));
  graphics.drawText("VOICE BANK  /  EDIT NINE SOUNDS AT ONCE",
                    kVoiceGridLeft, 414, getWidth() - 2 * kVoiceGridLeft, 14,
                    juce::Justification::left);
  graphics.setColour(kMuted);
  graphics.setFont(juce::Font(8.5f, juce::Font::bold));
  graphics.drawText("CHOOSE A SOUND IN EACH CARD",
                    getWidth() - 300, 414, 256, 14,
                    juce::Justification::right);

  for (std::size_t cardIndex = 0; cardIndex < voiceCardBounds_.size();
       ++cardIndex) {
    const auto card = voiceCardBounds_[cardIndex].toFloat();
    if (card.isEmpty())
      continue;

    graphics.setColour(kPanelDark.withAlpha(0.42f));
    graphics.fillRoundedRectangle(card.translated(0.0f, 2.0f), 4.0f);
    graphics.setGradientFill(juce::ColourGradient(
        kPanelLight, card.getX(), card.getY(), kPanel,
        card.getX(), card.getBottom(), false));
    graphics.fillRoundedRectangle(card, 4.0f);
    graphics.setColour(kPanelEdge);
    graphics.drawRoundedRectangle(card, 4.0f, 1.1f);

    const auto header = juce::Rectangle<float>(
        card.getX() + 1.0f, card.getY() + 1.0f, card.getWidth() - 2.0f, 27.0f);
    graphics.setColour(kSlateStrip);
    graphics.fillRoundedRectangle(header, 3.0f);
    graphics.setColour(kSlateStripBorder);
    graphics.drawLine(header.getX() + 3.0f, header.getBottom() - 1.0f,
                      header.getRight() - 3.0f, header.getBottom() - 1.0f, 1.0f);

    const auto numberBadge = juce::Rectangle<float>(
        card.getX() + 7.0f, card.getY() + 5.0f, 25.0f, 18.0f);
    graphics.setColour(kOrange);
    graphics.fillRoundedRectangle(numberBadge, 2.0f);
    graphics.setColour(kPanelDark);
    graphics.setFont(juce::Font(9.0f, juce::Font::bold));
    graphics.drawText(juce::String(static_cast<int>(cardIndex + 1))
                          .paddedLeft('0', 2),
                      numberBadge.toNearestInt(), juce::Justification::centred);

    const float dividerY = card.getY() + 105.0f;
    graphics.setColour(kPanelEdge.withAlpha(0.42f));
    graphics.drawHorizontalLine(static_cast<int>(dividerY), card.getX() + 8.0f,
                                card.getRight() - 8.0f);
    graphics.setColour(kOrange);
    graphics.fillRect(card.getX() + 8.0f, dividerY - 1.0f, 22.0f, 2.0f);
  }

  // Compact master / global controls strip
  const auto globals = juce::Rectangle<float>(
      36.0f, static_cast<float>(kGlobalPanelTop),
      static_cast<float>(getWidth() - 72), 104.0f);
  graphics.setColour(kPanelInset);
  graphics.fillRoundedRectangle(globals, 4.0f);
  graphics.setColour(kPanelEdge);
  graphics.drawRoundedRectangle(globals, 4.0f, 1.1f);
  graphics.setColour(kText);
  graphics.setFont(juce::Font(9.5f, juce::Font::bold));
  graphics.drawText("MASTER / TEMPO / GLOBAL EFFECTS", 50,
                    kGlobalPanelTop + 4, 330, 13,
                    juce::Justification::left);
}

void HybridAnalogDrumMachineEditor::resized() {
  const int width = getWidth();
  title_.setBounds(112, 30, 520, 32);
  subtitle_.setBounds(114, 60, 520, 18);
  voiceLabel_.setBounds(52, 97, 190, 14);
  voiceSelector_.setBounds(52, 114, 190, 32);
  engineSelector_.setBounds(254, 114, 156, 32);
  sampleButton_.setBounds(422, 114, 206, 32);
  muteButton_.setBounds(width - 536, 114, 62, 32);
  soloButton_.setBounds(width - 468, 114, 62, 32);
  runButton_.setBounds(width - 394, 112, 116, 36);
  driftButton_.setBounds(width - 262, 114, 150, 32);

  int rowX = 48;
  const auto placeRowControl = [&rowX](juce::Component& component, int size) {
    component.setBounds(rowX, 165, size, 24);
    rowX += size + 6;
  };
  placeRowControl(presetSelector_, 118);
  placeRowControl(patternSelector_, 100);
  placeRowControl(variationButton_, 72);
  placeRowControl(lengthSelector_, 94);
  placeRowControl(pageSelector_, 88);
  placeRowControl(chainSelector_, 94);
  placeRowControl(songModeButton_, 70);
  placeRowControl(captureButton_, 94);
  placeRowControl(midiClockButton_, 80);
  placeRowControl(hostSyncButton_, 90);
  placeRowControl(filesButton_, 78);

  const int arrangementMargin = 52;
  const int arrangementWidth = width - 2 * arrangementMargin;
  const int arrangementColumnWidth = arrangementWidth /
                                     static_cast<int>(hadm::kPatternCount);
  for (std::size_t position = 0; position < hadm::kPatternCount; ++position) {
    const int x = arrangementMargin +
                  static_cast<int>(position) * arrangementColumnWidth;
    arrangementLabels_[position].setBounds(x, 212, arrangementColumnWidth - 6,
                                            13);
    arrangementSelectors_[position].setBounds(x, 226,
                                              arrangementColumnWidth - 8, 22);
  }

  const int stepWidth = computeStepWidth(width);
  for (std::size_t i = 0; i < stepButtons_.size(); ++i) {
    const int x = kStepMargin + static_cast<int>(i) * (stepWidth + kStepGap);
    stepButtons_[i].setBounds(x, 300, stepWidth, 56);
  }
  microTimingLabel_.setBounds(52, 372, 100, 24);
  microTimingSlider_.setBounds(156, 368, 208, 30);
  probabilityLabel_.setBounds(370, 372, 38, 24);
  probabilitySlider_.setBounds(410, 368, 140, 30);
  ratchetLabel_.setBounds(556, 372, 58, 24);
  ratchetSelector_.setBounds(614, 369, 70, 28);
  accentButton_.setBounds(690, 366, 78, 32);
  flamButton_.setBounds(772, 366, 66, 32);
  selectedStepLabel_.setBounds(844, 370, width - 896, 24);

  constexpr int cardGapX = 10;
  constexpr int cardGapY = kVoiceCardGap;
  const int cardWidth =
      (width - 2 * kVoiceGridLeft - 2 * cardGapX) / 3;
  for (std::size_t cardIndex = 0; cardIndex < voiceCardBounds_.size();
       ++cardIndex) {
    const int column = static_cast<int>(cardIndex % 3);
    const int row = static_cast<int>(cardIndex / 3);
    const int x = kVoiceGridLeft + column * (cardWidth + cardGapX);
    const int y = kVoiceGridTop + row * (kVoiceCardHeight + cardGapY);
    const juce::Rectangle<int> cardBounds(x, y, cardWidth, kVoiceCardHeight);
    voiceCardBounds_[cardIndex] = cardBounds;

    voiceCardSelectors_[cardIndex].setBounds(x + 35, y + 4, cardWidth - 43, 20);

    const int knobWidth = cardWidth / static_cast<int>(kVoiceRotaryCount);
    for (std::size_t control = 0; control < kVoiceControlCount; ++control) {
      auto& slider = voiceCardControls_[cardIndex][control];
      auto& label = voiceCardControlLabels_[cardIndex][control];
      if (control < kVoiceRotaryCount) {
        const int controlX = x + static_cast<int>(control) * knobWidth;
        label.setBounds(controlX + 1, y + 29, knobWidth - 2, 11);
        slider.setBounds(controlX + 2, y + 39, knobWidth - 4, 63);
      } else {
        const std::size_t subIndex = control - kVoiceRotaryCount;
        const int sliderAreaWidth = cardWidth - 16;
        const int sliderSlotWidth = sliderAreaWidth / 7;
        const int controlX = x + 8 + static_cast<int>(subIndex) * sliderSlotWidth;
        label.setBounds(controlX, y + 107, sliderSlotWidth, 10);
        slider.setBounds(controlX + 1, y + 117, sliderSlotWidth - 2, 43);
      }
    }
  }

  const int globalInnerWidth = width - 2 * kStepMargin;
  const int globalSlotWidth =
      globalInnerWidth / static_cast<int>(globalControls_.size());
  for (std::size_t i = 0; i < globalControls_.size(); ++i) {
    const int x = kStepMargin + static_cast<int>(i) * globalSlotWidth;
    globalControlLabels_[i].setBounds(x, kGlobalPanelTop + 18,
                                      globalSlotWidth, 12);
    globalControls_[i].setBounds(x + 2, kGlobalPanelTop + 30,
                                 globalSlotWidth - 4, 70);
  }
}
