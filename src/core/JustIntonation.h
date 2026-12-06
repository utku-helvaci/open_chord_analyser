#pragma once

#include <string>
#include <vector>

/** Finds the simplest just-intonation reading of a chord: either a slice of the harmonic series
    (otonal, e.g. 4:5:6:7) or of the subharmonic series (utonal, e.g. 1/6:1/5:1/4). */
namespace cv
{
struct JiResult
{
    bool found = false;
    bool utonal = false;
    std::vector<int> numbers; // harmonic (or undertone) numbers, in ascending pitch order
    double maxError = 0.0;    // cents
    std::string text;         // "4:5:6:7" or "1/6:1/5:1/4"
    std::string alternative;  // the other form, when it exists ("10:12:15")
    std::string name;         // "harmonic 7th chord", "neutral triad"... (may be empty)
};

/** centsAboveBass must be ascending and start at 0 (close position from the bass). */
JiResult findJustChord (const std::vector<double>& centsAboveBass, double tolerance, int maxNumber = 64);

/** Simplest ratio p/q (odd limit <= maxOddLimit) within tolerance of an interval, e.g. "7/4".
    Returns an empty string if there is none. */
std::string approximateRatio (double cents, double tolerance, int maxOddLimit = 15, double* errorOut = nullptr);

/** Common name of a ratio ("5/4" -> "major 3rd"), or empty. */
std::string ratioName (const std::string& ratio);
} // namespace cv
