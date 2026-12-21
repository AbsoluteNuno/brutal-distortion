#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP.h"

class BloodyRabbitProcessor : public juce::AudioProcessor
{
public:
    BloodyRabbitProcessor();
    ~BloodyRabbitProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bloody Rabbit"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Cabinet IR handling (message thread)
    void loadDefaultIR();
    bool loadIRFromFile (const juce::File& file);
    juce::String getIRName() const { return irName; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    bool loadIRFromReader (std::unique_ptr<juce::AudioFormatReader> reader);
    void processMono (float* data, int numSamples);

    // parameter pointers
    std::atomic<float> *pDirty, *pGain, *pBass, *pMid, *pTreble, *pPresence, *pMaster,
                       *pOdOn, *pOdDrive, *pOdTone, *pOdLevel,
                       *pGateOn, *pGateThresh,
                       *pRevOn, *pRevSize, *pRevTone, *pRevMix,
                       *pCabOn;

    br::NoiseGate gate;
    br::Amp amp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::dsp::Convolution convolution;
    juce::Reverb reverb;
    juce::SmoothedValue<float> masterSmooth;

    juce::AudioBuffer<float> monoBuffer;
    int preparedBlockSize = 512;
    double currentSampleRate = 44100.0;

    juce::String irName, customIRPath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BloodyRabbitProcessor)
};
