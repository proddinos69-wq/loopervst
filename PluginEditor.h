#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

namespace pl_ui
{
    // Silver pedal knob.
    class PedalLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                               juce::Slider&) override;
    };

    // The big stomp switch. Reports mouse down / up; shows the "hold to clear" ring.
    class FootswitchButton final : public juce::Component
    {
    public:
        FootswitchButton();

        std::function<void (bool)> onChange;

        bool isDown() const noexcept { return down; }
        void setHoldProgress (float p);

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        bool  down = false;
        float hold = 0.0f;
    };
}

//==============================================================================
class PocketLooperEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit PocketLooperEditor (PocketLooperProcessor&);
    ~PocketLooperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void footswitchChanged (bool down);

    void paintPedal (juce::Graphics&);
    void paintStatus (juce::Graphics&);
    void buildInstructions();
    float pedalY (float fraction) const noexcept;

    PocketLooperProcessor& proc;
    juce::RangedAudioParameter* footParam;
    juce::RangedAudioParameter* modeParam;

    pl_ui::PedalLookAndFeel laf;      // must outlive the widgets that use it

    juce::Slider levelKnob;
    std::unique_ptr<juce::SliderParameterAttachment> levelAttach;

    pl_ui::FootswitchButton footswitch;

    juce::TextButton clearButton { "CLEAR LOOP" };
    juce::TextButton modeButton;
    std::unique_ptr<juce::ParameterAttachment> modeAttach;

    juce::Rectangle<float> pedal, statusCard, howToArea, connectArea;
    juce::Rectangle<int>   pedalDirty, levelLabelBounds, statusDirty;
    juce::TextLayout       howTo, connect;

    bool guiHolding = false;
    unsigned lastPedalKey = 0xffffffffu;
    juce::uint64 lastStatusKey = ~(juce::uint64) 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketLooperEditor)
};
