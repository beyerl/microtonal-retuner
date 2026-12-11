#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
struct BufferSink : mt::MidiSink
{
    explicit BufferSink (juce::MidiBuffer& b) : buffer (b) {}

    void send (uint8_t status, uint8_t d1, uint8_t d2) override
    {
        const uint8_t bytes[3] = { status, d1, d2 };
        const int type = status & 0xF0;
        const int size = (type == 0xC0 || type == 0xD0) ? 2 : 3;
        buffer.addEvent (bytes, size, position);
    }

    juce::MidiBuffer& buffer;
    int position = 0;
};
} // namespace

RetunerProcessor::RetunerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MicrotonalRetuner", createLayout())
{
    for (int i = 0; i < 12; ++i)
        offsetParams[(size_t) i] = apvts.getRawParameterValue (offsetParamId (i));
    rootParam = apvts.getRawParameterValue ("root");
    modeParam = apvts.getRawParameterValue ("mode");
    bendRangeParam = apvts.getRawParameterValue ("bendRange");
    channelsParam = apvts.getRawParameterValue ("mpeChannels");
    sendSetupParam = apvts.getRawParameterValue ("sendSetup");
}

juce::AudioProcessorValueTreeState::ParameterLayout RetunerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < 12; ++i)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { offsetParamId (i), 1 },
            "Step " + juce::String (i) + " offset",
            juce::NormalisableRange<float> ((float) mt::kMinOffset, (float) mt::kMaxOffset, 0.01f),
            0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ct").withStringFromValueFunction (
                [] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1); })));
    }

    juce::StringArray notes;
    for (int i = 0; i < 12; ++i)
        notes.add (mt::pitchClassName (i));

    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "root", 1 }, "Root", notes, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Output mode",
        juce::StringArray { "MPE (polyphonic)", "Single channel (mono)" }, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "bendRange", 1 }, "Pitch bend range", 1, 96, 48,
                                                           juce::AudioParameterIntAttributes().withLabel ("st")));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "mpeChannels", 1 }, "MPE channels", 1, 15, 15));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "sendSetup", 1 }, "Send MPE setup", true));

    return layout;
}

void RetunerProcessor::prepareToPlay (double, int)
{
    engine.reset();
    lastRoot = lastMode = lastBendRange = lastChannels = lastBendRangeSent = -1;
    setupRequested = true;
}

bool RetunerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return layouts.getMainInputChannelSet().isDisabled()
           && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
}

void RetunerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();   // MIDI-only: we never make sound

    juce::MidiBuffer out;
    BufferSink sink (out);

    // --- read parameters --------------------------------------------------
    const int mode = (int) modeParam->load();
    const int bendRange = (int) bendRangeParam->load();
    const int channels = (int) channelsParam->load();
    const int root = (int) rootParam->load();
    mt::Offsets offsets {};
    for (size_t i = 0; i < 12; ++i)
        offsets[i] = offsetParams[i]->load();

    if (mode != lastMode)
    {
        engine.allNotesOff (sink);
        engine.setMode (mode == 0 ? mt::RetuneEngine::Mode::mpe : mt::RetuneEngine::Mode::singleChannel);
        lastMode = mode;
        setupRequested = true;
    }

    if (bendRange != lastBendRange || channels != lastChannels)
    {
        if (channels != lastChannels)
            engine.allNotesOff (sink);
        engine.setBendRange (bendRange);
        engine.setMemberChannels (channels);
        lastBendRange = bendRange;
        lastChannels = channels;
        setupRequested = true;
    }

    // Re-send setup whenever playback starts, so a synth loaded later still gets it.
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            playing = pos->getIsPlaying();
    if (playing && ! wasPlaying && sendSetupParam->load() > 0.5f)
        setupRequested = true;
    wasPlaying = playing;

    bool forceRetune = bendRange != lastBendRangeSent;
    lastBendRangeSent = bendRange;
    if (setupRequested.exchange (false) && sendSetupParam->load() > 0.5f)
    {
        engine.sendSetup (sink);
        forceRetune = true;
    }

    const bool tuningChanged = forceRetune || offsets != lastOffsets || root != lastRoot;
    engine.setTuning (offsets, root);
    if (tuningChanged)
    {
        engine.retuneActive (sink);
        lastOffsets = offsets;
        lastRoot = root;
    }

    // --- events -------------------------------------------------------------
    for (const auto meta : midi)
    {
        sink.position = meta.samplePosition;
        const auto msg = meta.getMessage();
        if (msg.isSysEx() || msg.getRawDataSize() > 3)
            out.addEvent (msg, meta.samplePosition);
        else
            engine.process (msg.getRawData(), msg.getRawDataSize(), sink);
    }

    midi.swapWith (out);
}

int RetunerProcessor::getNumPrograms() { return (int) mt::factoryPresets().size(); }

const juce::String RetunerProcessor::getProgramName (int index)
{
    const auto& presets = mt::factoryPresets();
    if (index < 0 || index >= (int) presets.size())
        return {};
    const auto& p = presets[(size_t) index];
    return juce::String::fromUTF8 ((p.group + ": " + p.name).c_str());
}

void RetunerProcessor::setCurrentProgram (int index) { loadPreset (index); }

void RetunerProcessor::loadPreset (int index)
{
    const auto& presets = mt::factoryPresets();
    if (index < 0 || index >= (int) presets.size())
        return;

    currentPreset = index;
    const auto& p = presets[(size_t) index];
    for (int i = 0; i < 12; ++i)
        if (auto* param = apvts.getParameter (offsetParamId (i)))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) p.offsets[(size_t) i]));
            param->endChangeGesture();
        }
}

void RetunerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RetunerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        const auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.hasType (apvts.state.getType()))
        {
            apvts.replaceState (tree);
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("preset", 0));
        }
    }
}

juce::AudioProcessorEditor* RetunerProcessor::createEditor() { return new RetunerEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RetunerProcessor(); }
