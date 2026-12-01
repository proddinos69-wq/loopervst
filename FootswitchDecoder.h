#pragma once

// Pocket Looper - turns the value of the automatable "Footswitch" parameter into
// press / release events for the engine.
//
// The parameter can be moved by the GUI (message thread), by FL Studio's controller link
// (audio thread or message thread, depending on the host) or by automation. So the
// producer side is just two atomic edge counters, and nothing is lost even when a short
// press goes up and down again inside a single audio block.

#include <atomic>

namespace pocketlooper
{

class FootswitchDecoder
{
public:
    // Anything at or above this counts as "pressed". Low on purpose: a note linked in
    // FL Studio sends its velocity, and a soft tap shouldn't be missed.
    static constexpr float downThreshold = 0.05f;

    // Any thread. Call with every value the parameter takes.
    void feed (float value) noexcept
    {
        const bool down = value >= downThreshold;
        const bool prev = lastDown.exchange (down);

        if (prev != down)
            (down ? downEdges : upEdges).fetch_add (1);
    }

    // Audio thread, once per block. `Engine` needs footPress() / footRelease().
    //
    //  momentary: button sends "on" while held, "off" on release -> press / release
    //  latch:     every change of value (0->1 or 1->0) is one tap  -> press + release
    template <typename Engine>
    void drain (Engine& engine, bool latchMode) noexcept
    {
        const int d = downEdges.load();
        const int u = upEdges.load();
        const int total = (d - seenDown) + (u - seenUp);
        seenDown = d;
        seenUp   = u;

        for (int k = 0; k < total; ++k)
        {
            blockDown = ! blockDown;       // edges strictly alternate; parity is tracked in every mode

            if (latchMode)
            {
                engine.footPress();
                engine.footRelease();
            }
            else if (blockDown)
            {
                engine.footPress();
            }
            else
            {
                engine.footRelease();
            }
        }
    }

private:
    std::atomic<bool> lastDown { false };
    std::atomic<int>  downEdges { 0 }, upEdges { 0 };

    // audio thread only
    int  seenDown = 0, seenUp = 0;
    bool blockDown = false;
};

} // namespace pocketlooper
