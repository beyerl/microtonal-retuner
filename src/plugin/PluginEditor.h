#pragma once

#include "PluginProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>

class RetunerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RetunerEditor (RetunerProcessor&);
    ~RetunerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshLabels();
    void refreshPresetBox();

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    RetunerProcessor& processor;
    juce::LookAndFeel_V4 lnf;

    juce::Label title, presetLabel, rootLabel, modeLabel, rangeLabel, channelsLabel, infoLabel;
    juce::ComboBox presetBox, rootBox, modeBox;
    juce::Slider rangeSlider, channelsSlider;
    juce::ToggleButton sendSetupToggle { "Send MPE / bend-range setup" };
    juce::TextButton setupNowButton { "Send setup now" }, resetButton { "Reset to 12-TET" },
        prevButton { "<" }, nextButton { ">" };

    std::array<juce::Slider, 12> sliders;
    std::array<juce::Label, 12> noteLabels, degreeLabels;
    std::array<std::unique_ptr<SliderAttachment>, 12> sliderAttachments;

    std::unique_ptr<ComboAttachment> rootAttachment, modeAttachment;
    std::unique_ptr<SliderAttachment> rangeAttachment, channelsAttachment;
    std::unique_ptr<ButtonAttachment> sendSetupAttachment;

    int shownRoot = -1;
    int shownPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RetunerEditor)
};
