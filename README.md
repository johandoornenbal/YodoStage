# YodoStage

A read-only soundstage monitor for REAPER. Add one native VST3 to the master track and open its editor. No inserts on individual tracks, sends or project edits are required. REAPER supplies the data, so other hosts and sandboxed or bridged instances without its API cannot show a stage.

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
- Horizontal position follows the track pan control, or the midpoint of dual pan. Extra ellipse width reflects stereo pan width or dual pan separation. Balance mode has no width reading. Pan and level are local to the track, before any changes downstream.
- The vertical scale maps the louder of the first two channel meters from -48 dB to 0 dB. Louder tracks appear larger and nearer. This is a visual approximation of depth. It cannot measure distance, acoustic width, or separate the master signal into stems.
- **Live** smooths the most recent 160 ms. **Avg 3 s**, **Avg 10 s** and **Avg 30 s** use rolling RMS of sampled peak readings and arithmetic mean pan and width. These are meter samples, not LUFS readings.
- **Freeze** pauses collection. **Trails** draws two seconds of recent motion. **Hide inactive** hides tracks below -60 dB after 1.5 seconds once the displayed average is also quiet.
- **Full screen** uses the display containing the editor. Click **Exit full** or the original editor to return. Escape also works if the window has keyboard focus.

The editor polls REAPER at 25 Hz while open. Closing resets view preferences and history. Audio callbacks leave float and double buffers untouched. This version has no per-track spectral data or frequency view.

## Development

CMake accepts `-DJUCE_PATH=/path/to/JUCE` for an existing checkout. Build all targets and run `ctest --test-dir build --output-on-failure` for a build in `build`. Checks exercise a simulated host, routing cycles, dual pan, rolling windows, freeze and resume, editor rendering and bitwise audio transparency.

For a live check, put two panned tracks in a folder and route a third track exclusively to that folder with an audio send. On the master expect one direct feed and four expanded tracks. On the folder expect three direct feeds. Automate pan, freeze during playback, check trails and switch project tabs. Check full screen and return on a second monitor.

[REAPER VST3 interface](https://github.com/justinfrankel/reaper-sdk/blob/main/sdk/reaper_vst3_interfaces.h) · [REAPER API](https://www.reaper.fm/sdk/reascript/reascripthelp.html) · [JUCE licensing](https://juce.com/legal/juce-8-licence/)
