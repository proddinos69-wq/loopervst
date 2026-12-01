# Pocket Looper

A simple looper pedal as a **VST3 effect** for FL Studio, inspired by cheap one-button mini looper pedals.
Put it on a mixer track, link one MIDI button / footswitch to it, and loop your guitar.

| You do | It does |
|---|---|
| **Tap** | starts recording |
| **Tap again** | recording ends, the loop plays on repeat |
| **Tap again** | overdub: a new layer is recorded on top |
| **Tap again** | back to playback (repeat for more layers) |
| **Hold 3 seconds** | clears everything, the next tap starts a fresh loop |

Your live guitar always passes straight through (no added latency); the loop is added on top.
The knob is the loop volume. The LED shows the state: dim = empty, red blinking = recording,
green = looping, amber = overdubbing, yellow flashing = about to clear.
The same instructions are shown inside the plugin window.

---

## 1. Get the plugin file

You need a `Pocket Looper.vst3` to put in FL Studio. Pick one:

### A) Let GitHub build it for you (nothing to install)

1. Create a free GitHub account and a new **private** repository.
2. Upload the contents of this folder (keep the hidden `.github` folder, it contains the build recipe).
3. Open the repository's **Actions** tab. The "Build VST3" job starts by itself (about 5-10 min).
4. When it's green, open it and download the artifact **PocketLooper-VST3-Windows**. Unzip it: inside is `Pocket Looper.vst3`.

### B) Build it on your own PC (Windows)

1. Install **Visual Studio 2022 Community** (free) with the workload *Desktop development with C++*
   (it includes CMake), and install **Git**.
2. Double-click **`build_windows.bat`**. The first run downloads JUCE (~100 MB), so you need internet once.
3. At the end it offers to copy the plugin into your VST3 folder (needs Administrator, or copy it by hand as below).

Command line instead: `cmake -B build -A x64` then `cmake --build build --config Release --target PocketLooper_VST3`.
The result is in `build/PocketLooper_artefacts/Release/VST3/`. macOS works the same way (`cmake -B build -G Xcode`).

## 2. Install in FL Studio

1. Copy the whole **`Pocket Looper.vst3`** folder to `C:\Program Files\Common Files\VST3\`.
2. FL Studio: **Options > Manage plugins > Find installed plugins**.
3. On the mixer track your guitar is on, click an effect slot and pick **Pocket Looper**.

**Put it last on the track.** It records whatever reaches it, so if your amp sim comes before it,
the loop contains the amp sound.

**Untick "Allow smart disable"** in the plugin's wrapper settings (the gear/settings area of the plugin window).
Otherwise FL may switch the plugin off when no sound comes in, and the loop would stop while you aren't playing.

## 3. Link your footswitch

The plugin has an automatable parameter called **Footswitch**. Linking your MIDI button to it is done with FL's normal controller linking:

1. **Options > MIDI settings**: enable your controller in the *Input* list.
2. Click the **Multilink controllers** button in FL's toolbar (or press **Ctrl+J**) so it lights up.
3. **Click the footswitch on the plugin's pedal with the mouse.**
4. **Press your MIDI button / footswitch / pad.** Done.

Notes:

- **Sustain-pedal style switches and CC buttons** (send a value while pressed, 0 when released) work as they are. This is the best case: tap, and also the 3 s hold.
- **Keys and pads** (notes): right-click the Multilink button > **Link to controller** and set **Mode** to **Hold**, so the note's release counts as releasing the pedal.
- **A button that only flips on/off with every press** (a latching switch, or FL's *Latch* mode): set **FOOTSWITCH TYPE** to **Latch** in the plugin. Every change then counts as one tap. A 3 s hold can't be detected in this mode, so use the on-screen **CLEAR LOOP** button.
- If step 3 doesn't register in your FL version, FL's manual describes another route: Browser > Current project > your effect, then right-click the *Footswitch* parameter > **Link to controller**.
- You can always use the pedal on screen with the mouse (click = tap, hold 3 s = clear).

## 4. Good to know

- Maximum loop length is **2 minutes** (it closes the loop by itself at that point).
- The loop lives in memory and is **not saved** with the project. The knob and footswitch type are.
- Overdub layers are summed, with a soft limiter so stacking many layers can't clip.
- A short fade at the loop seam and when punching in/out of overdub prevents clicks.
- Changing FL's sample rate clears the loop (it can't be resampled). A buffer-size change doesn't.
- Footswitch taps are applied at the start of the next audio block, so use a low buffer size (ASIO) for tight timing. The plugin itself adds zero latency.

## Files

```
CMakeLists.txt            build recipe (JUCE 8.0.6 is downloaded automatically)
build_windows.bat         one-click Windows build
.github/workflows/        GitHub Actions recipe (option A)
Source/LooperEngine.h     the looper: states, recording, overdub, hold-to-clear (no JUCE inside)
Source/FootswitchDecoder.h  turns the Footswitch parameter into tap / hold events
Source/PluginProcessor.*  parameters, audio callback
Source/PluginEditor.*     the pedal window + instructions
tests/engine_test.cpp     unit tests for the engine:  g++ -std=c++17 tests/engine_test.cpp -o t && ./t
```

JUCE is dual-licensed (AGPLv3 or JUCE's own licence terms). Fine for building a plugin for yourself;
check their terms if you ever want to distribute it.
