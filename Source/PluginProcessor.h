#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Tuner.h"

class AutotuneProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    AutotuneProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Autotune Live"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool popFrame (PitchFrame& f);
    std::array<bool, 12> effectiveMask() const;
    int currentLatency() const { return engines[(size_t) curVoice].latency(); }

    static const juce::StringArray noteNames;
    juce::AudioProcessorValueTreeState apvts;

private:
    void handleAsyncUpdate() override { setLatencySamples (engines[(size_t) curVoice].latency()); }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    TunerParams makeParams() const;

    std::array<Tuner, 5> engines;
    int curVoice = 2;
    std::vector<float> mono, wet;
    juce::AbstractFifo fifo { 4096 };
    std::array<PitchFrame, 4096> fifoData;
    std::atomic<float> *pRt, *pFlex, *pVib, *pStr, *pMix, *pRef, *pKey, *pScale, *pVoice, *pBypass;
    std::array<std::atomic<float>*, 12> pNote;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutotuneProcessor)
};
