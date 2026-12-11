#pragma once

#include "RetuneEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

class RetunerProcessor : public juce::AudioProcessor
{
public:
    RetunerProcessor();
    ~RetunerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Sets the 12 sliders from a factory preset. Leaves Root untouched. */
    void loadPreset (int index);

    /** Ask the audio thread to re-send the MPE / pitch-bend-range setup. */
    void requestSetup() { setupRequested = true; }

    static juce::String offsetParamId (int slot) { return "off" + juce::String (slot); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::array<std::atomic<float>*, 12> offsetParams {};
    std::atomic<float>* rootParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* bendRangeParam = nullptr;
    std::atomic<float>* channelsParam = nullptr;
    std::atomic<float>* sendSetupParam = nullptr;

    mt::RetuneEngine engine;
    mt::Offsets lastOffsets {};
    int lastRoot = -1;
    int lastMode = -1;
    int lastBendRange = -1;
    int lastChannels = -1;
    int lastBendRangeSent = -1;
    bool wasPlaying = false;

    std::atomic<bool> setupRequested { true };
    std::atomic<int> currentPreset { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RetunerProcessor)
};
