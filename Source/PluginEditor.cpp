#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
    const juce::Colour kRed      { 0xffd4141c };
    const juce::Colour kDarkRed  { 0xff5a0a0e };
    const juce::Colour kBlack    { 0xff0b0b0c };
    const juce::Colour kPanel    { 0xff141416 };
    const juce::Colour kGrey     { 0xff9a9a9f };

    juce::Font makeFont (float size, bool bold = false)
    {
        juce::Font f { juce::FontOptions (size) };
        return bold ? f.boldened() : f;
    }
}

//==============================================================================
BRLookAndFeel::BRLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId,       juce::Colours::white.withAlpha (0.85f));
    setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId,               kGrey);
    setColour (juce::TextButton::textColourOffId,       juce::Colours::white);
    setColour (juce::TextButton::textColourOnId,        juce::Colours::white);
}

void BRLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                      float startAngle, float endAngle, juce::Slider&)
{
    const float size = (float) juce::jmin (w, h) - 6.0f;
    const auto  c    = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float r    = size * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // scale ticks
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const float s = std::sin (a), co = -std::cos (a);
        g.setColour (kGrey.withAlpha (0.55f));
        g.drawLine (c.x + s * (r * 0.93f), c.y + co * (r * 0.93f),
                    c.x + s * (r * 1.0f),  c.y + co * (r * 1.0f), 1.5f);
    }

    // value arc
    const float ar = r * 0.86f;
    juce::Path track;
    track.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val;
    val.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, angle, true);
    g.setColour (kRed.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (kRed);
    g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // knob body
    const float bodyR = r * 0.72f;
    g.setColour (juce::Colours::black);
    g.fillEllipse (c.x - bodyR - 2.0f, c.y - bodyR - 1.0f, (bodyR + 2.0f) * 2.0f, (bodyR + 2.0f) * 2.0f);
    juce::ColourGradient body (juce::Colour (0xff4a4a50), c.x - bodyR * 0.4f, c.y - bodyR * 0.6f,
                               juce::Colour (0xff0e0e10), c.x + bodyR * 0.6f, c.y + bodyR * 0.9f, true);
    g.setGradientFill (body);
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    // knurled edge
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    for (int i = 0; i < 40; ++i)
    {
        const float a = (float) i / 40.0f * juce::MathConstants<float>::twoPi;
        g.drawLine (c.x + std::sin (a) * bodyR * 0.9f, c.y - std::cos (a) * bodyR * 0.9f,
                    c.x + std::sin (a) * bodyR,        c.y - std::cos (a) * bodyR, 1.2f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    // top cap
    const float cr = bodyR * 0.62f;
    juce::ColourGradient cap (juce::Colour (0xff2c2c30), c.x, c.y - cr, juce::Colour (0xff111113), c.x, c.y + cr, false);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);

    // pointer
    const float s = std::sin (angle), co = -std::cos (angle);
    g.setColour (kRed);
    g.drawLine (c.x + s * bodyR * 0.25f, c.y + co * bodyR * 0.25f,
                c.x + s * bodyR * 0.92f, c.y + co * bodyR * 0.92f, 3.2f);
}

void BRLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto area = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();

    if (b.getComponentID() == "channel")
    {
        // two-segment switch: CLEAN | DIRTY  (on = DIRTY)
        g.setColour (kBlack);
        g.fillRoundedRectangle (area, 6.0f);
        auto left  = area.removeFromLeft (area.getWidth() * 0.5f);
        auto right = area;
        auto lit = (on ? right : left).reduced (2.0f);
        g.setColour (kRed.withAlpha (0.30f));
        g.fillRoundedRectangle (lit.expanded (2.0f), 6.0f);
        g.setColour (kRed);
        g.fillRoundedRectangle (lit, 5.0f);
        g.setFont (makeFont (15.0f, true));
        g.setColour (on ? kGrey : juce::Colours::white);
        g.drawText ("CLEAN", left.toNearestInt(), juce::Justification::centred);
        g.setColour (on ? juce::Colours::white : kGrey);
        g.drawText ("DIRTY", right.toNearestInt(), juce::Justification::centred);
        g.setColour (kDarkRed);
        g.drawRoundedRectangle (b.getLocalBounds().toFloat().reduced (1.5f), 6.0f, 1.5f);
        return;
    }

    // LED style toggle
    g.setColour (kBlack);
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (highlighted ? kRed : kDarkRed);
    g.drawRoundedRectangle (area, 5.0f, 1.3f);

    const float d = juce::jmin (area.getHeight() - 8.0f, 14.0f);
    auto led = juce::Rectangle<float> (area.getX() + 8.0f, area.getCentreY() - d / 2.0f, d, d);
    if (on)
    {
        g.setColour (kRed.withAlpha (0.35f));
        g.fillEllipse (led.expanded (3.5f));
    }
    g.setColour (on ? kRed : juce::Colour (0xff301012));
    g.fillEllipse (led);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawEllipse (led, 1.0f);

    g.setFont (makeFont (13.0f, true));
    g.setColour (on ? juce::Colours::white : kGrey);
    g.drawText (b.getButtonText(), area.withTrimmedLeft (d + 14.0f).toNearestInt(), juce::Justification::centredLeft);
}

void BRLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? kDarkRed : kBlack);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (highlighted ? kRed : kDarkRed);
    g.drawRoundedRectangle (r, 5.0f, 1.3f);
}

//==============================================================================
BloodyRabbitEditor::BloodyRabbitEditor (BloodyRabbitProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    setupKnob (gain,     "GAIN",     "gain");
    setupKnob (bass,     "BASS",     "bass");
    setupKnob (mid,      "MID",      "mid");
    setupKnob (treble,   "TREBLE",   "treble");
    setupKnob (presence, "PRESENCE", "presence");
    setupKnob (master,   "MASTER",   "master");

    setupKnob (odDrive, "DRIVE", "od_drive");
    setupKnob (odTone,  "TONE",  "od_tone");
    setupKnob (odLevel, "LEVEL", "od_level");

    setupKnob (revSize, "SIZE", "rev_size");
    setupKnob (revTone, "TONE", "rev_tone");
    setupKnob (revMix,  "MIX",  "rev_mix");

    setupKnob (gateThresh, "THRESHOLD", "gate_thresh", " dB");

    setupToggle (channel, "", "dirty");
    channel.button.setComponentID ("channel");
    setupToggle (odOn,  "ON", "od_on");
    setupToggle (revOn, "ON", "rev_on");
    setupToggle (gateOn, "ON", "gate_on");
    setupToggle (cabOn, "CAB IR", "cab_on");

    addAndMakeVisible (loadIR);
    addAndMakeVisible (defaultIR);
    loadIR.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Select a cabinet impulse response", juce::File(),
                                                       "*.wav;*.aif;*.aiff;*.flac");
        juce::Component::SafePointer<BloodyRabbitEditor> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe] (const juce::FileChooser& fc)
                              {
                                  if (safe == nullptr) return;
                                  auto f = fc.getResult();
                                  if (f.existsAsFile()) safe->proc.loadIRFromFile (f);
                                  safe->updateIRLabel();
                              });
    };
    defaultIR.onClick = [this] { proc.loadDefaultIR(); updateIRLabel(); };

    irLabel.setJustificationType (juce::Justification::centred);
    irLabel.setFont (makeFont (12.0f));
    addAndMakeVisible (irLabel);
    updateIRLabel();

    setSize (920, 620);
}

BloodyRabbitEditor::~BloodyRabbitEditor() { setLookAndFeel (nullptr); }

void BloodyRabbitEditor::setupKnob (Knob& k, const juce::String& text, const juce::String& id, const juce::String& suffix)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    k.slider.setNumDecimalPlacesToDisplay (suffix.isEmpty() ? 1 : 0);
    k.slider.setTextValueSuffix (suffix);
    k.slider.setDoubleClickReturnValue (true, id == "gate_thresh" ? -52.0 : 5.0);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (makeFont (13.0f, true));
    addAndMakeVisible (k.label);

    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
}

void BloodyRabbitEditor::setupToggle (Toggle& t, const juce::String& text, const juce::String& id)
{
    t.button.setButtonText (text);
    addAndMakeVisible (t.button);
    t.attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t.button);
}

void BloodyRabbitEditor::updateIRLabel()
{
    irLabel.setText (proc.getIRName(), juce::dontSendNotification);
}

//==============================================================================
void BloodyRabbitEditor::drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    auto f = r.toFloat();
    g.setColour (kPanel);
    g.fillRoundedRectangle (f, 10.0f);
    g.setColour (kDarkRed);
    g.drawRoundedRectangle (f.reduced (0.5f), 10.0f, 1.5f);

    g.setColour (kRed);
    g.setFont (makeFont (15.0f, true));
    g.drawText (title, r.getX() + 16, r.getY() + 8, r.getWidth() - 100, 22, juce::Justification::centredLeft);
    g.setColour (kDarkRed);
    g.fillRect (r.getX() + 16, r.getY() + 32, r.getWidth() - 32, 1);
}

void BloodyRabbitEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBlack);
    juce::ColourGradient glow (juce::Colour (0xff3a0508), (float) getWidth() * 0.5f, 100.0f,
                               kBlack, (float) getWidth() * 0.5f, 420.0f, true);
    g.setGradientFill (glow);
    g.fillRect (getLocalBounds());

    drawPanel (g, gatePanel,    "NOISE GATE");
    drawPanel (g, channelPanel, "CHANNEL  /  CABINET");
    drawPanel (g, ampPanel,     "AMP");
    drawPanel (g, odPanel,      "OVERDRIVE");
    drawPanel (g, revPanel,     "REVERB");

    if (logo.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (logo, logoArea.toFloat(), juce::RectanglePlacement::centred);
    }
}

void BloodyRabbitEditor::placeKnob (Knob& k, juce::Rectangle<int> a)
{
    k.label.setBounds (a.removeFromTop (18));
    k.slider.setBounds (a);
}

void BloodyRabbitEditor::resized()
{
    gatePanel    = { 24, 22, 260, 168 };
    logoArea     = { 296, 6, 328, 196 };
    channelPanel = { 636, 22, 260, 168 };
    ampPanel     = { 24, 206, 872, 200 };
    odPanel      = { 24, 420, 430, 184 };
    revPanel     = { 466, 420, 430, 184 };

    // gate
    gateOn.button.setBounds (gatePanel.getRight() - 78, gatePanel.getY() + 7, 64, 24);
    placeKnob (gateThresh, gatePanel.withTrimmedTop (40).reduced (50, 4));

    // channel + cab
    auto cp = channelPanel.reduced (16, 0);
    channel.button.setBounds (cp.getX(), channelPanel.getY() + 44, cp.getWidth(), 34);
    cabOn.button.setBounds (cp.getX(), channelPanel.getY() + 90, 104, 28);
    loadIR.setBounds    (cp.getX() + 112, channelPanel.getY() + 90, 58, 28);
    defaultIR.setBounds (cp.getX() + 174, channelPanel.getY() + 90, 54, 28);
    irLabel.setBounds   (cp.getX(), channelPanel.getY() + 128, cp.getWidth(), 22);

    // amp
    auto ap = ampPanel.withTrimmedTop (40).reduced (10, 6);
    const int w = ap.getWidth() / 6;
    for (auto* k : { &gain, &bass, &mid, &treble, &presence, &master })
        placeKnob (*k, ap.removeFromLeft (w).reduced (8, 0));

    // overdrive
    odOn.button.setBounds (odPanel.getRight() - 78, odPanel.getY() + 7, 64, 24);
    auto op = odPanel.withTrimmedTop (40).reduced (10, 4);
    const int ow = op.getWidth() / 3;
    for (auto* k : { &odDrive, &odTone, &odLevel })
        placeKnob (*k, op.removeFromLeft (ow).reduced (14, 0));

    // reverb
    revOn.button.setBounds (revPanel.getRight() - 78, revPanel.getY() + 7, 64, 24);
    auto rp = revPanel.withTrimmedTop (40).reduced (10, 4);
    const int rw = rp.getWidth() / 3;
    for (auto* k : { &revSize, &revTone, &revMix })
        placeKnob (*k, rp.removeFromLeft (rw).reduced (14, 0));
}
