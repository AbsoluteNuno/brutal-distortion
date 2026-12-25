#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout BloodyRabbitProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto knob = [&p] (const char* id, const char* name)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                            NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
                                                            AudioParameterFloatAttributes().withStringFromValueFunction (
                                                                [] (float v, int) { return String (v, 1); })));
    };

    knob ("gain",     "Gain");
    knob ("bass",     "Bass");
    knob ("mid",      "Mid");
    knob ("treble",   "Treble");
    knob ("presence", "Presence");
    knob ("master",   "Master");

    return { p.begin(), p.end() };
}

//==============================================================================
BloodyRabbitProcessor::BloodyRabbitProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pGain = get ("gain");   pBass = get ("bass");   pMid = get ("mid");
    pTreble = get ("treble"); pPresence = get ("presence"); pMaster = get ("master");

    loadCabIR();
}

bool BloodyRabbitProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    const auto in  = l.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

//==============================================================================
void BloodyRabbitProcessor::loadCabIR()
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    auto stream = std::make_unique<juce::MemoryInputStream> (BinaryData::cab_wav, (size_t) BinaryData::cab_wavSize, false);
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (std::move (stream)));
    if (reader == nullptr || reader->lengthInSamples < 16) return;

    const int len   = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 2.0));
    const int numCh = (int) juce::jmax (1u, reader->numChannels);

    juce::AudioBuffer<float> tmp (numCh, len);
    reader->read (&tmp, 0, len, 0, true, true);

    juce::AudioBuffer<float> mono (1, len);
    mono.clear();
    for (int c = 0; c < numCh; ++c)
        mono.addFrom (0, 0, tmp, c, 0, len, 1.0f / (float) numCh);

    // same energy normalisation that was used when the amp was matched to the reference
    double sumSq = 0.0;
    const float* r = mono.getReadPointer (0);
    for (int i = 0; i < len; ++i) sumSq += (double) r[i] * r[i];
    if (sumSq < 1.0e-12) return;
    mono.applyGain ((float) std::sqrt (0.3 / sumSq));

    convolution.loadImpulseResponse (std::move (mono), reader->sampleRate,
                                     juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::no,
                                     juce::dsp::Convolution::Normalise::no);
}

//==============================================================================
void BloodyRabbitProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedBlockSize = juce::jmax (1, samplesPerBlock);
    monoBuffer.setSize (1, preparedBlockSize);

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);   // 4x
    oversampler->initProcessing ((size_t) preparedBlockSize);
    oversampler->reset();
    setLatencySamples ((int) std::ceil (oversampler->getLatencyInSamples()));

    amp.prepare (sampleRate * 4.0);

    gate.prepare (sampleRate);
    gate.setThresholdDb (-52.0f);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) preparedBlockSize, 1 };
    convolution.prepare (spec);
    convolution.reset();

    masterSmooth.reset (sampleRate, 0.03);
    const float m = pMaster->load() / 5.0f;
    masterSmooth.setCurrentAndTargetValue (m * m);
}

//==============================================================================
void BloodyRabbitProcessor::processMono (float* data, int num)
{
    // 1) tight noise gate
    for (int i = 0; i < num; ++i) data[i] = gate.process (data[i]);

    // 2) amp, oversampled 4x
    br::AmpParams ap;
    ap.gain = pGain->load(); ap.bass = pBass->load(); ap.mid = pMid->load();
    ap.treble = pTreble->load(); ap.presence = pPresence->load();
    amp.update (ap);

    float* chans[1] = { data };
    juce::dsp::AudioBlock<float> block (chans, 1, (size_t) num);
    auto osBlock = oversampler->processSamplesUp (block);
    float* os = osBlock.getChannelPointer (0);
    const int osNum = (int) osBlock.getNumSamples();
    for (int i = 0; i < osNum; ++i) os[i] = amp.process (os[i]);
    oversampler->processSamplesDown (block);

    // 3) cabinet IR
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    convolution.process (ctx);
}

void BloodyRabbitProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n      = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);
    if (numIn == 0 || n == 0) return;

    if (monoBuffer.getNumSamples() < n) monoBuffer.setSize (1, n, false, false, true);
    float* mono = monoBuffer.getWritePointer (0);

    // guitar = input channel 1
    juce::FloatVectorOperations::copy (mono, buffer.getReadPointer (0), n);

    for (int start = 0; start < n; start += preparedBlockSize)
        processMono (mono + start, juce::jmin (preparedBlockSize, n - start));

    // master volume (noon = unity gain, as when the tone was matched)
    const float m = pMaster->load() / 5.0f;
    masterSmooth.setTargetValue (m * m);

    for (int ch = 0; ch < numOut; ++ch)
        juce::FloatVectorOperations::copy (buffer.getWritePointer (ch), mono, n);

    for (int i = 0; i < n; ++i)
    {
        const float g = masterSmooth.getNextValue();
        for (int ch = 0; ch < numOut; ++ch)
        {
            float* d = buffer.getWritePointer (ch);
            float v = d[i] * g;
            if (! std::isfinite (v)) v = 0.0f;
            d[i] = juce::jlimit (-4.0f, 4.0f, v);
        }
    }
}

//==============================================================================
void BloodyRabbitProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void BloodyRabbitProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BloodyRabbitProcessor::createEditor() { return new BloodyRabbitEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BloodyRabbitProcessor(); }
