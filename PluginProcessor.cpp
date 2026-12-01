#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <limits>

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout PocketLooperProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // 1) The footswitch. Link a MIDI note / CC / pedal to this in FL Studio.
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { footswitchID, 1 }, "Footswitch",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    // 2) Loop volume (the knob on the pedal).
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { levelID, 1 }, "Level",
                                                       NormalisableRange<float> (0.0f, 1.5f, 0.01f), 1.0f));

    // 3) How the linked button behaves.
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { modeID, 1 }, "Footswitch type",
                                                        StringArray { "Momentary", "Latch" }, 0));
    return layout;
}

//==============================================================================
PocketLooperProcessor::PocketLooperProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    footswitchValue = apvts.getRawParameterValue (footswitchID);
    levelValue      = apvts.getRawParameterValue (levelID);
    modeValue       = apvts.getRawParameterValue (modeID);
    footswitchParam = apvts.getParameter (footswitchID);

    // Listener: catches every change of the footswitch, even several inside one audio block.
    footswitchParam->addListener (this);
}

PocketLooperProcessor::~PocketLooperProcessor()
{
    footswitchParam->removeListener (this);
}

void PocketLooperProcessor::parameterValueChanged (int, float newValue)
{
    decoder.feed (newValue);
}

//==============================================================================
void PocketLooperProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);          // only drops the loop if the sample rate changed
    lastLevel = levelValue->load();
}

bool PocketLooperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();

    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == layouts.getMainInputChannelSet();
}

double PocketLooperProcessor::getTailLengthSeconds() const
{
    return engine.getState() != pocketlooper::LooperEngine::Empty
               ? std::numeric_limits<double>::infinity()
               : 0.0;
}

//==============================================================================
void PocketLooperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    if (clearRequested.exchange (false))
        engine.clear();

    // Hosts that set the parameter without telling listeners are covered by polling the value too.
    decoder.feed (footswitchValue->load());
    decoder.drain (engine, modeValue->load() >= 0.5f);

    const float level = levelValue->load();

    engine.process (buffer.getWritePointer (0),
                    numChannels > 1 ? buffer.getWritePointer (1) : nullptr,
                    numSamples, lastLevel, level);

    lastLevel = level;
}

//==============================================================================
juce::AudioProcessorEditor* PocketLooperProcessor::createEditor()
{
    return new PocketLooperEditor (*this);
}

// The footswitch position is deliberately not saved: loading a project must never "press" it.
void PocketLooperProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    if (auto child = state.getChildWithProperty ("id", footswitchID); child.isValid())
        state.removeChild (child, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PocketLooperProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PocketLooperProcessor();
}
