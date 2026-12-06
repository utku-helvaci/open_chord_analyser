#pragma once

#include "ChordNamer.h"
#include "JustIntonation.h"
#include "Theory.h"

#include <string>
#include <vector>

/** Turns a set of sounding pitches into a chord name, note names, chord-tone labels and a
    just-intonation reading. Works for 12-TET, any EDO and arbitrary (free) tunings. */
namespace cv
{
struct NoteInput
{
    double cents = 0.0; // absolute pitch in MIDI-cents: 6000 = C4 (261.63 Hz), 6900 = A4 (440 Hz)
    int midiNote = 60;
    int channel = 1;
    int velocity = 100;
};

enum class TuningKind
{
    twelveTet,
    edo,
    free
};

struct AnalysisOptions
{
    TuningKind tuning = TuningKind::twelveTet;
    int edo = 12;                      // divisions, for TuningKind::edo
    double edoReferenceCents = 6000.0; // pitch of the EDO step that is named C4
    AccidentalPref accidentals = AccidentalPref::automatic;
    bool jazz = false;
    double tolerance = 20.0;   // free tuning: deviations up to this many cents count as in tune
    double jiTolerance = 20.0; // just-intonation matching tolerance
};

struct AnalyzedNote
{
    NoteInput input;
    std::string name;       // "E4", "vE4" (EDO), "E4 −14¢" (free tuning)
    std::string label;      // chord-tone label: "R", "3", "b7", "v7"
    double deviation = 0.0; // free tuning: cents away from 12-TET
    int pitchClass = 0;     // index into Analysis::pitchClassCents
    bool isRoot = false;
    bool isBass = false;
};

struct Candidate
{
    std::string symbol;
    std::string longName;
    double score = 0.0;
};

struct Analysis
{
    enum class Kind
    {
        empty,
        note,
        interval,
        chord,
        cluster
    };

    Kind kind = Kind::empty;
    TuningKind tuning = TuningKind::twelveTet; // what was actually used (bent notes fall back to free)
    int edo = 12;

    std::string symbol;   // "Cmaj7/E", "C,v7", "C5", "C–E"
    std::string longName; // "major 7th, 1st inversion"
    std::vector<Candidate> alternatives;
    std::vector<AnalyzedNote> notes;           // low to high
    std::vector<double> pitchClassCents;       // distinct pitch classes, cents above C (0..1200)
    std::vector<std::string> pitchClassLabels; // chord-tone label per pitch class
    std::string degrees;       // "R 3 5 b7"
    std::string intervalNames; // EDO: "P1 vM3 P5 vm7"
    std::string sizes;         // "0 4 7 10 semitones", "0 13 24 33 steps of 41", "0 386 702 969¢"
    JiResult ji;

    int rootPitchClass = -1;  // index into pitchClassCents
    int root12 = -1;          // nearest 12-TET pitch class of the root (chord wheel, roman numerals)
    Family family = Family::none;
    int seventhKey = -1;
    bool hasSixth = false;
    std::vector<int> pitchClasses12; // nearest 12-TET pitch classes present
};

Analysis analyze (std::vector<NoteInput> notes, const AnalysisOptions&);

/** "C#4" style name for a MIDI note in 12-TET. */
std::string noteName12 (int midiNote, AccidentalPref);

/** Default 12-TET spelling of a pitch class (C# Eb F# Ab Bb unless a preference is given). */
Spelling defaultSpelling (int pitchClass, AccidentalPref);
} // namespace cv
