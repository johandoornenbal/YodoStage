# YodoStage

A soundstage monitor for REAPER. Add one native VST3 to the master track and open its editor. No inserts on individual tracks, sends or project edits are required. REAPER supplies the data, so other hosts and sandboxed or bridged instances without its API cannot show a stage.

![Stage view with simulated tracks](docs/stage.png)

## Install on an Apple Silicon Mac

Install Xcode Command Line Tools, Git and CMake 3.22 or later. Close REAPER and run from this directory.

```sh
bash scripts/build-sign-install-mac.sh
```

The installer fetches JUCE 8.0.12, builds and tests the arm64 VST3, signs and verifies a staged copy and installs it at `~/Library/Audio/Plug-Ins/VST3/YodoStage.vst3`. Reopen REAPER and rescan VST3 if necessary.

## Read the stage

- **Stage** opens in perspective. Toggle **Top view** for parallel pan lines.
- **Direct** shows folder children and active audio routes feeding the track named in the footer. A track with only its own media or instrument shows no incoming track feeds. **Expand folders** also shows upstream tracks through folders and unmuted audio sends. Each track appears once, including buses. This is a routing map. Sidechains can appear and the levels of sources and buses should never be added together.
- Stage and Top show stereo spread as a line through the track marker. Spectrum and Halo widen the track shape using the same measurement. When audio is unavailable the marker falls back to REAPER pan and width controls.
- YodoStage estimates spread from the relative energy and zero-lag correlation of the first two channels over 4096 samples. Identical channels stay centred. Unequal copies of the same signal shift the marker toward the stronger channel. Independent, balanced channels spread widely. Opposite polarity can also look wide and may cancel in mono.
- Spread is one estimate for the whole track. The local pan, stereo width or dual-pan settings constrain placement. PRE sees media before processing. For stereo created by effects, instruments or a submix, put a TAP instance last on that source. Downstream processing, individual send pans and gains are outside this estimate.
- The vertical scale maps the louder of the first two channel meters from -48 dB to 0 dB. Louder tracks appear larger and nearer. This is a visual approximation of depth. It cannot measure distance, acoustic width, or separate the master signal into stems.
- **Live** smooths the most recent 160 ms. **Avg 3 s**, **Avg 10 s** and **Avg 30 s** use rolling RMS of sampled peak readings and arithmetic mean pan and width. These are meter samples, not LUFS readings.
- **Freeze** holds the display and pauses playback in the REAPER project hosting YodoStage. Click again to resume from that position. Playback resumes only if this instance paused it and the project is still paused. A stopped, already paused or recording project keeps its transport state. Closing the editor leaves playback paused. If the transport API is unavailable, Freeze still holds the display. **Trails** draws two seconds of recent motion. **Hide inactive** hides tracks below -60 dB after 1.5 seconds once the displayed average is also quiet.
- **Full screen** uses the display containing the editor. Click **Exit full** or the original editor to return. Escape also works if the window has keyboard focus.

The editor polls REAPER at 25 Hz while open. Closing resets view preferences and history. Audio callbacks leave float and double buffers untouched.

## Spectrum

![Simulated mix with synthetic harmonics](docs/spectrum.png)

Drag across **Stage** or **Spectrum** to rotate and tilt the camera. Double-click the plot to restore its default angle. **Top view** stays fixed. In Spectrum, **Front** flattens the plot for precise pan and frequency readings and **3D** restores perspective. Louder tracks sit closer to the front.

**Halo 10s** is on by default in Spectrum. The coloured glow remembers each band’s widest recent shape and shrinks over ten seconds. The bright outline still follows the selected averaging window. After silence the glow fades at the last active position. Freeze pauses its clock, and Hide inactive lets the halo finish fading. Toggle Halo off to see just the current spectrum.

Each active spectrum has a colour and a name pointing to its strongest displayed band. Tracks without a REAPER colour receive a stable colour based on track ID. Hover over the shape, label or list entry to highlight the track. In crowded areas names that cannot fit remain in the scrollable list. Use **Freeze** to inspect a moment while rotating.

Click **Spectrum** during playback. Pan runs left to right and the vertical axis runs from 20 Hz to 20 kHz. A louder track spreads farther around its pan position, especially in bands where it has more energy. Width gets an additional 55% boost at centre, tapering smoothly toward the sides. Loud signals gain up to another 35% across the pan range. Measured stereo spread adds to this level-based width. The combined shape is a visual approximation. Hover over the scrollable track list to isolate a shape visually. Freeze, averaging, folder expansion and activity filtering still work. Top view and trails apply to the stage only.

- **PRE** reads the track's recorded media before FX at the REAPER play position. A single monitor instance can show these tracks. The track meter controls overall width, so the shape will miss spectral changes from processing, live inputs and virtual instruments.
- **TAP** reads the first two channels at another YodoStage insert on that track. For a synth, return, processed track or submix, place one extra instance last in its normal FX chain. Its editor can stay closed. Use one source instance per track and run all instances natively in the same process. This takes precedence over PRE.
- **-** means no spectrum source is available. Silent or very quiet signals leave gaps. Audio accessors can add UI and disk load on large sessions.

The display uses a 4096-sample Hann window and 80 logarithmic bands of stereo power. The spectrum shape is normalised and scaled by the local meter level. PRE uses a 48 kHz read and TAP uses the source sample rate. Sources may differ in timing due to buffering and anticipative processing. Overlap indicates shared frequencies and pan positions. It does not establish perceptual masking. Expanded views may include both a bus and its own sources.

## Development

CMake accepts `-DJUCE_PATH=/path/to/JUCE` for an existing checkout. Build all targets and run `ctest --test-dir build --output-on-failure` for a build in `build`. Checks exercise a simulated host, routing cycles, dual pan, rolling windows, freeze and resume, editor rendering and bitwise audio transparency.

For a live check, put two panned tracks in a folder and route a third track exclusively to that folder with an audio send. On the master expect one direct feed and four expanded tracks. On the folder expect three direct feeds. Automate pan, freeze during playback, check trails and switch project tabs. Check full screen and return on a second monitor.

[REAPER VST3 interface](https://github.com/justinfrankel/reaper-sdk/blob/main/sdk/reaper_vst3_interfaces.h) · [REAPER API](https://www.reaper.fm/sdk/reascript/reascripthelp.html) · [JUCE licensing](https://juce.com/legal/juce-8-licence/)
