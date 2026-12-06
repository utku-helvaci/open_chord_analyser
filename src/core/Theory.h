#pragma once

#include <array>
#include <cmath>
#include <string>

/** Basic pitch/spelling helpers shared by the analysis code. Pure C++, no JUCE. */
namespace cv
{
constexpr int floorMod (int a, int n) noexcept
{
    const int r = a % n;
    return r < 0 ? r + n : r;
}

constexpr int floorDiv (int a, int n) noexcept
{
    return (a - floorMod (a, n)) / n;
}

inline double floorModD (double a, double n) noexcept
{
    const double r = std::fmod (a, n);
    return r < 0.0 ? r + n : r;
}

// UTF-8 snippets used in generated text (kept as byte escapes so every compiler agrees).
inline constexpr const char* centSign = "\xC2\xA2";  // ¢
inline constexpr const char* minusSign = "\xE2\x88\x92"; // −
inline constexpr const char* enDash = "\xE2\x80\x93";    // –
inline constexpr const char* approxSign = "\xE2\x89\x88"; // ≈

enum class AccidentalPref
{
    automatic, // spell from the chord's function (C7 has Bb, D has F#)
    sharps,
    flats
};

/** A note spelling: letter + chromatic accidental + microtonal ups/downs (^ / v). */
struct Spelling
{
    int letter = 0;     // 0..6 = C D E F G A B
    int accidental = 0; // +1 sharp, -1 flat, +-2 double
    int ups = 0;        // + up (^), - down (v)

    bool operator== (const Spelling&) const = default;
};

inline constexpr std::array<int, 7> naturalPitchClass { 0, 2, 4, 5, 7, 9, 11 };
inline constexpr std::array<char, 7> letterNames { 'C', 'D', 'E', 'F', 'G', 'A', 'B' };

/** 12-TET pitch class of a spelling (ups are ignored). */
int pitchClassOf (const Spelling&) noexcept;

std::string accidentalText (int accidental); // "#", "bb", ...
std::string upsText (int ups);               // "^", "vv", ...
std::string toString (const Spelling&);      // "C#", "Bb", "^Eb", "vF#"

/** Spell a 12-TET pitch class with at most one sharp or flat. */
Spelling simpleSpelling (int pitchClass, bool preferFlats) noexcept;

/** Spell the note `semitones` above `root` as the given scale degree (1 = unison, 3 = third, 9 = ninth...). */
Spelling spellAbove (const Spelling& root, int degreeNumber, int semitones) noexcept;

/** "+12¢" / "−31¢" (with a real minus sign). */
std::string formatCents (double cents, bool withSign = true);

/** Shortest decimal for a number, e.g. 3 -> "3", 2.5 -> "2.5". */
std::string formatNumber (double value, int maxDecimals = 1);
} // namespace cv
