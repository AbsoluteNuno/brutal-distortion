#pragma once
#include "PluginProcessor.h"

//==============================================================================
class BRLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BRLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
private:
    juce::Image knobImage;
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
        int centreX = 0;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void setupKnob (Knob&, const juce::String& text, const juce::String& paramId, int centreX);
    void printed (juce::Graphics&, const juce::String&, juce::Rectangle<int>, float size, juce::Justification, float alpha = 0.9f);
    void drawSection (juce::Graphics&, const juce::String& title, int x0, int x1, int y);
    void drawJack (juce::Graphics&, juce::Point<float> c);

    BloodyRabbitProcessor& proc;
    BRLookAndFeel laf;
    juce::Image logo, background, overlay;

    Knob gainK, bassK, midK, trebleK, presenceK, masterK;
    juce::Rectangle<int> logoArea { 370, 34, 260, 208 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BloodyRabbitEditor)
};
