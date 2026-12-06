#pragma once

#include "Theory.h"

#include <array>
#include <string>
#include <vector>

/** Equal divisions of the octave, named with ups-and-downs notation.

    Notes and intervals are spelled from the EDO's best fifth: the chain of fifths gives the
    usual letters, sharps and flats, and "^" / "v" raise or lower by single EDO steps. An
    interval exactly halfway between its minor and major forms is "mid" ("~3").
*/
namespace cv
{
enum class BaseInterval
{
    P1, m2, M2, m3, M3, P4, A4, d5, P5, m6, M6, m7, M7
};

inline constexpr int numBaseIntervals = 13;

struct IntervalSpelling
{
    BaseInterval base = BaseInterval::P1;
    int ups = 0;      // + up, - down (EDO steps)
    bool mid = false; // halfway between minor and major; `base` then holds the minor form

    bool operator== (const IntervalSpelling&) const = default;
};

int degreeOf (BaseInterval) noexcept;    // 1..7
int semitonesOf (BaseInterval) noexcept; // size in 12-TET
bool isPerfect (BaseInterval) noexcept;

std::string shortName (const IntervalSpelling&); // "P5", "vM3", "^m3", "~3", "^4"
std::string longName (const IntervalSpelling&);  // "downmajor 3rd", "mid 3rd", "up 4th"

class Edo
{
public:
    explicit Edo (int divisions);

    int divisions() const noexcept { return n; }
    int fifth() const noexcept { return p5; }
    int sharp() const noexcept { return a1; }
    double stepCents() const noexcept { return 1200.0 / n; }
    int steps (BaseInterval b) const noexcept { return base[(size_t) b]; }
    int naturalStep (int letter) const noexcept { return natural[(size_t) floorMod (letter, 7)]; }

    /** All equally simple spellings of an interval of `steps` (octave-reduced). Never empty. */
    std::vector<IntervalSpelling> spellInterval (int steps) const;

    /** Ups-and-downs name of a pitch class (step 0 = C). */
    Spelling spellNote (int step, AccidentalPref) const;

    /** The note `interval` above `root`, spelled by degree: C + vm7 = vBb, C + ~3 = vE (24-EDO). */
    Spelling spellFrom (const Spelling& root, const IntervalSpelling& interval) const;

    /** Unreduced position of a spelling, in steps above C (used for octave numbers). */
    int nominal (const Spelling&) const noexcept;

private:
    int n = 12, p5 = 7, a1 = 1;
    std::array<int, numBaseIntervals> base {};
    std::array<int, 7> natural {};
};
} // namespace cv
