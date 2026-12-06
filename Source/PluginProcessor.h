#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "GlueDSP.h"

class GlueProcessor : public juce::AudioProcessor
{
public:
    GlueProcessor();
    ~GlueProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Glue"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> grMeterDb { 0.0f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

private:
    dviance::GlueDSP dsp;
    juce::SmoothedValue<float> sGlue, sGrit, sMood, sTone, sMix, sOut, sPhys, sSag, sSpread;
    std::atomic<float>* pGlue = nullptr; std::atomic<float>* pGrit = nullptr;
    std::atomic<float>* pMood = nullptr; std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pMix = nullptr;  std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pPhys = nullptr; std::atomic<float>* pSag = nullptr;
    std::atomic<float>* pSpread = nullptr;
    std::atomic<float>* pBypass = nullptr;
    float bypassMix = 0.0f, bypassStep = 0.001f;   // 1 = dry, 20 ms fade (no click on DAW bypass)
    juce::AudioBuffer<float> dryCopy;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlueProcessor)
};
