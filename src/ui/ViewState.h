#pragma once

#include "core/Analyzer.h"
#include "core/Key.h"
#include "plugin/ChordEngine.h"
#include "plugin/TuningProvider.h"

#include <juce_core/juce_core.h>

#include <string>
#include <vector>

namespace cv
{
enum class KeyboardMode
{
    piano,    // keys at the sounding pitch (with cent markers when microtonal)
    midiKeys, // the MIDI keys that are pressed, whatever they sound like
    edoStrip  // one key per EDO step
};

enum class WheelMode
{
    chordWheel,    // circle of fifths with major / minor / diminished rings (12-TET)
    pitchFifths,   // pitch-class wheel ordered by fifths
    pitchChromatic // pitch-class wheel in pitch order (works for any tuning)
};

/** Everything the UI components draw, rebuilt by the editor when the engine changes. */
struct ViewState
{
    Analysis analysis; // what is sounding (or latched) now; may be empty
    Analysis previous; // last non-empty analysis, shown dimmed after release
    bool onlyLatched = false;
    std::vector<SoundingNote> notes;

    bool hasKey = false;
    Key key;
    bool keyAutomatic = true;
    std::string roman;
    std::vector<std::string> history;

    AccidentalPref accidentals = AccidentalPref::automatic;
    bool glyphs = true;
    bool showJi = true;
    KeyboardMode keyboard = KeyboardMode::piano;
    int keyboardLow = 21, keyboardHigh = 108;
    WheelMode wheel = WheelMode::chordWheel;

    TuningMode tuningMode = TuningMode::twelveTet;
    int edo = 12;                 // effective EDO, 0 when the tuning isn't one
    double edoReference = 6000.0; // pitch of the EDO step named C4
    juce::String tuningText;
    bool audition = true;

    bool isTwelveTet() const noexcept { return edo == 12; }
};
} // namespace cv
