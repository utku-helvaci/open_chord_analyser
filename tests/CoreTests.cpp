// Unit tests for the analysis core (no JUCE). Run: ctest, or the chordview_core_tests binary.

#include "core/Analyzer.h"
#include "core/Edo.h"
#include "core/JustIntonation.h"
#include "core/Key.h"
#include "core/Scala.h"
#include "core/Version.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
int failures = 0;
int checks = 0;

void expectEq (const std::string& actual, const std::string& expected, const std::string& what, int line)
{
    ++checks;

    if (actual != expected)
    {
        ++failures;
        std::printf ("FAIL (line %d) %s\n    expected: %s\n    actual:   %s\n", line, what.c_str(), expected.c_str(), actual.c_str());
    }
}

void expectTrue (bool condition, const std::string& what, int line)
{
    ++checks;

    if (! condition)
    {
        ++failures;
        std::printf ("FAIL (line %d) %s\n", line, what.c_str());
    }
}

#define EXPECT_EQ(actual, expected) expectEq ((actual), (expected), #actual, __LINE__)
#define EXPECT_TRUE(condition) expectTrue ((condition), #condition, __LINE__)

std::vector<cv::NoteInput> midi (std::initializer_list<int> notes)
{
    std::vector<cv::NoteInput> out;

    for (const int n : notes)
        out.push_back ({ 100.0 * n, n, 1, 100 });

    return out;
}

std::vector<cv::NoteInput> cents (std::initializer_list<double> pitches)
{
    std::vector<cv::NoteInput> out;

    for (const double c : pitches)
        out.push_back ({ c, (int) std::lround (c / 100.0), 1, 100 });

    return out;
}

/** Notes of an EDO, given as steps above C4 (MIDI-cents 6000). */
std::vector<cv::NoteInput> edoSteps (int n, std::initializer_list<int> steps)
{
    std::vector<cv::NoteInput> out;

    for (const int s : steps)
        out.push_back ({ 6000.0 + s * 1200.0 / n, 60 + s, 1, 100 });

    return out;
}

std::string chord (std::initializer_list<int> notes, cv::AccidentalPref pref = cv::AccidentalPref::automatic, bool jazz = false)
{
    cv::AnalysisOptions options;
    options.accidentals = pref;
    options.jazz = jazz;
    return cv::analyze (midi (notes), options).symbol;
}

cv::Analysis edoChord (int n, std::initializer_list<int> steps)
{
    cv::AnalysisOptions options;
    options.tuning = cv::TuningKind::edo;
    options.edo = n;
    return cv::analyze (edoSteps (n, steps), options);
}

std::string names (const cv::Analysis& a)
{
    std::string out;

    for (const auto& n : a.notes)
        out += (out.empty() ? "" : " ") + n.name;

    return out;
}

const std::string minus = cv::minusSign;
const std::string cent = cv::centSign;

//==============================================================================
void testTriadsAndSevenths()
{
    EXPECT_EQ (chord ({ 60, 64, 67 }), "C");
    EXPECT_EQ (chord ({ 64, 67, 72 }), "C/E");
    EXPECT_EQ (chord ({ 67, 72, 76 }), "C/G");
    EXPECT_EQ (chord ({ 60, 63, 67 }), "Cm");
    EXPECT_EQ (chord ({ 60, 63, 66 }), "Cdim");
    EXPECT_EQ (chord ({ 60, 64, 68 }), "Caug");
    EXPECT_EQ (chord ({ 64, 68, 72 }), "Eaug");
    EXPECT_EQ (chord ({ 60, 65, 67 }), "Csus4");
    EXPECT_EQ (chord ({ 60, 62, 67 }), "Csus2");
    EXPECT_EQ (chord ({ 67, 72, 74 }), "Gsus4");

    EXPECT_EQ (chord ({ 60, 64, 67, 70 }), "C7");
    EXPECT_EQ (chord ({ 60, 64, 67, 71 }), "Cmaj7");
    EXPECT_EQ (chord ({ 60, 63, 67, 70 }), "Cm7");
    EXPECT_EQ (chord ({ 60, 63, 67, 71 }), "CmMaj7");
    EXPECT_EQ (chord ({ 60, 63, 66, 70 }), "Cm7b5");
    EXPECT_EQ (chord ({ 59, 62, 65, 69 }), "Bm7b5");
    EXPECT_EQ (chord ({ 60, 63, 66, 69 }), "Cdim7");
    EXPECT_EQ (chord ({ 60, 64, 68, 70 }), "C7#5");
    EXPECT_EQ (chord ({ 60, 65, 67, 70 }), "C7sus4");
    EXPECT_EQ (chord ({ 60, 64, 70 }), "C7");
    EXPECT_EQ (chord ({ 62, 65, 69, 72 }), "Dm7");
    EXPECT_EQ (chord ({ 57, 60, 64, 67 }), "Am7");
}

void testSixthsAndInversions()
{
    EXPECT_EQ (chord ({ 60, 64, 67, 69 }), "C6");
    EXPECT_EQ (chord ({ 65, 69, 72, 74 }), "F6");
    EXPECT_EQ (chord ({ 62, 65, 69, 71 }), "Dm6");
    EXPECT_EQ (chord ({ 60, 63, 67, 69 }), "Cm6");
    EXPECT_EQ (chord ({ 60, 65, 69, 76 }), "Fmaj7/C");
    EXPECT_EQ (chord ({ 64, 67, 71, 72 }), "Cmaj7/E");
    EXPECT_EQ (chord ({ 66, 69, 74 }), "D/F#");
    EXPECT_EQ (chord ({ 60, 63, 68 }), "Ab/C");
    EXPECT_EQ (chord ({ 48, 57, 64 }), "Am/C"); // not C6 without a 5th
    EXPECT_EQ (chord ({ 58, 62, 67 }), "Gm/Bb");
    EXPECT_EQ (chord ({ 52, 56, 62, 67 }), "E7#9");
    EXPECT_EQ (chord ({ 43, 65, 69, 72 }), "G9sus4"); // F/G
    EXPECT_EQ (chord ({ 48, 63, 67, 70 }), "Cm7");
    EXPECT_EQ (chord ({ 52, 60, 67, 71, 74 }), "Cmaj9/E"); // not Em7b13

    cv::AnalysisOptions options;
    EXPECT_EQ (cv::analyze (midi ({ 64, 67, 72 }), options).longName, "major triad, 1st inversion");
    EXPECT_EQ (cv::analyze (midi ({ 67, 72, 76 }), options).longName, "major triad, 2nd inversion");
    EXPECT_EQ (cv::analyze (midi ({ 58, 60, 64, 67 }), options).longName, "dominant 7th, 3rd inversion");
    EXPECT_EQ (cv::analyze (midi ({ 58, 62, 64, 67 }), options).symbol, "Em7b5/Bb");
}

void testExtensions()
{
    EXPECT_EQ (chord ({ 60, 64, 67, 74 }), "Cadd9");
    EXPECT_EQ (chord ({ 60, 63, 67, 74 }), "Cmadd9");
    EXPECT_EQ (chord ({ 60, 64, 67, 70, 74 }), "C9");
    EXPECT_EQ (chord ({ 60, 64, 67, 71, 74 }), "Cmaj9");
    EXPECT_EQ (chord ({ 57, 60, 64, 67, 71 }), "Am9");
    EXPECT_EQ (chord ({ 62, 66, 69, 72, 76 }), "D9");
    EXPECT_EQ (chord ({ 60, 64, 67, 70, 74, 81 }), "C13");
    EXPECT_EQ (chord ({ 60, 63, 67, 70, 74, 77 }), "Cm11");
    EXPECT_EQ (chord ({ 60, 64, 67, 70, 73 }), "C7b9");
    EXPECT_EQ (chord ({ 60, 64, 67, 70, 75 }), "C7#9");
    EXPECT_EQ (chord ({ 67, 71, 74, 77, 80 }), "G7b9");
    EXPECT_EQ (chord ({ 64, 68, 71, 74, 79 }), "E7#9");
    EXPECT_EQ (chord ({ 60, 64, 67, 71, 78 }), "Cmaj7#11");
    EXPECT_EQ (chord ({ 60, 64, 67, 69, 74 }), "C6add9");
    EXPECT_EQ (chord ({ 60, 64, 67, 69, 74 }, cv::AccidentalPref::automatic, true), "C6/9");
    EXPECT_EQ (chord ({ 60, 65, 67, 70, 74 }), "C9sus4");

    // The two chords from the midiChordAnalyzer screenshots
    EXPECT_EQ (chord ({ 63, 67, 70, 74, 80 }, cv::AccidentalPref::sharps), "D#maj7add11");
    EXPECT_EQ (chord ({ 58, 60, 63, 65, 68 }), "Bb9sus4");
}

void testDyadsAndNotes()
{
    EXPECT_EQ (chord ({ 60, 67 }), "C5");
    EXPECT_EQ (chord ({ 60, 64 }), std::string ("C") + cv::enDash + "E");
    EXPECT_EQ (chord ({ 60, 63 }), std::string ("C") + cv::enDash + "Eb");
    EXPECT_EQ (chord ({ 60 }), "C4");
    EXPECT_EQ (chord ({ 61 }), "C#4");
    EXPECT_EQ (chord ({ 58 }), "Bb3");

    cv::AnalysisOptions options;
    const auto third = cv::analyze (midi ({ 48, 64 }), options);
    EXPECT_EQ (third.longName, "major 3rd + 1 octave");
    EXPECT_EQ (third.ji.text, "5/4");
}

void testSpelling()
{
    cv::AnalysisOptions options;
    EXPECT_EQ (names (cv::analyze (midi ({ 60, 64, 67, 70 }), options)), "C4 E4 G4 Bb4");
    EXPECT_EQ (names (cv::analyze (midi ({ 62, 66, 69, 72 }), options)), "D4 F#4 A4 C5");
    EXPECT_EQ (chord ({ 61, 65, 68 }), "Db");
    EXPECT_EQ (chord ({ 61, 64, 68 }), "C#m");
    EXPECT_EQ (chord ({ 68, 71, 75 }), "G#m");
    EXPECT_EQ (chord ({ 70, 73, 77 }), "Bbm");
    EXPECT_EQ (chord ({ 63, 66, 70 }), "Ebm");
    EXPECT_EQ (chord ({ 66, 69, 72 }), "F#dim");
    EXPECT_EQ (chord ({ 63, 66, 69 }), "D#dim");
    EXPECT_EQ (chord ({ 61, 65, 68 }, cv::AccidentalPref::sharps), "C#");
    EXPECT_EQ (chord ({ 61, 64, 68 }, cv::AccidentalPref::flats), "Dbm");
    EXPECT_EQ (names (cv::analyze (midi ({ 59, 60 }), options)), "B3 C4");
    EXPECT_EQ (names (cv::analyze (midi ({ 58, 62, 64 }), options)), "Bb3 D4 E4"); // not Fb
    EXPECT_EQ (names (cv::analyze (midi ({ 61, 65, 68, 71 }), options)), "Db4 F4 Ab4 B4"); // Db7: b7 spelled B, not Cb
    EXPECT_EQ (cv::noteName12 (60, cv::AccidentalPref::automatic), "C4");
    EXPECT_EQ (cv::noteName12 (21, cv::AccidentalPref::automatic), "A0");
}

void testJazzSymbols()
{
    const std::string delta = "\xCE\x94";
    EXPECT_EQ (chord ({ 60, 64, 67, 71 }, cv::AccidentalPref::automatic, true), "C" + delta + "7");
    EXPECT_EQ (chord ({ 60, 63, 66, 70 }, cv::AccidentalPref::automatic, true), "C\xC3\xB8" "7");
    EXPECT_EQ (chord ({ 60, 63, 67 }, cv::AccidentalPref::automatic, true), "C" + minus);
    EXPECT_EQ (chord ({ 60, 63, 66, 69 }, cv::AccidentalPref::automatic, true), "C\xC2\xB0" "7");
}

//==============================================================================
void testEdoNotation()
{
    const cv::Edo e12 (12), e19 (19), e22 (22), e24 (24), e31 (31), e41 (41), e72 (72);
    EXPECT_TRUE (e12.fifth() == 7 && e12.sharp() == 1);
    EXPECT_TRUE (e31.fifth() == 18 && e31.sharp() == 2);
    EXPECT_TRUE (e22.fifth() == 13 && e22.sharp() == 3);
    EXPECT_TRUE (e41.steps (cv::BaseInterval::M3) == 14);

    auto note = [] (const cv::Edo& e, int step) { return cv::toString (e.spellNote (step, cv::AccidentalPref::automatic)); };
    EXPECT_EQ (note (e31, 1), "^C");
    EXPECT_EQ (note (e31, 2), "C#");
    EXPECT_EQ (note (e31, 3), "Db");
    EXPECT_EQ (note (e31, 4), "vD");
    EXPECT_EQ (note (e24, 1), "^C");
    EXPECT_EQ (note (e24, 7), "vE");
    EXPECT_EQ (note (e19, 1), "C#");
    EXPECT_EQ (note (e19, 2), "Db");
    EXPECT_EQ (note (e12, 10), "A#");

    auto interval = [] (const cv::Edo& e, int steps) { return cv::shortName (e.spellInterval (steps).front()); };
    EXPECT_EQ (interval (e31, 10), "M3");
    EXPECT_EQ (interval (e31, 9), "~3");
    EXPECT_EQ (interval (e31, 25), "vm7");
    EXPECT_EQ (interval (e24, 7), "~3");
    EXPECT_EQ (interval (e24, 11), "^4");
    EXPECT_EQ (interval (e24, 13), "v5");
    EXPECT_EQ (interval (e41, 13), "vM3");
    EXPECT_EQ (interval (e41, 33), "vm7");
    EXPECT_EQ (interval (e72, 21), "~3");
    EXPECT_EQ (interval (e72, 19), "^m3");
    EXPECT_EQ (interval (e12, 6), "A4");
    EXPECT_EQ (cv::longName (e41.spellInterval (13).front()), "downmajor 3rd");
    EXPECT_EQ (cv::longName (e24.spellInterval (7).front()), "mid 3rd");
    EXPECT_EQ (cv::longName (e24.spellInterval (11).front()), "up 4th");
}

void testEdoChords()
{
    // Harmonic seventh chord (4:5:6:7) in several EDOs
    EXPECT_EQ (edoChord (41, { 0, 13, 24, 33 }).symbol, "Cv7");
    EXPECT_EQ (edoChord (31, { 0, 10, 18, 25 }).symbol, "C,v7");
    EXPECT_EQ (edoChord (72, { 0, 23, 42, 58 }).symbol, "Cv,vv7");
    EXPECT_EQ (names (edoChord (31, { 0, 10, 18, 25 })), "C4 E4 G4 vBb4");
    EXPECT_EQ (edoChord (31, { 0, 10, 18, 25 }).intervalNames, "P1 M3 P5 vm7");
    EXPECT_EQ (edoChord (41, { 0, 13, 24, 33 }).sizes, "0 13 24 33 steps of 41");

    // Neutral, subminor and supermajor triads
    EXPECT_EQ (edoChord (24, { 0, 7, 14 }).symbol, "C~");
    EXPECT_EQ (names (edoChord (24, { 0, 7, 14 })), "C4 vE4 G4");
    EXPECT_EQ (edoChord (31, { 0, 7, 18 }).symbol, "Cvm");
    EXPECT_EQ (edoChord (31, { 0, 11, 18 }).symbol, "C^");
    EXPECT_EQ (edoChord (22, { 0, 6, 13 }).symbol, "C^m");
    EXPECT_EQ (edoChord (24, { 0, 7, 14, 21 }).symbol, "C~7");

    // A plain chord in an EDO keeps its 12-TET name
    EXPECT_EQ (edoChord (31, { 0, 10, 18 }).symbol, "C");
    EXPECT_EQ (edoChord (19, { 0, 5, 11 }).symbol, "Cm");
    EXPECT_EQ (edoChord (31, { 5, 15, 23 }).symbol, "D");
    EXPECT_EQ (edoChord (31, { 0, 10, 18 }).longName, "major triad");

    // Up-shifted root
    EXPECT_EQ (edoChord (24, { 1, 9, 15 }).symbol, "^C");

    // EDO 12 is plain 12-TET
    EXPECT_EQ (edoChord (12, { 0, 4, 7, 10 }).symbol, "C7");
}

//==============================================================================
void testFreeTuning()
{
    cv::AnalysisOptions options;
    options.tuning = cv::TuningKind::free;

    // Just 4:5:6:7 on C4
    const auto harmonic = cv::analyze (cents ({ 6000.0, 6386.31, 6701.96, 6968.83 }), options);
    EXPECT_EQ (harmonic.symbol, "C,v7");
    EXPECT_EQ (harmonic.ji.text, "4:5:6:7");
    EXPECT_EQ (harmonic.ji.name, "harmonic 7th chord");
    EXPECT_EQ (names (harmonic), "C4 E4 " + minus + "14" + cent + " G4 +2" + cent + " Bb4 " + minus + "31" + cent);

    // Neutral triad
    EXPECT_EQ (cv::analyze (cents ({ 6000.0, 6350.0, 6700.0 }), options).symbol, "C~");

    // A 12-TET chord with one pitch-bent note falls back to free tuning automatically
    cv::AnalysisOptions twelve;
    const auto bent = cv::analyze (cents ({ 6000.0, 6400.0, 6700.0, 6965.0 }), twelve);
    EXPECT_TRUE (bent.tuning == cv::TuningKind::free);
    EXPECT_EQ (bent.symbol, "C,v7");

    // Small deviations (< tolerance) are ignored for naming
    EXPECT_EQ (cv::analyze (cents ({ 6000.0, 6386.3, 6702.0 }), options).symbol, "C");
    EXPECT_EQ (cv::analyze (cents ({ 6000.0, 6315.6, 6702.0 }), options).symbol, "Cm");

    // Septimal subminor triad 6:7:9
    const auto subminor = cv::analyze (cents ({ 6000.0, 6266.87, 6701.96 }), options);
    EXPECT_EQ (subminor.symbol, "Cvm");
    EXPECT_EQ (subminor.ji.text, "6:7:9");
}

//==============================================================================
void testJustIntonation()
{
    const auto major = cv::findJustChord ({ 0, 400, 700 }, 20);
    EXPECT_EQ (major.text, "4:5:6");
    EXPECT_EQ (major.name, "major triad");

    const auto minor = cv::findJustChord ({ 0, 300, 700 }, 20);
    EXPECT_EQ (minor.text, "1/6:1/5:1/4");
    EXPECT_EQ (minor.alternative, "10:12:15");

    // Prefer accurate, simple readings: the neutral triad is 18:22:27 (11/9), not 14:17:21
    const auto neutral = cv::findJustChord ({ 0, 350, 700 }, 20);
    EXPECT_EQ (neutral.text, "18:22:27");
    EXPECT_EQ (neutral.name, "neutral triad");

    EXPECT_EQ (cv::approximateRatio (386.3, 5), "5/4");
    EXPECT_EQ (cv::approximateRatio (968.8, 5), "7/4");
    EXPECT_EQ (cv::approximateRatio (701.9, 5), "3/2");
    EXPECT_EQ (cv::approximateRatio (347.4, 5), "11/9");
    EXPECT_EQ (cv::ratioName ("7/4"), "harmonic 7th");
}

//==============================================================================
void testScala()
{
    const std::string edo12 = "! 12edo.scl\n!\n12 equal\n 12\n!\n100.0\n200.\n300.\n400.\n500.\n600.\n700.\n800.\n900.\n1000.\n1100.\n2/1\n";
    const auto scale = cv::parseScala (edo12);
    EXPECT_TRUE (scale.has_value() && scale->cents.size() == 12);

    const auto table = cv::makeTuningTable (*scale, cv::KeyboardMapping {});
    EXPECT_TRUE (std::abs (table[60] - 6000.0) < 1.0e-6);
    EXPECT_TRUE (std::abs (table[69] - 6900.0) < 1.0e-6);

    double c4 = 0.0;
    EXPECT_TRUE (cv::detectEdo (table, c4) == 12);

    const std::string just = "! just.scl\nJust major\n7\n9/8\n5/4\n4/3\n3/2\n5/3\n15/8\n2/1\n";
    const auto justScale = cv::parseScala (just);
    EXPECT_TRUE (justScale.has_value());

    cv::KeyboardMapping map; // default: key 60 = degree 0 = 261.63 Hz, linear
    const auto justTable = cv::makeTuningTable (*justScale, map);
    EXPECT_TRUE (std::abs (justTable[60] - 6000.0) < 1.0e-6);
    EXPECT_TRUE (std::abs (justTable[62] - (6000.0 + 1200.0 * std::log2 (5.0 / 4.0))) < 1.0e-6); // linear: key 62 = degree 2
    EXPECT_TRUE (std::abs (justTable[67] - 7200.0) < 1.0e-6);                                    // 7 keys up = octave
    EXPECT_TRUE (cv::detectEdo (justTable, c4) == 0);

    // A white-key mapping with unmapped black keys
    const std::string kbm = "! white.kbm\n12\n0\n127\n60\n69\n440.0\n7\n0\nx\n1\nx\n2\n3\nx\n4\nx\n5\nx\n6\n";
    const auto mapping = cv::parseKeyboardMapping (kbm);
    EXPECT_TRUE (mapping.has_value() && mapping->mapping.size() == 12);
    const auto whiteTable = cv::makeTuningTable (*justScale, *mapping);
    EXPECT_TRUE (std::isnan (whiteTable[61]));
    EXPECT_TRUE (std::abs (whiteTable[69] - 6900.0) < 1.0e-6);
    EXPECT_TRUE (std::abs (whiteTable[64] - (6900.0 - 1200.0 * std::log2 (5.0 / 3.0) + 1200.0 * std::log2 (5.0 / 4.0))) < 1.0e-6);

    std::string error;
    EXPECT_TRUE (! cv::parseScala ("just a description\n", &error).has_value());

    // EDO detection for 31-EDO
    std::string edo31 = "31-EDO\n31\n";

    for (int i = 1; i <= 31; ++i)
        edo31 += std::to_string (i * 1200.0 / 31.0) + "\n";

    const auto table31 = cv::makeTuningTable (*cv::parseScala (edo31), cv::KeyboardMapping {});
    EXPECT_TRUE (cv::detectEdo (table31, c4) == 31);
    EXPECT_TRUE (std::abs (c4 - 6000.0) < 1.0e-6);
}

//==============================================================================
void testKeysAndRomanNumerals()
{
    std::array<double, 12> cMajor {};

    for (const int pc : { 0, 2, 4, 5, 7, 9, 11 })
        cMajor[(size_t) pc] = 1.0;

    cMajor[0] += 1.0;
    cMajor[7] += 0.5;
    const auto scores = cv::keyScores (cMajor);
    EXPECT_TRUE (std::max_element (scores.begin(), scores.end()) == scores.begin()); // C major

    const cv::Key c { 0, false }, a { 9, true };
    EXPECT_EQ (cv::romanNumeral (c, 7, cv::Family::major, 20, false, { 7, 11, 2, 5 }), "V7");
    EXPECT_EQ (cv::romanNumeral (c, 2, cv::Family::minor, 20, false, { 2, 5, 9, 0 }), "ii7");
    EXPECT_EQ (cv::romanNumeral (c, 11, cv::Family::diminished, 20, false, { 11, 2, 5, 9 }), "vii\xC3\xB8" "7");
    EXPECT_EQ (cv::romanNumeral (c, 8, cv::Family::major, -1, false, { 8, 0, 3 }), "bVI");
    EXPECT_EQ (cv::romanNumeral (c, 4, cv::Family::major, 20, false, { 4, 8, 11, 2 }), "V7/vi");
    EXPECT_EQ (cv::romanNumeral (c, 2, cv::Family::major, 20, false, { 2, 6, 9, 0 }), "V7/V");
    EXPECT_EQ (cv::romanNumeral (c, 0, cv::Family::major, 22, false, { 0, 4, 7, 11 }), "Imaj7");
    EXPECT_EQ (cv::romanNumeral (a, 4, cv::Family::major, 20, false, { 4, 8, 11, 2 }), "V7");
    EXPECT_EQ (cv::romanNumeral (a, 8, cv::Family::diminished, -1, false, { 8, 11, 2 }), "vii\xC2\xB0");
    EXPECT_EQ (cv::romanNumeral (a, 1, cv::Family::major, -1, false, { 1, 5, 8 }), "#III");
    EXPECT_EQ (cv::keyName (c, cv::AccidentalPref::automatic), "C major");
    EXPECT_EQ (cv::keyName ({ 3, false }, cv::AccidentalPref::automatic), "Eb major");
    EXPECT_EQ (cv::keyName ({ 1, true }, cv::AccidentalPref::automatic), "C# minor");

    // I - IV - V7 - I in C
    cv::KeyTracker tracker;
    std::array<double, 12> cTriad {}, fTriad {}, g7 {};
    cTriad[0] = cTriad[4] = cTriad[7] = 1.0;
    fTriad[5] = fTriad[9] = fTriad[0] = 1.0;
    g7[7] = g7[11] = g7[2] = g7[5] = 1.0;
    const std::array<double, 12>* progression[] { &cTriad, &fTriad, &g7, &cTriad };

    for (int i = 0; i < 40; ++i)
        tracker.update (*progression[i % 4], 0.25);

    EXPECT_TRUE (tracker.hasKey());

    // One held chord is not enough to decide on a key
    cv::KeyTracker single;

    for (int i = 0; i < 40; ++i)
        single.update (g7, 0.25);

    EXPECT_TRUE (! single.hasKey());
    EXPECT_EQ (cv::keyName (tracker.key(), cv::AccidentalPref::automatic), "C major");
}
//==============================================================================
void testVersions()
{
    EXPECT_TRUE (cv::compareVersions ("0.1.0", "0.1.0") == 0);
    EXPECT_TRUE (cv::compareVersions ("v0.1.0", "0.1.0") == 0);
    EXPECT_TRUE (cv::compareVersions ("0.2.0", "0.1.0") > 0);
    EXPECT_TRUE (cv::compareVersions ("0.1.0", "v0.1.1") < 0);
    EXPECT_TRUE (cv::compareVersions ("0.10.0", "0.9.9") > 0);
    EXPECT_TRUE (cv::compareVersions ("1.0", "1.0.0") == 0);
    EXPECT_TRUE (cv::compareVersions ("1.0.0", "1.0.0-beta.2") > 0);
    EXPECT_TRUE (cv::compareVersions ("1.0.0-rc1", "0.9.0") > 0);
    EXPECT_TRUE (cv::compareVersions ("", "0.1.0") < 0);
}
} // namespace

int main()
{
    testTriadsAndSevenths();
    testSixthsAndInversions();
    testExtensions();
    testDyadsAndNotes();
    testSpelling();
    testJazzSymbols();
    testEdoNotation();
    testEdoChords();
    testFreeTuning();
    testJustIntonation();
    testScala();
    testKeysAndRomanNumerals();
    testVersions();

    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
