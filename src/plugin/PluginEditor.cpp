#include "PluginEditor.h"

namespace
{
const juce::Colour bg (0xff1b1e24);
const juce::Colour panel (0xff252a33);
const juce::Colour accent (0xffe0a040);
const juce::Colour text (0xffe8e6e1);
const juce::Colour dim (0xff9aa0aa);

const char* degreeNames[12] = { "1", "b2", "2", "b3", "3", "4", "#4", "5", "b6", "6", "b7", "7" };

void styleLabel (juce::Label& l, float size, juce::Colour c, juce::Justification j = juce::Justification::centredLeft)
{
    l.setFont (juce::FontOptions (size));
    l.setColour (juce::Label::textColourId, c);
    l.setJustificationType (j);
}
} // namespace

RetunerEditor::RetunerEditor (RetunerProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    lnf.setColourScheme ({ bg, panel, panel, dim, text, accent, juce::Colours::black, accent, text });
    lnf.setColour (juce::Slider::thumbColourId, accent);
    lnf.setColour (juce::Slider::trackColourId, accent.withAlpha (0.6f));
    lnf.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff3a404c));
    setLookAndFeel (&lnf);

    auto& apvts = processor.apvts;

    title.setText ("Microtonal Retuner", juce::dontSendNotification);
    styleLabel (title, 22.0f, accent);
    addAndMakeVisible (title);

    for (auto* l : { &presetLabel, &rootLabel, &modeLabel, &rangeLabel, &channelsLabel })
    {
        styleLabel (*l, 13.0f, dim);
        addAndMakeVisible (*l);
    }
    presetLabel.setText ("Preset", juce::dontSendNotification);
    rootLabel.setText ("Root", juce::dontSendNotification);
    modeLabel.setText ("Output", juce::dontSendNotification);
    rangeLabel.setText ("Bend range (st)", juce::dontSendNotification);
    channelsLabel.setText ("MPE channels", juce::dontSendNotification);

    // --- presets, grouped ---------------------------------------------------
    const auto& presets = mt::factoryPresets();
    for (const auto& group : mt::presetGroups())
    {
        presetBox.addSectionHeading (juce::String::fromUTF8 (group.c_str()));
        for (size_t i = 0; i < presets.size(); ++i)
            if (presets[i].group == group)
                presetBox.addItem (juce::String::fromUTF8 (presets[i].name.c_str()), (int) i + 1);
    }
    presetBox.onChange = [this]
    {
        if (const int id = presetBox.getSelectedId(); id > 0)
            processor.loadPreset (id - 1);
    };
    addAndMakeVisible (presetBox);

    auto step = [this] (int delta)
    {
        const int n = processor.getNumPrograms();
        processor.setCurrentProgram ((processor.getCurrentProgram() + delta + n) % n);
    };
    prevButton.onClick = [step] { step (-1); };
    nextButton.onClick = [step] { step (1); };
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);

    resetButton.onClick = [this] { processor.setCurrentProgram (0); };
    addAndMakeVisible (resetButton);

    // --- root / mode / range -------------------------------------------------
    for (int i = 0; i < 12; ++i)
        rootBox.addItem (mt::pitchClassName (i), i + 1);
    rootAttachment = std::make_unique<ComboAttachment> (apvts, "root", rootBox);
    addAndMakeVisible (rootBox);

    modeBox.addItemList ({ "MPE (polyphonic)", "Single channel (mono)" }, 1);
    modeAttachment = std::make_unique<ComboAttachment> (apvts, "mode", modeBox);
    addAndMakeVisible (modeBox);

    for (auto* s : { &rangeSlider, &channelsSlider })
    {
        s->setSliderStyle (juce::Slider::IncDecButtons);
        s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, 40, 24);
        addAndMakeVisible (*s);
    }
    rangeAttachment = std::make_unique<SliderAttachment> (apvts, "bendRange", rangeSlider);
    channelsAttachment = std::make_unique<SliderAttachment> (apvts, "mpeChannels", channelsSlider);

    sendSetupAttachment = std::make_unique<ButtonAttachment> (apvts, "sendSetup", sendSetupToggle);
    addAndMakeVisible (sendSetupToggle);
    setupNowButton.onClick = [this] { processor.requestSetup(); };
    addAndMakeVisible (setupNowButton);

    // --- the 12 sliders -----------------------------------------------------
    for (int i = 0; i < 12; ++i)
    {
        auto& s = sliders[(size_t) i];
        s.setSliderStyle (juce::Slider::LinearVertical);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 22);
        s.setDoubleClickReturnValue (true, 0.0);
        s.setTooltip ("Cents offset for the note " + juce::String (i) + " semitones above the root. Double-click = 0.");
        sliderAttachments[(size_t) i] = std::make_unique<SliderAttachment> (apvts, RetunerProcessor::offsetParamId (i), s);
        s.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1); };
        s.updateText();
        addAndMakeVisible (s);

        styleLabel (noteLabels[(size_t) i], 18.0f, text, juce::Justification::centred);
        styleLabel (degreeLabels[(size_t) i], 12.0f, dim, juce::Justification::centred);
        degreeLabels[(size_t) i].setText (degreeNames[i], juce::dontSendNotification);
        addAndMakeVisible (noteLabels[(size_t) i]);
        addAndMakeVisible (degreeLabels[(size_t) i]);
    }

    styleLabel (infoLabel, 13.0f, dim, juce::Justification::topLeft);
    infoLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (infoLabel);

    setSize (900, 520);
    refreshLabels();
    refreshPresetBox();
    startTimerHz (10);
}

RetunerEditor::~RetunerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void RetunerEditor::timerCallback()
{
    refreshLabels();
    refreshPresetBox();
}

void RetunerEditor::refreshLabels()
{
    const int root = (int) processor.apvts.getRawParameterValue ("root")->load();
    if (root == shownRoot)
        return;
    shownRoot = root;
    for (int i = 0; i < 12; ++i)
        noteLabels[(size_t) i].setText (mt::pitchClassName (root + i), juce::dontSendNotification);
}

void RetunerEditor::refreshPresetBox()
{
    const int current = processor.getCurrentProgram();
    if (current == shownPreset)
        return;
    shownPreset = current;
    presetBox.setSelectedId (current + 1, juce::dontSendNotification);
    const auto& p = mt::factoryPresets()[(size_t) current];
    infoLabel.setText (juce::String::fromUTF8 (p.info.c_str()), juce::dontSendNotification);
}

void RetunerEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().reduced (12).withTrimmedTop (128).withTrimmedBottom (56).toFloat(), 8.0f);

    g.setColour (dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Cents per scale step (relative to the root). Notes come in as plain MIDI, go out retuned via per-note pitch bend.",
                getLocalBounds().reduced (24, 0).withTop (getHeight() - 50).withHeight (20), juce::Justification::centredLeft);
}

void RetunerEditor::resized()
{
    auto area = getLocalBounds().reduced (20, 12);

    auto top = area.removeFromTop (34);
    title.setBounds (top.removeFromLeft (240));
    resetButton.setBounds (top.removeFromRight (130).reduced (2));

    auto row = area.removeFromTop (30);
    presetLabel.setBounds (row.removeFromLeft (52));
    prevButton.setBounds (row.removeFromLeft (28).reduced (1));
    presetBox.setBounds (row.removeFromLeft (290).reduced (2, 1));
    nextButton.setBounds (row.removeFromLeft (28).reduced (1));
    row.removeFromLeft (16);
    rootLabel.setBounds (row.removeFromLeft (38));
    rootBox.setBounds (row.removeFromLeft (70).reduced (2, 1));
    row.removeFromLeft (16);
    modeLabel.setBounds (row.removeFromLeft (50));
    modeBox.setBounds (row.removeFromLeft (190).reduced (2, 1));

    auto row2 = area.removeFromTop (32);
    rangeLabel.setBounds (row2.removeFromLeft (110));
    rangeSlider.setBounds (row2.removeFromLeft (110).reduced (2, 3));
    row2.removeFromLeft (12);
    channelsLabel.setBounds (row2.removeFromLeft (92));
    channelsSlider.setBounds (row2.removeFromLeft (110).reduced (2, 3));
    row2.removeFromLeft (12);
    sendSetupToggle.setBounds (row2.removeFromLeft (230));
    setupNowButton.setBounds (row2.removeFromLeft (130).reduced (2, 2));

    area.removeFromTop (20);
    area.removeFromBottom (44);
    infoLabel.setBounds (area.removeFromBottom (40).reduced (16, 0));

    auto sliderArea = area.reduced (16, 8);
    const int w = sliderArea.getWidth() / 12;
    for (int i = 0; i < 12; ++i)
    {
        auto col = sliderArea.removeFromLeft (w);
        noteLabels[(size_t) i].setBounds (col.removeFromTop (22));
        degreeLabels[(size_t) i].setBounds (col.removeFromTop (16));
        sliders[(size_t) i].setBounds (col.reduced (4, 2));
    }
}
