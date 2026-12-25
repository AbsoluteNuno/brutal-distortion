#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
    const juce::Colour kRed   { 0xffd4141c };
    const juce::Colour kBone  { 0xffeee4d8 };
    const juce::Colour kBlack { 0xff0b0b0c };

    juce::Font makeFont (float size, bool bold = false)
    {
        juce::Font f { juce::FontOptions (size) };
        return bold ? f.boldened() : f;
    }

    constexpr int kKnobY = 284, kKnobSize = 122, kLabelY = 262;
}

//==============================================================================
BRLookAndFeel::BRLookAndFeel()
{
    knobImage = juce::ImageCache::getFromMemory (BinaryData::knob_png, BinaryData::knob_pngSize);
    setColour (juce::Label::textColourId, kBone);
    setColour (juce::BubbleComponent::backgroundColourId, kBlack);
    setColour (juce::BubbleComponent::outlineColourId, kRed);
    setColour (juce::TooltipWindow::textColourId, kBone);
}

void BRLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                      float startAngle, float endAngle, juce::Slider&)
{
    const auto  c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float R = (float) juce::jmin (w, h) * 0.5f;
    const float skirtR = R * 0.62f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // printed scale: ticks + numbers 0..10
    g.setFont (makeFont (11.0f, true));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const float s = std::sin (a), co = -std::cos (a);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawLine (c.x + s * (skirtR + 3.0f), c.y + co * (skirtR + 3.0f),
                    c.x + s * (skirtR + 8.0f), c.y + co * (skirtR + 8.0f), 1.5f);
        const float tr = skirtR + 15.5f;
        g.drawText (juce::String (i), juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ c.x + s * tr, c.y + co * tr }),
                    juce::Justification::centred, false);
    }

    // pre-rendered ribbed knob (studio-lit, with its own shadow)
    if (knobImage.isValid())
    {
        const float side = (skirtR * 2.0f) / 0.74f;
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (knobImage, juce::Rectangle<float> (side, side).withCentre (c));
    }

    // white indicator line (runs onto the skirt, like a 6505 knob)
    const float s = std::sin (angle), co = -std::cos (angle);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine (c.x + s * skirtR * 0.12f + 1.0f, c.y + co * skirtR * 0.12f + 1.5f,
                c.x + s * skirtR * 0.97f + 1.0f, c.y + co * skirtR * 0.97f + 1.5f, 3.8f);
    g.setColour (juce::Colours::white);
    g.drawLine (c.x + s * skirtR * 0.12f, c.y + co * skirtR * 0.12f,
                c.x + s * skirtR * 0.97f, c.y + co * skirtR * 0.97f, 3.2f);
}

//==============================================================================
BloodyRabbitEditor::BloodyRabbitEditor (BloodyRabbitProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    logo       = juce::ImageCache::getFromMemory (BinaryData::logo_png,    BinaryData::logo_pngSize);
    background = juce::ImageCache::getFromMemory (BinaryData::bg_jpg,      BinaryData::bg_jpgSize);
    overlay    = juce::ImageCache::getFromMemory (BinaryData::overlay_png, BinaryData::overlay_pngSize);

    setupKnob (gainK,     "GAIN",     "gain",     155);
    setupKnob (bassK,     "BASS",     "bass",     285);
    setupKnob (midK,      "MID",      "mid",      415);
    setupKnob (trebleK,   "TREBLE",   "treble",   545);
    setupKnob (presenceK, "PRESENCE", "presence", 675);
    setupKnob (masterK,   "MASTER",   "master",   845);

    setSize (1000, 480);
}

BloodyRabbitEditor::~BloodyRabbitEditor() { setLookAndFeel (nullptr); }

void BloodyRabbitEditor::setupKnob (Knob& k, const juce::String& text, const juce::String& id, int cx)
{
    k.centreX = cx;
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.slider.setPopupDisplayEnabled (true, false, this);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (makeFont (15.0f, true));
    k.label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k.label);

    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
    k.slider.setDoubleClickReturnValue (true, (double) proc.apvts.getParameterRange (id)
                                                  .convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
}

//==============================================================================
void BloodyRabbitEditor::printed (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
                                  float size, juce::Justification j, float alpha)
{
    g.setFont (makeFont (size, true));
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawText (text, r.translated (1, 1), j, false);
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.drawText (text, r, j, false);
}

void BloodyRabbitEditor::drawSection (juce::Graphics& g, const juce::String& title, int x0, int x1, int y)
{
    const int textW = (int) makeFont (12.0f, true).getStringWidthFloat (title) + 18;
    const int cx = (x0 + x1) / 2;
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.fillRect (x0, y + 8, (cx - textW / 2) - x0, 1);
    g.fillRect (cx + textW / 2, y + 8, x1 - (cx + textW / 2), 1);
    g.fillRect (x0, y + 8, 1, 8);
    g.fillRect (x1 - 1, y + 8, 1, 8);
    printed (g, title, { cx - textW / 2, y, textW, 16 }, 12.0f, juce::Justification::centred, 0.9f);
}

void BloodyRabbitEditor::drawJack (juce::Graphics& g, juce::Point<float> c)
{
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (c.x - 15.0f, c.y - 13.0f, 30.0f, 30.0f);
    juce::ColourGradient ring (juce::Colour (0xffe0e0e6), c.x - 12.0f, c.y - 12.0f, juce::Colour (0xff55555b), c.x + 12.0f, c.y + 12.0f, true);
    g.setGradientFill (ring);
    g.fillEllipse (c.x - 14.0f, c.y - 14.0f, 28.0f, 28.0f);
    g.setColour (juce::Colour (0xff111113));
    g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);
    g.setColour (juce::Colour (0xff6a6a70));
    g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
    g.setColour (juce::Colours::black);
    g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);
}

void BloodyRabbitEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBlack);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    if (background.isValid())
        g.drawImage (background, getLocalBounds().toFloat());

    if (logo.isValid())
        g.drawImage (logo, logoArea.toFloat(), juce::RectanglePlacement::centred);

    if (overlay.isValid())
        g.drawImage (overlay, getLocalBounds().toFloat());

    // ---- printed faceplate text ----
    drawSection (g, "PREAMP", 96, 734, 238);
    drawSection (g, "POWER",  790, 900, 238);

    // input jack (decorative)
    drawJack (g, { 84.0f, 90.0f });
    printed (g, "GUITAR", { 106, 76, 80, 16 }, 12.0f, juce::Justification::centredLeft);
    printed (g, "INPUT",  { 106, 90, 80, 16 }, 12.0f, juce::Justification::centredLeft);

    // power jewel
    {
        const juce::Point<float> c { 910.0f, 88.0f };
        g.setColour (kRed.withAlpha (0.35f));
        g.fillEllipse (c.x - 17.0f, c.y - 17.0f, 34.0f, 34.0f);
        juce::ColourGradient jewel (juce::Colour (0xffff7078), c.x - 5.0f, c.y - 6.0f, juce::Colour (0xff8a0008), c.x + 7.0f, c.y + 8.0f, true);
        g.setGradientFill (jewel);
        g.fillEllipse (c.x - 10.0f, c.y - 10.0f, 20.0f, 20.0f);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillEllipse (c.x - 5.0f, c.y - 7.0f, 6.0f, 4.0f);
        g.setColour (juce::Colour (0xffb8b8be));
        g.drawEllipse (c.x - 11.0f, c.y - 11.0f, 22.0f, 22.0f, 1.6f);
        printed (g, "POWER", { (int) c.x - 30, 106, 60, 14 }, 10.0f, juce::Justification::centred, 0.8f);
    }

    printed (g, "BRUTAL  DEATH  AMPLIFICATION", { 300, 410, 400, 16 }, 11.0f, juce::Justification::centred, 0.45f);
}

void BloodyRabbitEditor::resized()
{
    for (auto* k : { &gainK, &bassK, &midK, &trebleK, &presenceK, &masterK })
    {
        k->label.setBounds  (k->centreX - 60, kLabelY, 120, 20);
        k->slider.setBounds (k->centreX - kKnobSize / 2, kKnobY, kKnobSize, kKnobSize);
    }
}
