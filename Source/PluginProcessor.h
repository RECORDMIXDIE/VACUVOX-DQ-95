#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/DQ95ChannelEngine.h"

class VacuvoxDQ95AudioProcessor : public juce::AudioProcessor,
                                  private juce::AudioProcessorValueTreeState::Listener
{
public:
    VacuvoxDQ95AudioProcessor();
    ~VacuvoxDQ95AudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }

    // Parameter ID builders for Channel 0 (Ch.1 / L / Mid) and Channel 1 (Ch.2 / R / Side)
    static juce::String bandParamId (int ch, int band, const juce::String& suffix);
    static juce::String chParamId   (int ch, const juce::String& suffix);

    // Real-time peak meters (for optional subtle headroom feedback)
    float getOutputPeak (int ch) const noexcept { return outPeak_[ch].load (std::memory_order_relaxed); }

    void loadFactoryPreset (int presetIndex);
    static const juce::StringArray& getFactoryPresetNames();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void syncEngineParameters();

    juce::AudioProcessorValueTreeState apvts_;
    dq95::DQ95StereoEngine engine_;

    std::atomic<bool> isSyncingLink_ { false };
    std::atomic<int> currentPresetIndex_ { 0 };
    std::array<std::atomic<float>, 2> outPeak_ { 0.0f, 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VacuvoxDQ95AudioProcessor)
};
