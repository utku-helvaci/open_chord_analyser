#pragma once

#include "ChordNamer.h"
#include "Theory.h"

#include <array>
#include <string>
#include <vector>

/** Key estimation (Krumhansl-Kessler profiles over a decaying pitch-class histogram) and
    roman-numeral analysis. 12-TET only. */
namespace cv
{
struct Key
{
    int tonic = 0;
    bool minor = false;

    bool operator== (const Key&) const = default;
    int index() const noexcept { return tonic + (minor ? 12 : 0); }
    static Key fromIndex (int i) noexcept { return { floorMod (i, 12), floorMod (i, 24) >= 12 }; }
};

std::string keyName (const Key&, AccidentalPref);
Spelling keyTonicSpelling (const Key&, AccidentalPref);

/** Correlation of a pitch-class histogram with each of the 24 key profiles (index = Key::index()). */
std::array<double, 24> keyScores (const std::array<double, 12>& histogram);

class KeyTracker
{
public:
    void reset();

    /** `sounding` = weight per pitch class sounding during the last `dtSeconds`. */
    void update (const std::array<double, 12>& sounding, double dtSeconds);

    /** Extra weight for a note that has just started (helps short notes count). */
    void addOnset (int pitchClass, double weight);

    bool hasKey() const noexcept { return valid; }
    Key key() const noexcept { return current; }
    double confidence() const noexcept { return confidenceValue; }

private:
    std::array<double, 12> histogram {};
    Key current, pending;
    bool valid = false;
    double pendingTime = 0.0;
    double confidenceValue = 0.0;
};

/** E.g. "V7", "ii7", "viiø7", "bVI", "V7/vi". Empty if the chord can't be expressed. */
std::string romanNumeral (const Key&, int rootPitchClass, Family, int seventhKey, bool hasSixth,
                          const std::vector<int>& chordPitchClasses);
} // namespace cv
