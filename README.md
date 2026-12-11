# Microtonal Retuner

A MIDI plugin (VST3 / CLAP / AU) that retunes notes from a step sequencer, piano roll or keyboard before they reach a synth.

- **12 sliders**, one per scale step, each shifts that note by **±100 cents** (0.01-cent resolution).
- **Root** selector: transposes the whole scale (e.g. play Hijaz on D, G or A).
- **33 factory presets** (plus a 12-TET reset) in groups:
  - **Makam / Maqam**: Arabic (24-TET): Rast, Bayati, Saba, Sikah, Huzam, Suznak. Turkish (Arel-Ezgi-Uzdilek, 53 commas): Rast, Uşşak, Hüseyni, Hicaz, Karcığar, Kürdi, Nihavend.
  - **Historic tunings**: Pythagorean, 1/4- and 1/6-comma meantone, Werckmeister III, Kirnberger III, Vallotti, Young II, 5-limit just intonation.
  - **Gamelan**: Slendro (equal and Javanese approx.), Pelog (Javanese approx. and 9-EDO model), Balinese Selisir.
  - **World traditions**: Persian Shur, Homayun, Chahargah (Vaziri), Thai 7-tone equal, Chinese Pythagorean pentatonic, Raga Bhairav (just), Blues (7-limit).

Presets set only the 12 sliders, so the Root you chose stays as it is. Each preset's description names its traditional root.
Gamelan values are representative: real gamelans are tuned individually.

## How it works

MIDI can't express "E 50 cents flat" in a note number, so the plugin:

1. Moves each note to the nearest MIDI note of its retuned pitch (so the bend is never more than ±50 cents).
2. Sends the remainder as **pitch bend**.
3. **MPE mode** (default): sends each note on its own MIDI channel (2–16) so that each note gets its own bend. Chords stay in tune. At start and whenever playback starts, it sends the MPE configuration message and the pitch-bend range (RPN 0), so MPE synths set themselves up.
4. **Single channel mode**: everything goes to channel 1. This only works for monophonic lines, but it works with any synth.

**Bend range must match the synth.** The default is 48 semitones (MPE standard, about 1.2-cent precision). If your synth uses ±2 semitones, set the range to 2 (0.02-cent precision).

Synths that work in MPE mode include Surge XT, Vital, Serum 2, Pigments, Equator 2, Kontakt (MPE instruments) and Phase Plant. Turn on the synth's MPE mode.

## FL Studio setup

1. Load **Microtonal Retuner** into the Channel Rack (it appears as an instrument). Program your pattern in the step sequencer / piano roll on this channel.
2. Open the plugin's wrapper settings (gear icon) → *MIDI* → set **Output port** to e.g. `1`.
3. Load your synth on another channel, turn on its MPE mode, and in its wrapper set **Input port** to the same number (`1`).
4. Choose a preset and a root. Press **Send setup now** if the synth was loaded after playback started.

In other DAWs, put the plugin on a MIDI/instrument track and route its MIDI output to the synth's track (Ableton: "MIDI From → Microtonal Retuner"; Reaper: MIDI send; Bitwig: Note FX / Note Receiver).

## Download

- **Every push:** open the [Actions tab](../../actions), pick the latest green run and download `MicrotonalRetuner-Windows` / `-macOS` / `-Linux` (you must be signed in to GitHub).
- **Tagged versions** (`v*`): zips are attached to the [Releases](../../releases) page.

Install:
- Windows: copy `Microtonal Retuner.vst3` to `C:\Program Files\Common Files\VST3\` (CLAP: `C:\Program Files\Common Files\CLAP\`).
- macOS: copy it to `~/Library/Audio/Plug-Ins/VST3/` (AU: `.../Components/`, CLAP: `.../CLAP/`). The build is unsigned, so run `xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Microtonal Retuner.vst3"` once.
- Linux: `~/.vst3/` (CLAP: `~/.clap/`).

## Building

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
```

JUCE 8 and clap-juce-extensions are downloaded by CMake. On Linux, install the JUCE dependencies first (see `.github/workflows/build.yml`).

Tests only (no JUCE, builds in seconds): `cmake -S . -B build -DMTR_BUILD_PLUGIN=OFF && cmake --build build && ctest --test-dir build`.

CI builds on Windows, macOS (universal) and Linux, runs the unit tests (tuning tables checked against published cent values, channel allocation, note stealing, retuning held notes) and validates the VST3 with [pluginval](https://github.com/Tracktion/pluginval) at strictness 5.

## Layout

| Path | Contents |
|------|----------|
| `src/core/Tuning.*` | preset tables, tuning maths (no JUCE) |
| `src/core/RetuneEngine.*` | note → channel/bend allocation (no JUCE) |
| `src/plugin/` | JUCE processor and UI |
| `tests/` | unit tests |

## License

AGPL-3.0 (required by JUCE's open-source license).
