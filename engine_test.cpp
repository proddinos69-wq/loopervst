// Stand-alone tests for the looper engine and the footswitch decoder (no JUCE needed).
//
//   g++ -std=c++17 -O1 -g -Wall -Wextra tests/engine_test.cpp -o engine_test && ./engine_test

#include "../Source/LooperEngine.h"
#include "../Source/FootswitchDecoder.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace pocketlooper;

static int failures = 0;
static int checks   = 0;

#define CHECK(cond) do { ++checks; if (! (cond)) { std::printf ("  FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

static constexpr double SR = 48000.0;

// Run n samples of gen(i) through the engine in 256-sample blocks, return the left output.
template <typename Gen>
static std::vector<float> run (LooperEngine& e, int n, Gen gen, float level = 1.0f)
{
    std::vector<float> out;
    out.reserve ((size_t) n);
    std::vector<float> L (256), R (256);

    for (int done = 0; done < n;)
    {
        const int b = std::min (256, n - done);

        for (int i = 0; i < b; ++i)
            L[(size_t) i] = R[(size_t) i] = gen (done + i);

        e.process (L.data(), R.data(), b, level, level);
        out.insert (out.end(), L.begin(), L.begin() + b);
        done += b;
    }
    return out;
}

static auto silence = [] (int) { return 0.0f; };
static auto sine    = [] (int i) { return 0.5f * std::sin (2.0f * 3.14159265f * 440.0f * (float) i / (float) SR); };
static void tap (LooperEngine& e) { e.footPress(); e.footRelease(); }

static void test_passthrough()
{
    std::printf ("passthrough while empty\n");
    LooperEngine e; e.prepare (SR);
    auto out = run (e, 5000, sine);
    bool same = true;
    for (int i = 0; i < 5000; ++i) same = same && out[(size_t) i] == sine (i);
    CHECK (same);
    CHECK (e.getState() == LooperEngine::Empty);
}

static void test_record_and_loop()
{
    std::printf ("record -> loop\n");
    LooperEngine e; e.prepare (SR);

    tap (e);
    CHECK (e.getState() == LooperEngine::Recording);

    const int len = 24000;
    auto rec = run (e, len, sine);

    bool dry = true;                                         // live signal is audible while recording
    for (int i = 0; i < len; ++i) dry = dry && rec[(size_t) i] == sine (i);
    CHECK (dry);

    tap (e);                                                 // close the loop
    CHECK (e.getState() == LooperEngine::Playing);
    CHECK (e.loopLength() == (size_t) len);
    CHECK (e.getLayers() == 1);

    auto play = run (e, len * 3, silence);                   // guitarist stops, loop keeps going
    CHECK (e.getLayers() == 1);

    const int fade = 400;
    double worst = 0.0;
    for (int rep = 0; rep < 3; ++rep)
        for (int i = fade; i < len - fade; ++i)
            worst = std::max (worst, (double) std::fabs (play[(size_t) (rep * len + i)] - sine (i)));
    CHECK (worst < 1e-6);

    // the seam is faded: first/last samples are quieter than the source
    CHECK (std::fabs (play[1]) <= std::fabs (sine (1)) + 1e-6f);
    CHECK (std::fabs (play[(size_t) len - 1]) < 0.01f);
}

static void test_overdub_layers()
{
    std::printf ("overdub layers\n");
    LooperEngine e; e.prepare (SR);
    auto dc = [] (float v) { return [v] (int) { return v; }; };

    const int len = 48000;
    tap (e);  run (e, len, dc (0.2f));  tap (e);             // layer 1: DC 0.2
    run (e, 10, silence);

    // loop is at some position now; align overdub so it covers one whole loop
    run (e, len - 10, silence);
    tap (e);                                                 // -> overdub
    CHECK (e.getState() == LooperEngine::Overdubbing);
    run (e, len, dc (0.1f));
    tap (e);                                                 // -> back to playing
    run (e, 5, silence);
    CHECK (e.getState() == LooperEngine::Playing);
    CHECK (e.getLayers() == 2);

    auto play = run (e, len, silence);
    const int m = 1000;
    double lo = 9, hi = -9;
    for (int i = m; i < len - m; ++i) { lo = std::min (lo, (double) play[(size_t) i]); hi = std::max (hi, (double) play[(size_t) i]); }
    CHECK (lo > 0.299 && hi < 0.301);                        // 0.2 + 0.1

    // third layer that would clip: stays bounded
    tap (e);  run (e, len, dc (0.9f));  tap (e);
    auto loud = run (e, len, silence);
    double peak = 0;
    for (float s : loud) peak = std::max (peak, (double) std::fabs (s));
    CHECK (peak < 1.0 && peak > 0.9);
    CHECK (e.getLayers() == 3);
}

static void test_hold_to_clear()
{
    std::printf ("hold 3 s to clear\n");
    LooperEngine e; e.prepare (SR);

    tap (e);  run (e, 20000, sine);  tap (e);
    run (e, 1000, silence);
    CHECK (e.getState() == LooperEngine::Playing);

    // 2 s hold: not cleared, the press itself was a normal tap (-> overdub)
    e.footPress();
    run (e, (int) (2.0 * SR), silence);
    CHECK (e.getHoldProgress() > 0.6f && e.getHoldProgress() < 0.7f);
    CHECK (e.getState() == LooperEngine::Overdubbing);
    e.footRelease();
    CHECK (e.getState() == LooperEngine::Overdubbing);
    tap (e);                                                 // back to playing
    run (e, 100, silence);
    CHECK (e.getState() == LooperEngine::Playing);

    // 3 s hold: cleared while still held
    e.footPress();
    run (e, (int) (2.9 * SR), silence);
    CHECK (e.getState() != LooperEngine::Empty);
    run (e, (int) (0.2 * SR), silence);
    CHECK (e.getState() == LooperEngine::Empty);
    CHECK (e.getLayers() == 0);
    CHECK (e.getHoldProgress() == 0.0f);

    // and keeps being empty until released
    auto out = run (e, 2000, silence);
    bool quiet = true;
    for (float s : out) quiet = quiet && s == 0.0f;
    CHECK (quiet);
    e.footRelease();

    // fresh loop from empty
    tap (e);
    CHECK (e.getState() == LooperEngine::Recording);
    run (e, 12000, sine);
    tap (e);
    CHECK (e.getState() == LooperEngine::Playing);
    CHECK (e.loopLength() == 12000);                         // not the old length
}

static void test_edge_cases()
{
    std::printf ("edge cases\n");
    {   // accidental double tap
        LooperEngine e; e.prepare (SR);
        tap (e);  run (e, 100, sine);  tap (e);
        CHECK (e.getState() == LooperEngine::Empty);
    }
    {   // maximum length closes the loop by itself
        LooperEngine e; e.prepare (SR);
        tap (e);
        run (e, (int) e.maxLength() + 1000, sine);
        CHECK (e.getState() == LooperEngine::Playing);
        CHECK (e.loopLength() == e.maxLength());
    }
    {   // loop level
        LooperEngine e; e.prepare (SR);
        tap (e);  run (e, 20000, [] (int) { return 0.5f; });  tap (e);
        auto out = run (e, 20000, silence, 0.5f);
        CHECK (std::fabs (out[10000] - 0.25f) < 1e-5f);
    }
    {   // mono
        LooperEngine e; e.prepare (SR);
        std::vector<float> m (4800, 0.3f);
        tap (e);  e.process (m.data(), nullptr, 4800, 1.0f, 1.0f);
        tap (e);
        std::vector<float> z (4800, 0.0f);
        e.process (z.data(), nullptr, 4800, 1.0f, 1.0f);
        CHECK (std::fabs (z[2000] - 0.3f) < 1e-5f);
    }
    {   // NaN input can't poison the loop
        LooperEngine e; e.prepare (SR);
        tap (e);
        run (e, 10000, [] (int i) { return i == 5000 ? NAN : 0.1f; });
        tap (e);
        auto out = run (e, 10000, silence);
        bool finite = true;
        for (float s : out) finite = finite && std::isfinite (s);
        CHECK (finite);
    }
    {   // sample rate change drops the loop, same rate keeps it
        LooperEngine e; e.prepare (SR);
        tap (e);  run (e, 20000, sine);  tap (e);
        e.prepare (SR);
        CHECK (e.getState() == LooperEngine::Playing);
        e.prepare (44100.0);
        CHECK (e.getState() == LooperEngine::Empty);
    }
}

//==============================================================================
struct MockEngine
{
    std::string log;
    void footPress()   { log += 'P'; }
    void footRelease() { log += 'R'; }
};

static void test_decoder()
{
    std::printf ("footswitch decoder\n");

    {   // momentary
        FootswitchDecoder d; MockEngine m;
        d.feed (1.0f);                  d.drain (m, false);   CHECK (m.log == "P");
        d.feed (1.0f);                  d.drain (m, false);   CHECK (m.log == "P");     // no change, no event
        d.feed (0.0f);                  d.drain (m, false);   CHECK (m.log == "PR");
        d.feed (0.0f);                  d.drain (m, false);   CHECK (m.log == "PR");
    }
    {   // press AND release inside one block: nothing is lost
        FootswitchDecoder d; MockEngine m;
        d.feed (1.0f); d.feed (0.0f);   d.drain (m, false);   CHECK (m.log == "PR");
        d.feed (1.0f); d.feed (0.0f); d.feed (1.0f); d.feed (0.0f);
        d.drain (m, false);                                   CHECK (m.log == "PRPRPR");
    }
    {   // soft velocity counts, noise doesn't
        FootswitchDecoder d; MockEngine m;
        d.feed (0.04f);                 d.drain (m, false);   CHECK (m.log == "");
        d.feed (0.2f);                  d.drain (m, false);   CHECK (m.log == "P");
        d.feed (0.0f);                  d.drain (m, false);   CHECK (m.log == "PR");
    }
    {   // latch: every change is one tap
        FootswitchDecoder d; MockEngine m;
        d.feed (1.0f);                  d.drain (m, true);    CHECK (m.log == "PR");
        d.feed (0.0f);                  d.drain (m, true);    CHECK (m.log == "PRPR");
        d.feed (1.0f);                  d.drain (m, true);    CHECK (m.log == "PRPRPR");
    }
    {   // switching mode in the middle stays in sync with the physical state
        FootswitchDecoder d; MockEngine m;
        d.feed (1.0f);                  d.drain (m, true);    CHECK (m.log == "PR");
        d.feed (0.0f);                  d.drain (m, false);   CHECK (m.log == "PRR");   // 'off' edge -> release
        d.feed (1.0f);                  d.drain (m, false);   CHECK (m.log == "PRRP");
    }
    {   // decoder driving the real engine: tap = record, tap = loop
        FootswitchDecoder d; LooperEngine e; e.prepare (SR);
        d.feed (1.0f); d.feed (0.0f);   d.drain (e, false);
        CHECK (e.getState() == LooperEngine::Recording);
        run (e, 9600, sine);
        d.feed (1.0f); d.feed (0.0f);   d.drain (e, false);
        CHECK (e.getState() == LooperEngine::Playing);
    }
}

int main()
{
    test_passthrough();
    test_record_and_loop();
    test_overdub_layers();
    test_hold_to_clear();
    test_edge_cases();
    test_decoder();

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
