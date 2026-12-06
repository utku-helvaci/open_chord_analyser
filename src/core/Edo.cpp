#include "Edo.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>

namespace cv
{
namespace
{
    // Position of each base interval on the chain of fifths.
    constexpr int fifthsPosition[numBaseIntervals] { 0, -5, 2, -3, 4, -1, 6, -6, 1, -4, 3, -2, 5 };
    constexpr int degreeTable[numBaseIntervals] { 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7 };
    constexpr int semitoneTable[numBaseIntervals] { 0, 1, 2, 3, 4, 5, 6, 6, 7, 8, 9, 10, 11 };

    int wrapSigned (int x, int n) noexcept
    {
        return floorMod (x + n / 2, n) - n / 2;
    }

    bool isMinorForm (BaseInterval b) noexcept
    {
        return b == BaseInterval::m2 || b == BaseInterval::m3 || b == BaseInterval::m6 || b == BaseInterval::m7;
    }

    bool isMajorForm (BaseInterval b) noexcept
    {
        return b == BaseInterval::M2 || b == BaseInterval::M3 || b == BaseInterval::M6 || b == BaseInterval::M7;
    }

    std::string upWord (int ups)
    {
        const int count = std::abs (ups);
        const std::string dir = ups > 0 ? "up" : "down";

        if (count == 1)
            return dir;

        if (count == 2)
            return "double-" + dir;

        return std::to_string (count) + "-step-" + dir;
    }
} // namespace

int degreeOf (BaseInterval b) noexcept { return degreeTable[(size_t) b]; }
int semitonesOf (BaseInterval b) noexcept { return semitoneTable[(size_t) b]; }

bool isPerfect (BaseInterval b) noexcept
{
    return b == BaseInterval::P1 || b == BaseInterval::P4 || b == BaseInterval::P5;
}

std::string shortName (const IntervalSpelling& s)
{
    static const char* names[numBaseIntervals] { "P1", "m2", "M2", "m3", "M3", "P4", "A4", "d5", "P5", "m6", "M6", "m7", "M7" };

    if (s.mid)
        return "~" + std::to_string (degreeOf (s.base));

    if (s.ups != 0 && isPerfect (s.base))
        return upsText (s.ups) + std::to_string (degreeOf (s.base)); // ^4, v5

    return upsText (s.ups) + names[(size_t) s.base];
}

std::string longName (const IntervalSpelling& s)
{
    static const char* ordinal[8] { "", "unison", "2nd", "3rd", "4th", "5th", "6th", "7th" };
    const int degree = degreeOf (s.base);

    if (s.mid)
        return std::string ("mid ") + ordinal[degree];

    std::string quality;

    if (isPerfect (s.base))
        quality = "perfect";
    else if (isMinorForm (s.base))
        quality = "minor";
    else if (isMajorForm (s.base))
        quality = "major";
    else if (s.base == BaseInterval::A4)
        quality = "augmented";
    else
        quality = "diminished";

    if (s.ups != 0)
        quality = isPerfect (s.base) ? upWord (s.ups) : upWord (s.ups) + quality;

    if (degree == 1)
        return s.ups == 0 ? "unison" : quality + " unison";

    return quality + " " + ordinal[degree];
}

Edo::Edo (int divisions)
    : n (std::clamp (divisions, 1, 999))
{
    p5 = (int) std::lround (n * std::log2 (1.5));
    a1 = 7 * p5 - 4 * n;

    for (int i = 0; i < numBaseIntervals; ++i)
        base[(size_t) i] = floorMod (fifthsPosition[i] * p5, n);

    natural = { 0,
                base[(size_t) BaseInterval::M2],
                base[(size_t) BaseInterval::M3],
                base[(size_t) BaseInterval::P4],
                base[(size_t) BaseInterval::P5],
                base[(size_t) BaseInterval::M6],
                base[(size_t) BaseInterval::M7] };
}

std::vector<IntervalSpelling> Edo::spellInterval (int stepsIn) const
{
    const int s = floorMod (stepsIn, n);

    std::vector<IntervalSpelling> closest;
    int bestDistance = INT_MAX;

    for (int i = 0; i < numBaseIntervals; ++i)
    {
        const int ups = wrapSigned (s - base[(size_t) i], n);

        if (std::abs (ups) < bestDistance)
        {
            bestDistance = std::abs (ups);
            closest.clear();
        }

        if (std::abs (ups) == bestDistance)
            closest.push_back ({ (BaseInterval) i, ups, false });
    }

    auto find = [&] (BaseInterval b) {
        return std::find_if (closest.begin(), closest.end(), [b] (const IntervalSpelling& x) { return x.base == b; });
    };

    std::vector<IntervalSpelling> result;

    for (const auto& c : closest)
    {
        if (isMajorForm (c.base))
        {
            const auto minorForm = (BaseInterval) ((int) c.base - 1);
            const auto other = find (minorForm);

            if (other != closest.end() && other->ups == -c.ups)
            {
                // Exactly between minor and major: a "mid" interval. (If both are exact, the EDO
                // doesn't distinguish them - call it major.)
                result.push_back (c.ups != 0 ? IntervalSpelling { minorForm, 0, true } : c);
                continue;
            }
        }
        else if (isMinorForm (c.base))
        {
            const auto other = find ((BaseInterval) ((int) c.base + 1));

            if (other != closest.end() && other->ups == -c.ups)
                continue; // handled together with its major form
        }

        result.push_back (c);
    }

    // A perfect, major or minor spelling beats an augmented 4th / diminished 5th that is equally close.
    const bool hasPlainForm = std::any_of (result.begin(), result.end(), [] (const IntervalSpelling& x) {
        return x.base != BaseInterval::A4 && x.base != BaseInterval::d5;
    });

    if (hasPlainForm)
        result.erase (std::remove_if (result.begin(), result.end(), [] (const IntervalSpelling& x) {
                          return x.base == BaseInterval::A4 || x.base == BaseInterval::d5;
                      }),
                      result.end());

    return result;
}

Spelling Edo::spellNote (int step, AccidentalPref pref) const
{
    const int s = floorMod (step, n);
    Spelling best;
    double bestCost = 1.0e18;

    for (int letter = 0; letter < 7; ++letter)
    {
        for (int accidental = -2; accidental <= 2; ++accidental)
        {
            if (accidental != 0 && a1 == 0)
                continue; // sharps don't move anything in this EDO

            const int ups = wrapSigned (s - natural[(size_t) letter] - accidental * a1, n);

            double cost = std::abs (accidental) + std::abs (ups);
            cost += 0.01 * std::abs (ups); // on ties, prefer conventional accidentals over ups/downs

            if (pref == AccidentalPref::flats)
                cost += accidental > 0 ? 0.001 : 0.0;
            else
                cost += accidental < 0 ? 0.001 : 0.0;

            cost += ups < 0 ? 0.0001 : 0.0;

            if (cost < bestCost)
            {
                bestCost = cost;
                best = { letter, accidental, ups };
            }
        }
    }

    return best;
}

Spelling Edo::spellFrom (const Spelling& root, const IntervalSpelling& interval) const
{
    // Line of fifths: C = 0, G = 1, D = 2 ... F = -1, Bb = -2 ...
    static constexpr int letterFifths[7] { 0, 2, 4, -1, 1, 3, 5 }; // C D E F G A B
    static constexpr int lettersFromF[7] { 3, 0, 4, 1, 5, 2, 6 };  // F C G D A E B

    BaseInterval b = interval.base;
    int ups = interval.ups;

    if (interval.mid)
    {
        // A mid interval is written as its major form lowered by half a chroma (24-EDO: ~3 = vM3)
        const auto major = (BaseInterval) ((int) interval.base + 1);
        ups = wrapSigned (base[(size_t) interval.base] - base[(size_t) major], n) / 2;
        b = major;
    }

    const int fifths = letterFifths[(size_t) floorMod (root.letter, 7)] + 7 * root.accidental + fifthsPosition[(size_t) b];
    return { lettersFromF[(size_t) floorMod (fifths + 1, 7)], floorDiv (fifths + 1, 7), root.ups + ups };
}

int Edo::nominal (const Spelling& sp) const noexcept
{
    return natural[(size_t) floorMod (sp.letter, 7)] + sp.accidental * a1 + sp.ups;
}
} // namespace cv
