#include "Key.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numeric>

namespace cv
{
namespace
{
    constexpr std::array<double, 12> majorProfile { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    constexpr std::array<double, 12> minorProfile { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    constexpr std::array<int, 7> majorScale { 0, 2, 4, 5, 7, 9, 11 };
    constexpr std::array<int, 7> minorScale { 0, 2, 3, 5, 7, 8, 10 };

    double correlation (const std::array<double, 12>& x, const std::array<double, 12>& profile, int rotation)
    {
        double meanX = 0.0, meanY = 0.0;

        for (int i = 0; i < 12; ++i)
        {
            meanX += x[(size_t) i];
            meanY += profile[(size_t) i];
        }

        meanX /= 12.0;
        meanY /= 12.0;

        double sxy = 0.0, sxx = 0.0, syy = 0.0;

        for (int i = 0; i < 12; ++i)
        {
            const double dx = x[(size_t) floorMod (i + rotation, 12)] - meanX;
            const double dy = profile[(size_t) i] - meanY;
            sxy += dx * dy;
            sxx += dx * dx;
            syy += dy * dy;
        }

        return sxx > 0.0 && syy > 0.0 ? sxy / std::sqrt (sxx * syy) : 0.0;
    }

    int scaleDegreeIndex (const Key& key, int pitchClass)
    {
        const auto& scale = key.minor ? minorScale : majorScale;
        const int rel = floorMod (pitchClass - key.tonic, 12);

        for (size_t i = 0; i < scale.size(); ++i)
            if (scale[i] == rel)
                return (int) i;

        return -1;
    }

    bool isDiatonic (const Key& key, const std::vector<int>& pcs)
    {
        for (const int pc : pcs)
        {
            if (scaleDegreeIndex (key, pc) >= 0)
                continue;

            // In minor, the raised 6th and 7th (melodic/harmonic minor) also count.
            const int rel = floorMod (pc - key.tonic, 12);

            if (key.minor && (rel == 9 || rel == 11))
                continue;

            return false;
        }

        return true;
    }

    std::string toLower (std::string s)
    {
        for (auto& c : s)
            c = (char) std::tolower ((unsigned char) c);

        return s;
    }

    /** Numeral for an interval above the tonic, with the accidental relative to the key's scale. */
    std::string numeralFor (const Key& key, int rel, bool lowerCase, bool diminishedLeadingTone)
    {
        static const char* numerals[7] { "I", "II", "III", "IV", "V", "VI", "VII" };

        // Degree index (0..6) and accidental for each semitone above the tonic.
        // Major: bII bIII #IV bVI bVII.  Minor: bII #III #IV #VI #VII (vii° on the leading tone).
        static constexpr int majorDegree[12] { 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6 };
        static constexpr int majorAccidental[12] { 0, -1, 0, -1, 0, 0, 1, 0, -1, 0, -1, 0 };
        static constexpr int minorDegree[12] { 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6 };
        static constexpr int minorAccidental[12] { 0, -1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1 };

        const int r = floorMod (rel, 12);
        const int degree = key.minor ? minorDegree[r] : majorDegree[r];
        int accidental = key.minor ? minorAccidental[r] : majorAccidental[r];

        if (key.minor && r == 11 && diminishedLeadingTone)
            accidental = 0;

        const std::string numeral = numerals[degree];
        return accidentalText (accidental) + (lowerCase ? toLower (numeral) : numeral);
    }
} // namespace

Spelling keyTonicSpelling (const Key& key, AccidentalPref pref)
{
    if (pref == AccidentalPref::sharps)
        return simpleSpelling (key.tonic, false);

    if (pref == AccidentalPref::flats)
        return simpleSpelling (key.tonic, true);

    // Conventional key names: Db Eb F# Ab Bb major; C# Eb F# G# Bb minor
    static constexpr bool majorFlats[12] { false, true, false, true, false, false, false, false, true, false, true, false };
    static constexpr bool minorFlats[12] { false, false, false, true, false, false, false, false, false, false, true, false };
    return simpleSpelling (key.tonic, key.minor ? minorFlats[key.tonic] : majorFlats[key.tonic]);
}

std::string keyName (const Key& key, AccidentalPref pref)
{
    return toString (keyTonicSpelling (key, pref)) + (key.minor ? " minor" : " major");
}

std::array<double, 24> keyScores (const std::array<double, 12>& histogram)
{
    std::array<double, 24> scores {};

    for (int tonic = 0; tonic < 12; ++tonic)
    {
        scores[(size_t) tonic] = correlation (histogram, majorProfile, tonic);
        scores[(size_t) tonic + 12] = correlation (histogram, minorProfile, tonic);
    }

    return scores;
}

void KeyTracker::reset()
{
    histogram.fill (0.0);
    valid = false;
    pendingTime = 0.0;
    confidenceValue = 0.0;
}

void KeyTracker::addOnset (int pitchClass, double weight)
{
    histogram[(size_t) floorMod (pitchClass, 12)] += weight;
}

void KeyTracker::update (const std::array<double, 12>& sounding, double dt)
{
    const double decay = std::exp (-dt / 10.0);
    double total = 0.0;

    for (size_t i = 0; i < 12; ++i)
    {
        histogram[i] = histogram[i] * decay + sounding[i] * dt;
        total += histogram[i];
    }

    // Not enough material yet (one held chord doesn't define a key): keep the last estimate
    int distinctPitchClasses = 0;

    for (const double weight : histogram)
        if (weight > 0.04 * total)
            ++distinctPitchClasses;

    if (total < 2.0 || distinctPitchClasses < 6)
        return;

    const auto scores = keyScores (histogram);
    const auto best = (int) std::distance (scores.begin(), std::max_element (scores.begin(), scores.end()));
    const Key bestKey = Key::fromIndex (best);

    if (! valid)
    {
        current = bestKey;
        valid = true;
        pendingTime = 0.0;
    }
    else if (bestKey != current)
    {
        if (bestKey == pending)
            pendingTime += dt;
        else
            pending = bestKey, pendingTime = 0.0;

        if (pendingTime > 0.8 && scores[(size_t) best] > scores[(size_t) current.index()] + 0.03)
        {
            current = bestKey;
            pendingTime = 0.0;
        }
    }
    else
    {
        pendingTime = 0.0;
    }

    confidenceValue = std::clamp (scores[(size_t) current.index()], 0.0, 1.0);
}

std::string romanNumeral (const Key& key, int rootPc, Family family, int seventhKey, bool hasSixth,
                          const std::vector<int>& chordPcs)
{
    if (rootPc < 0 || family == Family::none)
        return {};

    const int rel = floorMod (rootPc - key.tonic, 12);
    const bool lower = family == Family::minor || family == Family::diminished || family == Family::neutral;
    std::string numeral = numeralFor (key, rel, lower, family == Family::diminished);

    if (numeral.empty())
        return {};

    std::string suffix;

    switch (family)
    {
        case Family::diminished:
            suffix = seventhKey == 18 ? "\xC2\xB0" "7" : (seventhKey == 20 ? "\xC3\xB8" "7" : "\xC2\xB0");
            break;
        case Family::augmented:
            suffix = seventhKey == 20 ? "+7" : (seventhKey == 22 ? "+maj7" : "+");
            break;
        case Family::sus4:
            suffix = seventhKey == 20 ? "7sus4" : "sus4";
            break;
        case Family::sus2:
            suffix = seventhKey == 20 ? "7sus2" : "sus2";
            break;
        case Family::power:
            suffix = "5";
            break;
        default:
            suffix = seventhKey == 20 || seventhKey == 21 ? "7" : (seventhKey == 22 ? "maj7" : (hasSixth ? "6" : ""));
            break;
    }

    // Secondary dominants: a non-diatonic dominant 7th resolving to a diatonic, non-diminished degree.
    if (family == Family::major && seventhKey == 20 && ! isDiatonic (key, chordPcs))
    {
        const int target = floorMod (rootPc + 5, 12);
        const int degree = scaleDegreeIndex (key, target);

        if (target != key.tonic && degree >= 0)
        {
            static constexpr bool majorLower[7] { false, true, true, false, false, true, true };
            static constexpr bool minorLower[7] { true, true, false, true, true, false, false };
            static constexpr bool majorDim[7] { false, false, false, false, false, false, true };
            static constexpr bool minorDim[7] { false, true, false, false, false, false, false };

            const bool targetDim = key.minor ? minorDim[degree] : majorDim[degree];

            if (! targetDim)
            {
                const bool targetLower = key.minor ? minorLower[degree] : majorLower[degree];
                return "V7/" + numeralFor (key, floorMod (target - key.tonic, 12), targetLower, false);
            }
        }
    }

    return numeral + suffix;
}
} // namespace cv
