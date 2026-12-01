#include "PluginEditor.h"

using pocketlooper::LooperEngine;

namespace
{
    const juce::Colour bgColour   (0xff16171b);
    const juce::Colour cardColour (0xff202228);
    const juce::Colour textColour (0xffe8e8ec);
    const juce::Colour dimColour  (0xff9aa0ab);
    const juce::Colour accent     (0xffe5453d);
    const juce::Colour ledGreen   (0xff43e05a);
    const juce::Colour ledAmber   (0xffffb020);
    const juce::Colour ledRed     (0xffff3b30);
    const juce::Colour holdYellow (0xffffe27a);

    constexpr float holdShowThreshold = 0.08f;     // don't flash the hold UI on a normal tap

    juce::Font mkFont (float height, bool bold = false, bool italic = false, float kerning = 0.0f)
    {
        int style = juce::Font::plain;
        if (bold)   style |= juce::Font::bold;
        if (italic) style |= juce::Font::italic;
        return juce::Font (juce::FontOptions (height, style).withKerningFactor (kerning));
    }

    juce::String formatTime (float seconds)
    {
        const int mins = (int) (seconds / 60.0f);
        return juce::String::formatted ("%d:%04.1f", mins, seconds - 60.0f * (float) mins);
    }

    juce::String layersText (int n) { return n == 1 ? juce::String ("1 layer") : juce::String (n) + " layers"; }

    struct Look { juce::String title, sub; juce::Colour colour; };

    Look describe (LooperEngine::State state, int layers, float seconds, float hold)
    {
        if (hold > holdShowThreshold)
        {
            const float left = (float) LooperEngine::holdToClearSeconds * (1.0f - hold);
            return { "HOLD TO CLEAR", "Keep holding... loop is erased in " + juce::String (left, 1) + " s", holdYellow };
        }

        switch (state)
        {
            case LooperEngine::Recording:
                return { "RECORDING", formatTime (seconds) + "   -   tap to close the loop", ledRed };
            case LooperEngine::Playing:
                return { "LOOPING", "Loop " + juce::String (seconds, 1) + " s   -   " + layersText (layers) + "   -   tap to overdub", ledGreen };
            case LooperEngine::Overdubbing:
                return { "OVERDUBBING", "Recording layer " + juce::String (layers) + "   -   tap to go back to playback", ledAmber };
            case LooperEngine::Empty:
            default:
                return { "EMPTY", "Tap the footswitch to start recording.", dimColour };
        }
    }

    void drawIcon (juce::Graphics& g, int which, juce::Point<float> c, float s, bool lit)
    {
        g.setColour (lit ? juce::Colours::white : juce::Colour (0xffefc7c4).withAlpha (0.35f));

        switch (which)
        {
            case 0:  g.fillRect (juce::Rectangle<float> (s, s).withCentre (c)); break;           // stop
            case 1:  g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (c)); break;        // record
            default:                                                                              // play
            {
                juce::Path p;
                p.addTriangle (c.x - s * 0.45f, c.y - s * 0.55f, c.x - s * 0.45f, c.y + s * 0.55f, c.x + s * 0.6f, c.y);
                g.fillPath (p);
                break;
            }
        }
    }
}

//==============================================================================
namespace pl_ui
{
    void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                             float pos, float startAngle, float endAngle, juce::Slider&)
    {
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const auto disc = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (disc.translated (0.0f, 3.0f).expanded (1.0f));

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe3e5e8), c.x - r * 0.7f, c.y - r * 0.8f,
                                                 juce::Colour (0xff62666d), c.x + r * 0.7f, c.y + r * 0.9f, false));
        g.fillEllipse (disc);

        g.setColour (juce::Colours::black.withAlpha (0.28f));
        for (int i = 0; i < 40; ++i)                                   // knurled edge
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 40.0f;
            g.drawLine (juce::Line<float> (c.getPointOnCircumference (r * 0.92f, a), c.getPointOnCircumference (r, a)), 1.0f);
        }

        const auto cap = disc.reduced (r * 0.16f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f6), c.x - r * 0.4f, c.y - r * 0.5f,
                                                 juce::Colour (0xff9a9ea6), c.x + r * 0.5f, c.y + r * 0.6f, false));
        g.fillEllipse (cap);
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.drawEllipse (cap, 1.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.9f, -r * 0.80f, 3.8f, r * 0.46f, 1.6f);
        g.setColour (juce::Colour (0xff25272c));
        g.fillPath (pointer, juce::AffineTransform::rotation (startAngle + pos * (endAngle - startAngle)).translated (c.x, c.y));
    }

    //==========================================================================
    FootswitchButton::FootswitchButton()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void FootswitchButton::setHoldProgress (float p)
    {
        if (std::abs (p - hold) > 0.01f || ((p == 0.0f) != (hold == 0.0f)))
        {
            hold = p;
            repaint();
        }
    }

    void FootswitchButton::mouseDown (const juce::MouseEvent&)
    {
        down = true;
        repaint();
        if (onChange) onChange (true);
    }

    void FootswitchButton::mouseUp (const juce::MouseEvent&)
    {
        if (! down)
            return;

        down = false;
        repaint();
        if (onChange) onChange (false);
    }

    void FootswitchButton::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 9.0f;
        auto disc = [&] (float radius) { return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c); };

        if (hold > holdShowThreshold)                       // "hold to clear" progress ring
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, R + 5.5f, R + 5.5f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * hold, true);
            g.setColour (holdYellow);
            g.strokePath (arc, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (disc (R).translated (0.0f, 3.0f));

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff1f2f4), c.x, c.y - R,                      // chrome ring
                                                 juce::Colour (0xff6a6e75), c.x, c.y + R, false));
        g.fillEllipse (disc (R));

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2e33), c.x, c.y - R * 0.84f,              // groove
                                                 juce::Colour (0xff55585f), c.x, c.y + R * 0.84f, false));
        g.fillEllipse (disc (R * 0.84f));

        const float capR = R * 0.68f;
        const float dy = down ? 1.5f : 0.0f;
        const auto cap = disc (capR).translated (0.0f, dy);

        g.setGradientFill (down
            ? juce::ColourGradient (juce::Colour (0xffb9bcc2), c.x, c.y - capR, juce::Colour (0xff6f737a), c.x, c.y + capR, false)
            : juce::ColourGradient (juce::Colour (0xfff7f8f9), c.x - capR * 0.5f, c.y - capR, juce::Colour (0xff8a8e96), c.x + capR * 0.5f, c.y + capR, false));
        g.fillEllipse (cap);

        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawEllipse (cap, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (down ? 0.15f : 0.45f));
        g.drawEllipse (cap.reduced (capR * 0.18f), 1.2f);
    }
}

//==============================================================================
PocketLooperEditor::PocketLooperEditor (PocketLooperProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      footParam (p.apvts.getParameter (PocketLooperProcessor::footswitchID)),
      modeParam (p.apvts.getParameter (PocketLooperProcessor::modeID))
{
    setSize (860, 640);
    setResizable (false, false);
    setWantsKeyboardFocus (false);

    pedal      = { 45.0f, 30.0f, 240.0f, 580.0f };
    pedalDirty = pedal.expanded (16.0f, 6.0f).toNearestInt();
    statusCard = { 340.0f, 30.0f, 480.0f, 118.0f };
    statusDirty = statusCard.toNearestInt();
    levelLabelBounds = juce::Rectangle<int> (120, 18).withCentre ({ (int) pedal.getCentreX(), (int) pedalY (0.215f) });

    // knob = loop level
    levelKnob.setLookAndFeel (&laf);
    levelKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    levelKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    levelKnob.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    levelKnob.setDoubleClickReturnValue (true, 1.0);
    levelKnob.setMouseDragSensitivity (160);
    addAndMakeVisible (levelKnob);
    levelAttach = std::make_unique<juce::SliderParameterAttachment> (*p.apvts.getParameter (PocketLooperProcessor::levelID), levelKnob);
    levelKnob.onValueChange = [this] { repaint (levelLabelBounds); };

    // footswitch
    footswitch.onChange = [this] (bool down) { footswitchChanged (down); };
    addAndMakeVisible (footswitch);

    // buttons
    const auto styleButton = [] (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2e36));
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a3e48));
        b.setColour (juce::TextButton::textColourOffId, textColour);
        b.setColour (juce::TextButton::textColourOnId, textColour);
        b.setWantsKeyboardFocus (false);
    };

    styleButton (clearButton);
    clearButton.onClick = [this] { proc.requestClear(); };
    addAndMakeVisible (clearButton);

    styleButton (modeButton);
    modeAttach = std::make_unique<juce::ParameterAttachment> (*modeParam, [this] (float v)
    {
        modeButton.setButtonText (v >= 0.5f ? "FOOTSWITCH TYPE:  LATCH   (click to change)"
                                            : "FOOTSWITCH TYPE:  MOMENTARY   (click to change)");
    });
    modeAttach->sendInitialUpdate();
    modeButton.onClick = [this] { modeAttach->setValueAsCompleteGesture (modeParam->getValue() < 0.5f ? 1.0f : 0.0f); };
    addAndMakeVisible (modeButton);

    buildInstructions();
    resized();
    startTimerHz (24);
}

PocketLooperEditor::~PocketLooperEditor()
{
    stopTimer();
    levelKnob.setLookAndFeel (nullptr);

    if (guiHolding)                                   // window closed while the on-screen switch was held
    {
        footParam->setValueNotifyingHost (0.0f);
        footParam->endChangeGesture();
    }
}

float PocketLooperEditor::pedalY (float fraction) const noexcept
{
    return pedal.getY() + pedal.getHeight() * fraction;
}

void PocketLooperEditor::resized()
{
    const int cx = (int) pedal.getCentreX();

    levelKnob.setBounds (juce::Rectangle<int> (86, 86).withCentre ({ cx, (int) pedalY (0.13f) }));
    footswitch.setBounds (juce::Rectangle<int> (134, 134).withCentre ({ cx, (int) pedalY (0.765f) }));

    clearButton.setBounds (340, 162, 130, 32);
    modeButton.setBounds (480, 162, 340, 32);
}

//==============================================================================
// The on-screen switch moves the real "Footswitch" parameter, exactly like a linked MIDI
// button does. That is also what lets FL Studio's "link to controller" pick it up.
void PocketLooperEditor::footswitchChanged (bool down)
{
    const bool latch = modeParam->getValue() >= 0.5f;

    if (latch)
    {
        if (down)                                     // one flip per click
        {
            footParam->beginChangeGesture();
            footParam->setValueNotifyingHost (footParam->getValue() >= 0.5f ? 0.0f : 1.0f);
            footParam->endChangeGesture();
        }
    }
    else if (down)
    {
        guiHolding = true;
        footParam->beginChangeGesture();
        footParam->setValueNotifyingHost (1.0f);
    }
    else if (guiHolding)
    {
        guiHolding = false;
        footParam->setValueNotifyingHost (0.0f);
        footParam->endChangeGesture();
    }
}

//==============================================================================
void PocketLooperEditor::timerCallback()
{
    const auto& e = proc.getEngine();
    const auto state  = e.getState();
    const int  layers = e.getLayers();
    const float hold  = e.getHoldProgress();
    const float secs  = e.getLoopSeconds();
    const float pos   = e.getPosition();

    const bool holdActive = hold > holdShowThreshold;
    footswitch.setHoldProgress (holdActive ? hold : 0.0f);

    const auto ms = juce::Time::getMillisecondCounter();
    const unsigned blink = holdActive ? ((ms / 90u) & 1u)
                                      : (state == LooperEngine::Recording ? ((ms / 350u) & 1u) : 0u);

    const unsigned pedalKey = (unsigned) state | ((holdActive ? 1u : 0u) << 4) | (blink << 5);
    if (pedalKey != lastPedalKey)
    {
        lastPedalKey = pedalKey;
        repaint (pedalDirty);
    }

    const juce::uint64 statusKey = (juce::uint64) state
                                 | ((juce::uint64) juce::jlimit (0, 255, layers) << 2)
                                 | ((juce::uint64) juce::jlimit (0, 4095, (int) (secs * 10.0f)) << 10)
                                 | ((juce::uint64) juce::jlimit (0, 255, (int) (pos * 200.0f)) << 22)
                                 | ((juce::uint64) juce::jlimit (0, 31, (int) (hold * 20.0f)) << 30);
    if (statusKey != lastStatusKey)
    {
        lastStatusKey = statusKey;
        repaint (statusDirty);
    }
}

//==============================================================================
void PocketLooperEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgColour);

    paintPedal (g);
    paintStatus (g);

    g.setColour (juce::Colour (0xff2a2d35));
    g.fillRect (juce::Rectangle<float> (connectArea.getX(), connectArea.getY() - 12.0f, connectArea.getWidth(), 1.0f));

    howTo.draw (g, howToArea);
    connect.draw (g, connectArea);
}

void PocketLooperEditor::paintPedal (juce::Graphics& g)
{
    const auto state  = proc.getEngine().getState();
    const float hold  = proc.getEngine().getHoldProgress();
    const bool holdActive = hold > holdShowThreshold;
    const float cx = pedal.getCentreX();
    const auto ms = juce::Time::getMillisecondCounter();

    // side jacks (left = in, right = out), drawn first so the body overlaps them
    auto jack = [&] (float x, float centreY)
    {
        const juce::Rectangle<float> r (x, centreY - 22.0f, 14.0f, 44.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9ccd1), r.getX(), 0.0f, juce::Colour (0xff5a5e65), r.getRight(), 0.0f, false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff1a1b1e));
        g.drawRoundedRectangle (r, 3.0f, 1.2f);
    };
    jack (pedal.getX() - 11.0f, pedalY (0.46f));
    jack (pedal.getRight() - 3.0f, pedalY (0.31f));

    // body
    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillRoundedRectangle (pedal.translated (0.0f, 7.0f), 13.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffea3a32), 0.0f, pedal.getY(),
                                             juce::Colour (0xffae1b19), 0.0f, pedal.getBottom(), false));
    g.fillRoundedRectangle (pedal, 13.0f);

    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawRoundedRectangle (pedal.reduced (2.0f), 11.0f, 1.5f);
    g.setColour (juce::Colour (0xff650e0c));
    g.drawRoundedRectangle (pedal, 13.0f, 1.6f);

    // level label
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (mkFont (12.0f, true, false, 0.1f));
    g.drawText ("LEVEL  " + juce::String ((int) std::round (levelKnob.getValue() * 100.0)) + "%",
                levelLabelBounds, juce::Justification::centred);

    // LOOPER box with the three state icons
    const auto box = juce::Rectangle<float> (pedal.getWidth() - 60.0f, pedal.getHeight() * 0.105f).withCentre ({ cx, pedalY (0.315f) });
    g.setColour (juce::Colour (0xffefc7c4).withAlpha (0.8f));
    g.drawRoundedRectangle (box, 5.0f, 1.5f);

    g.setColour (juce::Colour (0xfff6dcda));
    g.setFont (mkFont (18.0f, false, false, 0.28f));
    g.drawText ("LOOPER", box.withTrimmedBottom (box.getHeight() * 0.42f).translated (0.0f, 3.0f), juce::Justification::centred);

    const float iy = box.getBottom() - box.getHeight() * 0.27f;
    drawIcon (g, 0, { cx - 32.0f, iy }, 11.0f, state == LooperEngine::Empty);
    drawIcon (g, 1, { cx,         iy }, 12.0f, state == LooperEngine::Recording || state == LooperEngine::Overdubbing);
    drawIcon (g, 2, { cx + 32.0f, iy }, 12.0f, state == LooperEngine::Playing   || state == LooperEngine::Overdubbing);

    // LED
    juce::Colour led;
    bool lit = true;

    if (holdActive)                                    // flashes while the loop is about to be erased
    {
        led = holdYellow;
        lit = ((ms / 90u) & 1u) == 0;
    }
    else
    {
        switch (state)
        {
            case LooperEngine::Recording:   led = ledRed;    lit = ((ms / 350u) & 1u) == 0; break;
            case LooperEngine::Playing:     led = ledGreen;  break;
            case LooperEngine::Overdubbing: led = ledAmber;  break;
            case LooperEngine::Empty:
            default:                        led = ledGreen;  lit = false; break;
        }
    }

    const juce::Point<float> lc (cx, pedalY (0.455f));
    if (lit)
    {
        g.setGradientFill (juce::ColourGradient (led.withAlpha (0.45f), lc.x, lc.y, led.withAlpha (0.0f), lc.x + 40.0f, lc.y, true));
        g.fillEllipse (juce::Rectangle<float> (80.0f, 80.0f).withCentre (lc));
    }

    g.setColour (juce::Colour (0xff141416));
    g.fillEllipse (juce::Rectangle<float> (36.0f, 36.0f).withCentre (lc));
    g.setColour (juce::Colour (0xff3a3a3f));
    g.drawEllipse (juce::Rectangle<float> (36.0f, 36.0f).withCentre (lc), 1.5f);

    const auto face = lit ? led : led.withMultipliedBrightness (0.28f).withMultipliedSaturation (0.7f);
    g.setGradientFill (juce::ColourGradient (face.brighter (lit ? 0.5f : 0.0f), lc.x - 5.0f, lc.y - 6.0f, face, lc.x + 8.0f, lc.y + 9.0f, true));
    g.fillEllipse (juce::Rectangle<float> (25.0f, 25.0f).withCentre (lc));

    // name plate and footswitch label
    g.setColour (juce::Colours::white);
    g.setFont (mkFont (27.0f, true, true));
    g.drawText ("Pocket Looper", juce::Rectangle<float> (pedal.getWidth(), 34.0f).withCentre ({ cx, pedalY (0.565f) }), juce::Justification::centred);

    g.setColour (juce::Colours::white.withAlpha (0.82f));
    g.setFont (mkFont (11.5f, false, false, 0.22f));
    g.drawText ("MINI LOOPER", juce::Rectangle<float> (pedal.getWidth(), 16.0f).withCentre ({ cx, pedalY (0.615f) }), juce::Justification::centred);

    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.setFont (mkFont (14.0f, true, false, 0.14f));
    g.drawText ("FOOTSWITCH", juce::Rectangle<float> (pedal.getWidth(), 18.0f).withCentre ({ cx, pedalY (0.945f) }), juce::Justification::centred);
}

void PocketLooperEditor::paintStatus (juce::Graphics& g)
{
    const auto& e = proc.getEngine();
    const auto look = describe (e.getState(), e.getLayers(), e.getLoopSeconds(), e.getHoldProgress());

    g.setColour (cardColour);
    g.fillRoundedRectangle (statusCard, 10.0f);

    const auto dot = juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ statusCard.getX() + 30.0f, statusCard.getY() + 33.0f });
    g.setColour (look.colour);
    g.fillEllipse (dot);

    g.setFont (mkFont (26.0f, true, false, 0.06f));
    g.drawText (look.title, juce::Rectangle<float> (statusCard.getX() + 50.0f, statusCard.getY() + 14.0f, statusCard.getWidth() - 70.0f, 38.0f),
                juce::Justification::centredLeft);

    g.setColour (dimColour);
    g.setFont (mkFont (14.0f));
    g.drawText (look.sub, juce::Rectangle<float> (statusCard.getX() + 24.0f, statusCard.getY() + 56.0f, statusCard.getWidth() - 48.0f, 22.0f),
                juce::Justification::centredLeft);

    // loop position bar
    const auto bar = juce::Rectangle<float> (statusCard.getX() + 24.0f, statusCard.getBottom() - 28.0f, statusCard.getWidth() - 48.0f, 8.0f);
    g.setColour (juce::Colour (0xff343741));
    g.fillRoundedRectangle (bar, 4.0f);

    const auto state = e.getState();
    if (state == LooperEngine::Playing || state == LooperEngine::Overdubbing)
    {
        g.setColour (look.colour);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (8.0f, bar.getWidth() * e.getPosition())), 4.0f);
    }
}

//==============================================================================
void PocketLooperEditor::buildInstructions()
{
    const auto head = mkFont (14.0f, true, false, 0.08f);
    const auto body = mkFont (13.0f);
    const auto bold = mkFont (13.0f, true);

    const auto step = [&] (juce::AttributedString& s, const juce::String& n, const juce::String& key, const juce::String& rest)
    {
        s.append (n + "   ", bold, accent);
        if (key.isNotEmpty()) s.append (key, bold, textColour);
        s.append (rest + "\n", body, dimColour.brighter (0.35f));
    };

    const auto tip = [&] (juce::AttributedString& s, const juce::String& lead, const juce::String& rest)
    {
        s.append ("-   ", bold, accent);
        s.append (lead, bold, textColour);
        s.append (rest + "\n", body, dimColour.brighter (0.35f));
    };

    juce::AttributedString a;
    a.setLineSpacing (3.0f);
    a.setWordWrap (juce::AttributedString::byWord);
    a.append ("HOW TO USE\n", head, accent);
    step (a, "1", "Tap", "  -  start recording.");
    step (a, "2", "Tap again", "  -  recording ends, the loop plays on repeat.");
    step (a, "3", "Tap again", "  -  overdub: a new layer is recorded on top.");
    step (a, "4", "Tap again", "  -  back to playback. Repeat 3 and 4 for more layers.");
    step (a, "", "Hold 3 seconds", "  -  clears everything. The next tap starts a fresh loop.");

    juce::AttributedString b;
    b.setLineSpacing (3.0f);
    b.setWordWrap (juce::AttributedString::byWord);
    b.append ("CONNECT YOUR MIDI FOOTSWITCH  (FL STUDIO)\n", head, accent);
    step (b, "1", "", "Options > MIDI settings: enable your controller as an input.");
    step (b, "2", "", "Click the Multilink controllers button (or press Ctrl+J) so it lights up.");
    step (b, "3", "", "Click the footswitch on this pedal with the mouse.");
    step (b, "4", "", "Press your MIDI button / pedal. Done, the link is made.");
    b.append ("\n", body, textColour);
    tip (b, "Keys and pads:  ", "right-click the Multilink button > Link to controller, set Mode to Hold. CC buttons and sustain pedals work as they are.");
    tip (b, "Button only flips on/off?  ", "set FOOTSWITCH TYPE to Latch (use CLEAR LOOP instead of the 3 s hold).");
    tip (b, "Place:  ", "put this plugin last on the mixer track and untick \"Allow smart disable\" in the plugin wrapper settings.");
    tip (b, "Note:  ", "the loop lives in memory only and is not saved with the project. Max length 2 minutes.");

    const float x = statusCard.getX();
    const float w = statusCard.getWidth();
    const float top = 214.0f;

    howTo.createLayout (a, w);
    howToArea = { x, top, w, howTo.getHeight() };

    connect.createLayout (b, w);
    connectArea = { x, howToArea.getBottom() + 26.0f, w, connect.getHeight() };
}
