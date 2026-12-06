Chord View @VERSION@: a MIDI effect plugin that shows the notes and chords you play, in 12-TET, EDOs and free microtonal tunings (Scala, MTS-ESP, pitch bend and MPE). MIDI passes through unchanged.

### Downloads

| System | File | Formats |
|---|---|---|
| Windows (x64) | `ChordView-@VERSION@-windows-x64.zip` | VST3, CLAP, LV2, standalone |
| macOS 12+ (Apple Silicon and Intel) | `ChordView-@VERSION@-macos-universal.zip` | VST3, AU, CLAP, LV2, standalone |
| Linux (x86_64) | `ChordView-@VERSION@-linux-x86_64.tar.gz` | VST3, LV2, CLAP, standalone |

Each archive contains an `INSTALL.txt` that says where the files go. On Arch-based systems you can build a package with [`packaging/arch/PKGBUILD`](https://github.com/utku-helvaci/open_chord_analyser/blob/master/packaging/arch/PKGBUILD).

The Windows and macOS builds are not code-signed. On macOS, clear the download quarantine after copying, for example:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/ChordView.vst3
```

Chord View asks this page for new releases at most once a day while its window is open (Settings > Updates turns this off).

Licensed under the GNU AGPL, version 3 or later.
