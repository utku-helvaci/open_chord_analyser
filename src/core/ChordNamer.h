#pragma once

#include <string>
#include <vector>

/** Chord naming for one candidate root.

    Each chord tone is described by an interval "key" in half-semitone units (2 * semitones; odd
    keys 3, 7, 17 and 21 are neutral/"mid" 2nds, 3rds, 6ths and 7ths) plus a microtonal modifier
    (ups/downs). Plain 12-TET chords simply have every modifier at zero.

    Microtonal marks follow the ups-and-downs idea: a mark right after the root applies to the 3rd
    ("Cv" = C downmajor, "C^m" = C upminor, "C~" = neutral). If the 7th carries the same mark it is
    written once ("Cv7"); a different mark on the 7th follows a comma ("C,v7", "C^m,v7"). Any other
    marked tone is listed in parentheses ("C7(^9)").
*/
namespace cv
{
struct ToneOption
{
    int key = 0; // interval above the root: 2 * semitones, or 3/7/17/21 for mid 2nd/3rd/6th/7th
    int mod = 0; // microtonal ups (+) / downs (-)
};

using ToneOptions = std::vector<ToneOption>;

enum class Family
{
    none,
    major,
    minor,
    neutral,
    diminished,
    augmented,
    sus4,
    sus2,
    power,
    other
};

struct NamerOptions
{
    bool jazz = false; // Δ, −, °, ø, + instead of maj, m, dim, m7b5, aug
};

struct RootedName
{
    double score = 1.0e9; // lower = simpler, more conventional
    std::string suffix;   // text after the root: "maj7", "m7b5", "v7", "^m,v7(^5)"
    std::string longName; // "major 7th", "half-diminished 7th"
    Family family = Family::none;
    int seventhKey = -1; // 18 (dim7), 20 (b7), 21 (mid 7th), 22 (maj7), -1 = none
    bool hasSixth = false;
    std::vector<int> option;        // per tone: index of the option used
    std::vector<int> degree;        // per tone: scale degree 1..7 for letter spelling (0 = unknown)
    std::vector<int> semitones;     // per tone: 12-TET semitones above the root
    std::vector<std::string> label; // per tone: "R", "3", "b7", "v7", "~3", "#11"
};

/** tones[0] must be the root itself, i.e. {{0, 0}}. Every tone needs at least one option. */
RootedName nameRooted (const std::vector<ToneOptions>& tones, const NamerOptions&);

/** "major", "minor 7th"... the word used for a family in long names. */
const char* familyName (Family);
} // namespace cv
