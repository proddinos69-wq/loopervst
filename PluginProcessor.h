#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "FootswitchDecoder.h"
#include "LooperEngine.h"

class PocketLooperProcessor final : public juce::AudioProcessor,
                                    private juce::AudioProcessorParameter::Listener
{
public:
    // Parameter IDs. "footswitch" is declared FIRST on purpose: FL Studio's
    // "Link all parameters" starts at the top of the list.
    static constexpr const char* footswitchID = "footswitch";
    static constexpr const char* levelID      = "level";
    static constexpr const char* modeID       = "switchmode";

    PocketLooperProcessor();
    ~PocketLooperProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Pocket Looper"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;   // "infinite" while a loop exists, so hosts never cut it off

    int getNumPrograms() override                             { return 1; }
    int getCurrentProgram() override                          { return 0; }
    void setCurrentProgram (int) override                     {}
    const juce::String getProgramName (int) override          { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    pocketlooper::LooperEngine& getEngine() noexcept { return engine; }
    void requestClear() noexcept { clearRequested.store (true); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void parameterValueChanged (int, float newValue) override;
    void parameterGestureChanged (int, bool) override {}

    pocketlooper::LooperEngine      engine;
    pocketlooper::FootswitchDecoder decoder;

    std::atomic<float>* footswitchValue = nullptr;
    std::atomic<float>* levelValue      = nullptr;
    std::atomic<float>* modeValue       = nullptr;
    juce::RangedAudioParameter* footswitchParam = nullptr;

    std::atomic<bool> clearRequested { false };
    float lastLevel = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketLooperProcessor)
};
