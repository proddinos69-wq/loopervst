#pragma once

// Pocket Looper - looper engine.
//
// Plain C++ (no JUCE) so the state machine can be unit-tested on its own.
// Everything except prepare() and the const getters is meant for the audio thread.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <vector>

namespace pocketlooper
{

class LooperEngine
{
public:
    enum State : int
    {
        Empty       = 0,   // nothing recorded yet
        Recording   = 1,   // recording the first layer (defines the loop length)
        Playing     = 2,   // looping
        Overdubbing = 3    // looping + recording a new layer on top
    };

    static constexpr double maxLoopSeconds     = 120.0;
    static constexpr double holdToClearSeconds = 3.0;
    static constexpr double fadeSeconds        = 0.004;   // click protection (loop seam, overdub punch in/out)
    static constexpr double minLoopSeconds     = 0.1;     // shorter than this = accidental double tap

    //==========================================================================
    // Message thread / prepareToPlay. Allocates. Keeps the loop if nothing changed.
    void prepare (double newSampleRate)
    {
        if (newSampleRate <= 0.0)
            return;

        const auto cap = (size_t) (maxLoopSeconds * newSampleRate);

        if (newSampleRate != sampleRate || capacity != cap)
        {
            sampleRate = newSampleRate;
            capacity   = cap;
            bufL.assign (cap, 0.0f);
            bufR.assign (cap, 0.0f);
            clear();
        }

        fadeLen   = std::max (16, (int) (fadeSeconds * sampleRate));
        ovStep    = 1.0f / (float) fadeLen;
        holdLimit = (long long) (holdToClearSeconds * sampleRate);
        publish();
    }

    //==========================================================================
    // Footswitch events (audio thread, applied at the start of a block).

    void footPress() noexcept
    {
        holding     = true;
        holdSamples = 0;
        clearFired  = false;

        switch (state)
        {
            case Empty:       recLen = 0; layers = 0; state = Recording; break;
            case Recording:   finishFirstLayer();                        break;
            case Playing:     ++layers; state = Overdubbing;             break;
            case Overdubbing: state = Playing;                           break;
        }

        publish();     // the GUI sees the change immediately, not one block later
    }

    void footRelease() noexcept
    {
        holding     = false;
        holdSamples = 0;
    }

    // Erase the loop. Cheap: the buffer is not wiped, because the first layer
    // overwrites it and playback never reads beyond the recorded length.
    void clear() noexcept
    {
        state   = Empty;
        loopLen = 0;
        recLen  = 0;
        pos     = 0;
        layers  = 0;
        ovGain  = 0.0f;
    }

    //==========================================================================
    // In-place: the live input always passes through, the loop is added on top.
    // `right` may be nullptr for mono. Level ramps linearly across the block.
    void process (float* left, float* right, int numSamples, float levelStart, float levelEnd) noexcept
    {
        if (capacity == 0 || numSamples <= 0)
            return;

        if (holding && ! clearFired)
        {
            holdSamples += numSamples;

            if (holdSamples >= holdLimit)
            {
                clear();
                clearFired = true;
            }
        }

        const float levelStep = (levelEnd - levelStart) / (float) numSamples;
        float level = levelStart;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = sanitise (left[i]);
            const float inR = right != nullptr ? sanitise (right[i]) : inL;

            float loopL = 0.0f, loopR = 0.0f;

            switch (state)
            {
                case Empty:
                    break;

                case Recording:
                    bufL[recLen] = inL;
                    bufR[recLen] = inR;

                    if (++recLen >= capacity)      // hit the maximum length: close the loop
                        finishFirstLayer();
                    break;

                case Playing:
                case Overdubbing:
                {
                    // ramp the overdub input in/out so punching in and out doesn't click
                    const float target = (state == Overdubbing) ? 1.0f : 0.0f;

                    if (ovGain < target)      ovGain = std::min (target, ovGain + ovStep);
                    else if (ovGain > target) ovGain = std::max (target, ovGain - ovStep);

                    const float lv = bufL[pos];
                    const float rv = bufR[pos];
                    loopL = lv;
                    loopR = rv;

                    if (ovGain > 0.0f)
                    {
                        bufL[pos] = softLimit (lv + inL * ovGain);
                        bufR[pos] = softLimit (rv + inR * ovGain);
                    }

                    if (++pos >= loopLen)
                        pos = 0;
                    break;
                }
            }

            level += levelStep;
            left[i] = inL + loopL * level;

            if (right != nullptr)
                right[i] = inR + loopR * level;
        }

        publish();
    }

    //==========================================================================
    // Read-only view for the GUI / host (any thread).
    State  getState()       const noexcept { return (State) uiState.load (std::memory_order_relaxed); }
    int    getLayers()      const noexcept { return uiLayers.load (std::memory_order_relaxed); }
    float  getLoopSeconds() const noexcept { return uiLoopSeconds.load (std::memory_order_relaxed); }
    float  getPosition()    const noexcept { return uiPosition.load (std::memory_order_relaxed); }   // 0..1
    float  getHoldProgress()const noexcept { return uiHold.load (std::memory_order_relaxed); }       // 0..1

    // Test hooks (audio thread / single-threaded tests only).
    size_t loopLength() const noexcept { return loopLen; }
    size_t maxLength()  const noexcept { return capacity; }

private:
    static float sanitise (float x) noexcept { return std::isfinite (x) ? x : 0.0f; }

    // Transparent below 0.9, smooth saturation above, never exceeds +-1.
    static float softLimit (float x) noexcept
    {
        constexpr float knee = 0.9f;
        const float a = std::fabs (x);

        if (a <= knee)
            return x;

        const float s = knee + (1.0f - knee) * std::tanh ((a - knee) / (1.0f - knee));
        return x < 0.0f ? -s : s;
    }

    void finishFirstLayer() noexcept
    {
        if (recLen < (size_t) (minLoopSeconds * sampleRate))
        {
            clear();                               // accidental double tap: forget it
            return;
        }

        loopLen = recLen;

        // short fades at both ends so the seam where the loop wraps doesn't click
        const size_t f = std::min ((size_t) fadeLen, loopLen / 2);

        for (size_t k = 0; k < f; ++k)
        {
            const float g = (float) (k + 1) / (float) (f + 1);
            bufL[k] *= g;                 bufR[k] *= g;
            bufL[loopLen - 1 - k] *= g;   bufR[loopLen - 1 - k] *= g;
        }

        pos    = 0;
        layers = 1;
        ovGain = 0.0f;
        state  = Playing;
    }

    void publish() noexcept
    {
        uiState.store ((int) state, std::memory_order_relaxed);
        uiLayers.store (layers, std::memory_order_relaxed);

        const size_t len = (state == Recording) ? recLen : loopLen;
        uiLoopSeconds.store (sampleRate > 0.0 ? (float) ((double) len / sampleRate) : 0.0f, std::memory_order_relaxed);

        uiPosition.store ((state >= Playing && loopLen > 0) ? (float) pos / (float) loopLen : 0.0f,
                          std::memory_order_relaxed);

        uiHold.store ((holding && ! clearFired && holdLimit > 0) ? std::min (1.0f, (float) holdSamples / (float) holdLimit) : 0.0f,
                      std::memory_order_relaxed);
    }

    // audio-thread state
    State  state   = Empty;
    size_t loopLen = 0, pos = 0, recLen = 0, capacity = 0;
    int    layers  = 0;
    float  ovGain  = 0.0f, ovStep = 0.01f;
    int    fadeLen = 192;
    bool   holding = false, clearFired = false;
    long long holdSamples = 0, holdLimit = 0;
    double sampleRate = 0.0;

    std::vector<float> bufL, bufR;

    // mirrored for the GUI
    std::atomic<int>   uiState { 0 }, uiLayers { 0 };
    std::atomic<float> uiLoopSeconds { 0.0f }, uiPosition { 0.0f }, uiHold { 0.0f };
};

} // namespace pocketlooper
