#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout BloodyRabbitProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto knob = [&p] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                            NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
                                                            AudioParameterFloatAttributes().withStringFromValueFunction (
                                                                [] (float v, int) { return String (v, 1); })));
    };
    auto toggle = [&p] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    toggle ("dirty",    "Dirty Channel", true);
    knob   ("gain",     "Gain",     5.0f);
    knob   ("bass",     "Bass",     5.0f);
    knob   ("mid",      "Mid",      5.0f);
    knob   ("treble",   "Treble",   5.0f);
    knob   ("presence", "Presence", 5.0f);
    knob   ("master",   "Master",   5.0f);

    toggle ("od_on",    "Overdrive On", false);
    knob   ("od_drive", "OD Drive", 4.0f);
    knob   ("od_tone",  "OD Tone",  5.0f);
    knob   ("od_level", "OD Level", 6.0f);

    toggle ("gate_on",  "Gate On", true);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "gate_thresh", 1 }, "Gate Threshold",
                                                        NormalisableRange<float> (-80.0f, -20.0f, 0.1f), -52.0f,
                                                        AudioParameterFloatAttributes().withStringFromValueFunction (
                                                            [] (float v, int) { return String (v, 1) + " dB"; })));

    toggle ("rev_on",   "Reverb On", false);
    knob   ("rev_size", "Reverb Size", 4.0f);
    knob   ("rev_tone", "Reverb Tone", 5.0f);
    knob   ("rev_mix",  "Reverb Mix",  3.0f);

    toggle ("cab_on",   "Cab IR On", true);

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
    pDirty = get ("dirty");   pGain = get ("gain");     pBass = get ("bass");   pMid = get ("mid");
    pTreble = get ("treble"); pPresence = get ("presence"); pMaster = get ("master");
    pOdOn = get ("od_on");    pOdDrive = get ("od_drive");  pOdTone = get ("od_tone"); pOdLevel = get ("od_level");
    pGateOn = get ("gate_on"); pGateThresh = get ("gate_thresh");
    pRevOn = get ("rev_on");  pRevSize = get ("rev_size");  pRevTone = get ("rev_tone"); pRevMix = get ("rev_mix");
    pCabOn = get ("cab_on");

    loadDefaultIR();
}

bool BloodyRabbitProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    const auto in  = l.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

//==============================================================================
void BloodyRabbitProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate  = sampleRate;
    preparedBlockSize  = juce::jmax (1, samplesPerBlock);

    monoBuffer.setSize (1, preparedBlockSize);

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);   // 4x
    oversampler->initProcessing ((size_t) preparedBlockSize);
    oversampler->reset();
    setLatencySamples ((int) std::ceil (oversampler->getLatencyInSamples()));

    amp.prepare (sampleRate * 4.0);
    gate.prepare (sampleRate);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) preparedBlockSize, 1 };
    convolution.prepare (spec);
    convolution.reset();

    reverb.setSampleRate (sampleRate);
    reverb.reset();

    masterSmooth.reset (sampleRate, 0.03);
    const float m = pMaster->load() / 10.0f;
    masterSmooth.setCurrentAndTargetValue (m * m * 2.0f);
}

//==============================================================================
void BloodyRabbitProcessor::processMono (float* data, int num)
{
    // 1) noise gate
    if (pGateOn->load() > 0.5f)
    {
        gate.setThresholdDb (pGateThresh->load());
        for (int i = 0; i < num; ++i) data[i] = gate.process (data[i]);
    }

    // 2) overdrive + amp, oversampled 4x
    br::AmpParams ap;
    ap.dirty = pDirty->load() > 0.5f;
    ap.gain = pGain->load(); ap.bass = pBass->load(); ap.mid = pMid->load();
    ap.treble = pTreble->load(); ap.presence = pPresence->load();
    ap.odOn = pOdOn->load() > 0.5f;
    ap.odDrive = pOdDrive->load(); ap.odTone = pOdTone->load(); ap.odLevel = pOdLevel->load();
    amp.update (ap);

    float* chans[1] = { data };
    juce::dsp::AudioBlock<float> block (chans, 1, (size_t) num);
    auto osBlock = oversampler->processSamplesUp (block);
    float* os = osBlock.getChannelPointer (0);
    const int osNum = (int) osBlock.getNumSamples();
    for (int i = 0; i < osNum; ++i) os[i] = amp.process (os[i]);
    oversampler->processSamplesDown (block);

    // 3) cabinet IR
    if (pCabOn->load() > 0.5f)
    {
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        convolution.process (ctx);
    }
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

    for (int ch = 0; ch < numOut; ++ch)
        juce::FloatVectorOperations::copy (buffer.getWritePointer (ch), mono, n);

    // 4) reverb pedal
    {
        juce::Reverb::Parameters rp;
        const bool on = pRevOn->load() > 0.5f;
        rp.roomSize   = 0.2f + 0.78f * (pRevSize->load() / 10.0f);
        rp.damping    = 1.0f - (pRevTone->load() / 10.0f) * 0.9f;
        rp.wetLevel   = on ? (pRevMix->load() / 10.0f) * 0.28f : 0.0f;
        rp.dryLevel   = 0.5f;
        rp.width      = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);

        if (numOut >= 2) reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
        else             reverb.processMono   (buffer.getWritePointer (0), n);
    }

    // 5) master volume (+ safety)
    const float m = pMaster->load() / 10.0f;
    masterSmooth.setTargetValue (m * m * 2.0f);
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
bool BloodyRabbitProcessor::loadIRFromReader (std::unique_ptr<juce::AudioFormatReader> reader)
{
    if (reader == nullptr || reader->lengthInSamples < 16) return false;

    const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 2.0));
    const int numCh = (int) juce::jmax (1u, reader->numChannels);

    juce::AudioBuffer<float> tmp (numCh, len);
    reader->read (&tmp, 0, len, 0, true, true);

    juce::AudioBuffer<float> mono (1, len);
    mono.clear();
    for (int c = 0; c < numCh; ++c)
        mono.addFrom (0, 0, tmp, c, 0, len, 1.0f / (float) numCh);

    // normalise: constant energy => similar loudness whatever IR is loaded
    double sumSq = 0.0;
    const float* r = mono.getReadPointer (0);
    for (int i = 0; i < len; ++i) sumSq += (double) r[i] * r[i];
    if (sumSq < 1.0e-12) return false;
    mono.applyGain ((float) std::sqrt (0.3 / sumSq));

    convolution.loadImpulseResponse (std::move (mono), reader->sampleRate,
                                     juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::no,
                                     juce::dsp::Convolution::Normalise::no);
    return true;
}

void BloodyRabbitProcessor::loadDefaultIR()
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    auto stream = std::make_unique<juce::MemoryInputStream> (BinaryData::cab_wav, (size_t) BinaryData::cab_wavSize, false);
    if (loadIRFromReader (std::unique_ptr<juce::AudioFormatReader> (fm.createReaderFor (std::move (stream)))))
    {
        irName = "Carvin 4x12 Eminence British 100 (default)";
        customIRPath = {};
    }
}

bool BloodyRabbitProcessor::loadIRFromFile (const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    if (loadIRFromReader (std::unique_ptr<juce::AudioFormatReader> (fm.createReaderFor (file))))
    {
        irName = file.getFileNameWithoutExtension();
        customIRPath = file.getFullPathName();
        return true;
    }
    return false;
}

//==============================================================================
void BloodyRabbitProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", customIRPath, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void BloodyRabbitProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const juce::String path = tree.getProperty ("irPath").toString();
            apvts.replaceState (tree);

            juce::File f (path);
            if (path.isNotEmpty() && f.existsAsFile()) { if (! loadIRFromFile (f)) loadDefaultIR(); }
            else                                         loadDefaultIR();
        }
}

juce::AudioProcessorEditor* BloodyRabbitProcessor::createEditor() { return new BloodyRabbitEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BloodyRabbitProcessor(); }
