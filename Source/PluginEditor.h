#pragma once
#include "PluginProcessor.h"

//==============================================================================
class BRLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BRLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
};

//==============================================================================
class BloodyRabbitEditor : public juce::AudioProcessorEditor
{
public:
    explicit BloodyRabbitEditor (BloodyRabbitProcessor&);
    ~BloodyRabbitEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
    };

    void setupKnob (Knob&, const juce::String& text, const juce::String& paramId, const juce::String& suffix = {});
    void setupToggle (Toggle&, const juce::String& text, const juce::String& paramId);
    void placeKnob (Knob&, juce::Rectangle<int> area);
    void updateIRLabel();
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);

    BloodyRabbitProcessor& proc;
    BRLookAndFeel laf;
    juce::Image logo;

    Knob gain, bass, mid, treble, presence, master;
    Knob odDrive, odTone, odLevel;
    Knob revSize, revTone, revMix;
    Knob gateThresh;
    Toggle channel, odOn, revOn, gateOn, cabOn;

    juce::TextButton loadIR { "LOAD IR" }, defaultIR { "DEFAULT" };
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> gatePanel, logoArea, channelPanel, ampPanel, odPanel, revPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BloodyRabbitEditor)
};
