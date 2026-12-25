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
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void loadCabIR();
    void processMono (float* data, int numSamples);

    std::atomic<float> *pGain, *pBass, *pMid, *pTreble, *pPresence, *pMaster;

    br::NoiseGate gate;
    br::Amp amp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::dsp::Convolution convolution;
    juce::SmoothedValue<float> masterSmooth;

    juce::AudioBuffer<float> monoBuffer;
    int preparedBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BloodyRabbitProcessor)
};
