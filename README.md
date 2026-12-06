# Chord View

[![Build](https://github.com/utku-helvaci/open_chord_analyser/actions/workflows/build.yml/badge.svg)](https://github.com/utku-helvaci/open_chord_analyser/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/utku-helvaci/open_chord_analyser)](https://github.com/utku-helvaci/open_chord_analyser/releases/latest)

A MIDI-effect plugin that shows what you are playing: the notes light up on a keyboard, the chord is
named (with inversions, extensions and alterations), and a chord wheel places it in its key. It
also understands microtonal music: EDOs, Scala tunings, MTS-ESP and pitch bend / MPE.

MIDI goes in and comes out unchanged, so you can put it anywhere in a MIDI chain, typically right
before an instrument.

Formats: **VST3**, **LV2**, **CLAP** and a **Standalone** app (AU too on macOS), for Windows,
macOS and Linux.

## Download

Get the build for your system from the
[latest release](https://github.com/utku-helvaci/open_chord_analyser/releases/latest). Each archive
contains an `INSTALL.txt` that says where the files go.

On Arch-based systems you can build and install a package instead:

```sh
cd packaging/arch
makepkg -si
```

It installs the VST3, LV2 and CLAP plugins in `/usr/lib/{vst3,lv2,clap}` and the standalone app as
`chord-view`.

## What it shows

- **Chord name**: `Cmaj9/E`, `G7#9`, `Bb9sus4`, `Am/C`, `C6add9`, `Cm7b5`… with a long name
  ("major 9th, 1st inversion"), other readings of the same notes, and the chord-tone label of every
  note (R, 3, b7, #11…). Notes are spelled from the chord (C7 has Bb, D has F#), or always with
  sharps or flats. Optional jazz symbols (Δ7, ø7, °7, −7, +). Copy button for the clipboard.
- **Keyboard**: lit keys with chord-tone labels; the root and bass are marked. For microtonal
  pitches, a marker above the key shows how far off 12-TET the note is.
- **Chord wheel**: the circle of fifths with major, minor and diminished rings. The current chord
  lights up, and the key's seven diatonic chords are framed with their roman numerals. Right-click
  to set the key or change the wheel; for other tunings it becomes a pitch-class wheel.
- **Key and roman numerals**: the key is detected from what you play (or set by hand); chords
  get numerals like `ii7`, `V7/vi`, `bVI`, `viiø7`.
- **History** of the chords you played, **latch** (keep the last chord), **sustain pedal**
  support and a **MIDI channel** filter.
- **Just intonation**: the simplest harmonic-series reading of the chord, e.g. `4:5:6:7` or
  `1/6:1/5:1/4`, with its error in cents.
- **Audition**: click a chord on the wheel or a key on the keyboard to send notes to the MIDI
  output (switch this off in Settings if you don't want it).
- **Update notice**: when a newer release is out, an "Update to …" button in the header opens its
  download page (see [Update checks](#update-checks)).

## Microtonal support

Choose the same tuning as your synth (Settings → Tuning, or the header):

| Tuning | How keys map to pitches |
|---|---|
| 12-TET | Standard. |
| EDO | 5–99 equal divisions of the octave; one key per step, with a chosen key playing C4 (default 60). |
| Scala file | Load a `.scl` scale and optionally a `.kbm` keyboard mapping. The scale is stored in the session. |
| MTS-ESP | Follows an MTS-ESP master (e.g. MTS-ESP Mini or a tuning plugin), or MIDI Tuning Standard SysEx in the MIDI stream. |

Independently of the tuning, **Follow pitch bend** includes pitch bend in the analysis; **MPE**
treats channels 2–16 as per-note channels (48-semitone range unless set by RPN 0). Bend ranges
sent with RPN 0 and MPE configuration messages are picked up automatically.

If a loaded Scala or MTS-ESP tuning turns out to be an equal division, it is named as that EDO.
Anything else (just intonation, bent notes) is analysed as free tuning.

### Notation

Microtonal names follow the idea of Kite Giedraitis's *ups and downs* notation:

- **Notes**: `^` raises by one EDO step and `v` lowers by one, on top of normal letters, sharps
  and flats taken from the EDO's best fifth. In 31-EDO: C, ^C, C#, Db, vD, D… In free tunings, notes
  are named by the nearest 12-TET note plus the exact deviation, e.g. `E4 −14¢`.
- **Intervals**: `vM3` = downmajor 3rd, `^m3` = upminor 3rd, `~3` = *mid* (neutral) 3rd, halfway
  between minor and major.
- **Chord symbols**: a mark right after the root applies to the **3rd**: `Cv` = C downmajor
  (C vE G), `C^m` = C upminor, `C~` = C neutral triad.
  - If the **7th** has the same mark, the mark is written once: `Cv7` = C vE G vBb.
  - A different mark on the 7th follows a **comma**: `C,v7` = C E G vBb; `C^m,v7`.
  - Any other marked tone is listed in parentheses: `C7(^9)`, `C(v5)`.
- **Free tunings** (Scala, MTS-ESP, pitch bend): `^` / `v` mean raised / lowered by more than the
  *in-tune tolerance* (Settings, default 20¢). An interval within 12¢ of the halfway point between
  minor and major counts as mid (`~`).

Examples: the harmonic seventh chord 4:5:6:7 is `Cv7` in 41- and 53-EDO and `C,v7` in 31-EDO, in
just intonation, or as a 12-TET chord with the 7th bent down 31¢.

## Building

Linux needs CMake ≥ 3.22, a C++20 compiler, git, and the JUCE Linux dependencies:

```sh
# Arch / EndeavourOS
sudo pacman -S --needed base-devel cmake ninja git alsa-lib curl freetype2 fontconfig \
    libx11 libxcomposite libxcursor libxext libxinerama libxrandr libxrender libxi

# Debian / Ubuntu
sudo apt install build-essential cmake ninja-build git libasound2-dev libcurl4-openssl-dev \
    libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev \
    libxinerama-dev libxrandr-dev libxrender-dev libxi-dev
```

Then:

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build        # unit tests of the analysis code
```

The first configure downloads JUCE 9.0.6, clap-juce-extensions and the MTS-ESP client. The plugins
end up in `build/ChordView_artefacts/Release/` (`VST3/ChordView.vst3`, `LV2/ChordView.lv2`,
`CLAP/ChordView.clap`, `Standalone/ChordView`).

To install them for your user, configure with `-DCHORDVIEW_COPY_PLUGINS=ON` (copies to `~/.vst3`,
`~/.lv2` and `~/.clap` after each build) or copy the bundles there yourself. For a system-wide or
packaged install, use `cmake --install build --component chordview` (with `DESTDIR` /
`--prefix`); JUCE and CLAP add install rules of their own, so name the component.

| CMake option | Default | |
|---|---|---|
| `CHORDVIEW_BUILD_PLUGIN` | ON | Build the plugin (needs JUCE). OFF builds only the analysis library and tests. |
| `CHORDVIEW_BUILD_CLAP` | ON | Also build a CLAP. |
| `CHORDVIEW_MTS_ESP` | ON | MTS-ESP support. |
| `CHORDVIEW_UPDATE_CHECK` | ON | Let the plugin ask GitHub for newer releases. |
| `CHORDVIEW_GITHUB_REPO` | from `git remote` | `owner/name` of the repository whose releases are checked. |
| `CHORDVIEW_BUILD_TESTS` | ON | Unit tests. |
| `CHORDVIEW_COPY_PLUGINS` | OFF | Install into `~/.vst3`, `~/.lv2`, `~/.clap` after building. |
| `CHORDVIEW_BUILD_SNAPSHOT` | OFF | Headless screenshot tool (see below). |
| `CHORDVIEW_BUILD_HOST_TESTS` | OFF | Tools that load the built plugins like a DAW does. |

To build offline, point CMake at existing checkouts with `-DFETCHCONTENT_SOURCE_DIR_JUCE=…`,
`-DFETCHCONTENT_SOURCE_DIR_CLAP_JUCE_EXTENSIONS=…` and `-DFETCHCONTENT_SOURCE_DIR_MTS_ESP=…`.

## Using it in a DAW

Put Chord View in front of the instrument, so the notes pass through it on the way to the synth:

- **REAPER**: in the track's FX chain, add Chord View (VST3, CLAP or LV2) above the instrument.
- **Bitwig Studio**: use the CLAP version; it shows up as a note effect. Put it before the instrument.
- **Ardour**: add it (LV2 or VST3) to a MIDI track before the instrument plugin.
- **Standalone**: pick a MIDI input (and optionally a MIDI output) in Options → Audio/MIDI Settings.

For microtonal work, set the same tuning here as in your synth, or use MTS-ESP so both follow the
same master.

## Update checks

When its window opens, Chord View asks GitHub's API for this repository's latest release, at most
once a day and in the background. If that release is newer than the running version, an
"Update to …" button appears in the header and opens the release page. Nothing is downloaded or
installed automatically, and no information about you or your music is sent: it is one anonymous
request to `api.github.com`.

The result is shared by every Chord View on the computer (`~/.config/ChordView`,
`%APPDATA%\ChordView` or `~/Library/Application Support/ChordView`). Turn the check off under
Settings → Updates, by setting the environment variable `CHORDVIEW_NO_UPDATE_CHECK=1`, or at build
time with `-DCHORDVIEW_UPDATE_CHECK=OFF`.

## Releasing

1. Set the new version in `project(ChordView VERSION …)` in `CMakeLists.txt` and `pkgver` in
   `packaging/arch/PKGBUILD`, and commit.
2. Push a matching tag: `git tag v0.2.0 && git push origin v0.2.0`.

The [Build workflow](.github/workflows/build.yml) builds and tests every push on Linux, Windows
and macOS; for a `v*` tag it also publishes the release with the three archives. After that, update
the PKGBUILD checksums with `updpkgsums` (from `pacman-contrib`).

## Development

```
src/core/     analysis library, plain C++20 (no JUCE): chord naming, EDO notation, Scala,
              just intonation, key detection          -> tested by tests/CoreTests.cpp
src/plugin/   processor (MIDI handling), engine (what to show), tuning, editor, settings
src/ui/       chord display, chord wheel, keyboard, settings panel, look and feel
tools/        Snapshot.cpp         renders the editor to PNGs without a DAW
              HostTest.cpp         loads the built VST3/LV2 through JUCE's hosting code
              ClapSmokeTest.cpp    loads the built CLAP with a minimal CLAP host
              UpdateCheckTest.cpp  asks GitHub for the latest release, as the plugin does
packaging/    INSTALL.txt for the release archives, Linux desktop entry, Arch PKGBUILD
```

The audio thread only records MIDI state in lock-free atomics and passes the MIDI buffer through;
all analysis happens on the UI thread.

```sh
cmake -B build -DCHORDVIEW_BUILD_SNAPSHOT=ON -DCHORDVIEW_BUILD_HOST_TESTS=ON
cmake --build build
xvfb-run -a build/ChordViewSnapshot_artefacts/Release/ChordViewSnapshot snapshots/
A=build/ChordView_artefacts/Release
xvfb-run -a build/ChordViewHostTest_artefacts/Release/ChordViewHostTest "$A/VST3/ChordView.vst3" "$A/LV2/ChordView.lv2"
build/clap_smoke_test "$A/CLAP/ChordView.clap"
build/ChordViewUpdateCheckTest_artefacts/Release/ChordViewUpdateCheckTest
```

## Licence

Chord View is free software under the [GNU Affero General Public License](LICENSE), version 3 or
(at your option) any later version.

It is built with [JUCE](https://juce.com), used under its AGPLv3 licence. The other dependencies
are permissive: clap-juce-extensions, CLAP and clap-helpers (MIT), and the MTS-ESP client library
(BSD-style, by ODDSound).
