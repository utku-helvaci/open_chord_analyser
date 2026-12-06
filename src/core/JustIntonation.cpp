#include "JustIntonation.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <numeric>

namespace cv
{
namespace
{
    /** Simplicity score of a fit: smaller numbers and smaller errors are better. 18:22:27 (±2.6¢)
        beats 14:17:21 (±13.9¢) as the neutral triad; 4:5:6 beats anything for a major triad. */
    double fitScore (int largestNumber, double worstError)
    {
        return std::log2 ((double) largestNumber) + worstError / 20.0;
    }

    bool findOtonal (const std::vector<double>& cents, double tolerance, int maxNumber, std::vector<int>& out, double& worstOut)
    {
        double bestScore = 1.0e18;

        for (int h0 = 1; h0 <= maxNumber; ++h0)
        {
            std::vector<int> harmonics { h0 };
            double worst = 0.0;
            bool ok = true;

            for (size_t i = 1; i < cents.size() && ok; ++i)
            {
                const int h = (int) std::lround (h0 * std::exp2 (cents[i] / 1200.0));
                const double error = 1200.0 * std::log2 ((double) h / h0) - cents[i];
                ok = h > harmonics.back() && h <= maxNumber && std::abs (error) <= tolerance;
                worst = std::max (worst, std::abs (error));
                harmonics.push_back (h);
            }

            if (! ok)
                continue;

            int divisor = 0;

            for (const int h : harmonics)
                divisor = std::gcd (divisor, h);

            const double score = fitScore (harmonics.back(), worst);

            if (divisor != 1 || score >= bestScore)
                continue;

            bestScore = score;
            out = std::move (harmonics);
            worstOut = worst;
        }

        return bestScore < 1.0e18;
    }

    std::string otonalText (const std::vector<int>& numbers)
    {
        std::string text;

        for (size_t i = 0; i < numbers.size(); ++i)
            text += (i > 0 ? ":" : "") + std::to_string (numbers[i]);

        return text;
    }

    std::string utonalText (const std::vector<int>& numbers)
    {
        std::string text;

        for (size_t i = 0; i < numbers.size(); ++i)
            text += (i > 0 ? ":1/" : "1/") + std::to_string (numbers[i]);

        return text;
    }

    const std::map<std::string, std::string>& chordNames()
    {
        static const std::map<std::string, std::string> names {
            { "4:5:6", "major triad" },
            { "10:12:15", "minor triad" },
            { "1/6:1/5:1/4", "minor triad (utonal)" },
            { "6:7:9", "subminor triad" },
            { "14:18:21", "supermajor triad" },
            { "18:22:27", "neutral triad" },
            { "5:6:7", "septimal diminished triad" },
            { "16:20:25", "augmented triad" },
            { "4:5:7", "harmonic 7th (no 5th)" },
            { "4:5:6:7", "harmonic 7th chord" },
            { "1/7:1/6:1/5:1/4", "utonal tetrad" },
            { "8:10:12:15", "major 7th" },
            { "10:12:15:18", "minor 7th" },
            { "12:15:18:20", "major 6th" },
            { "20:25:30:36", "dominant 7th (5-limit)" },
            { "12:14:18:21", "subminor 7th" },
            { "4:5:6:7:9", "harmonic 9th" },
            { "4:5:6:7:9:11", "harmonic 11th" },
            { "4:5:6:7:9:11:13", "harmonic 13th" },
            { "8:9:12", "sus2" },
            { "6:8:9", "sus4" },
            { "4:6:9", "stacked fifths" },
            { "6:7:8", "subminor + septimal tone" },
            { "7:9:11", "undecimal supermajor" },
            { "9:11:13", "undecimal neutral" },
        };

        return names;
    }
} // namespace

JiResult findJustChord (const std::vector<double>& centsAboveBass, double tolerance, int maxNumber)
{
    JiResult result;

    if (centsAboveBass.size() < 2)
        return result;

    std::vector<int> otonal, mirroredOtonal;
    double otonalError = 0.0, utonalError = 0.0;

    const bool hasOtonal = findOtonal (centsAboveBass, tolerance, maxNumber, otonal, otonalError);

    std::vector<double> mirrored;
    const double top = centsAboveBass.back();

    for (auto it = centsAboveBass.rbegin(); it != centsAboveBass.rend(); ++it)
        mirrored.push_back (top - *it);

    const bool hasUtonal = findOtonal (mirrored, tolerance, maxNumber, mirroredOtonal, utonalError);
    const std::vector<int> utonal (mirroredOtonal.rbegin(), mirroredOtonal.rend()); // bass has the largest number

    if (! hasOtonal && ! hasUtonal)
        return result;

    const double otonalScore = hasOtonal ? fitScore (otonal.back(), otonalError) : 1.0e18;
    const double utonalScore = hasUtonal ? fitScore (utonal.front(), utonalError) : 1.0e18;

    // The other reading is worth showing only while it is still simple (10:12:15 for a minor triad)
    constexpr int simpleEnough = 16;
    result.found = true;

    if (otonalScore <= utonalScore)
    {
        result.numbers = otonal;
        result.maxError = otonalError;
        result.text = otonalText (otonal);

        if (hasUtonal && utonal.front() <= simpleEnough && centsAboveBass.size() > 2)
            result.alternative = utonalText (utonal);
    }
    else
    {
        result.utonal = true;
        result.numbers = utonal;
        result.maxError = utonalError;
        result.text = utonalText (utonal);

        if (hasOtonal && otonal.back() <= simpleEnough)
            result.alternative = otonalText (otonal);
    }

    const auto& names = chordNames();

    if (const auto it = names.find (result.text); it != names.end())
        result.name = it->second;
    else if (const auto alt = names.find (result.alternative); alt != names.end())
        result.name = alt->second;

    return result;
}

std::string approximateRatio (double cents, double tolerance, int maxOddLimit, double* errorOut)
{
    auto oddPart = [] (int x) {
        while (x > 0 && x % 2 == 0)
            x /= 2;
        return x;
    };

    int bestP = 0, bestQ = 0;
    double bestComplexity = 1.0e18, bestError = 0.0;
    const double target = std::exp2 (cents / 1200.0);

    for (int q = 1; q <= 128; ++q)
    {
        const int pLow = std::max (1, (int) std::floor (q * target * 0.97));
        const int pHigh = (int) std::ceil (q * target * 1.03);

        for (int p = pLow; p <= pHigh; ++p)
        {
            if (std::gcd (p, q) != 1 || oddPart (p) > maxOddLimit || oddPart (q) > maxOddLimit)
                continue;

            const double error = 1200.0 * std::log2 ((double) p / q) - cents;

            if (std::abs (error) > tolerance)
                continue;

            const double complexity = (double) p * q;

            if (complexity < bestComplexity || (complexity == bestComplexity && std::abs (error) < std::abs (bestError)))
            {
                bestComplexity = complexity;
                bestP = p;
                bestQ = q;
                bestError = error;
            }
        }
    }

    if (bestP == 0)
        return {};

    if (errorOut != nullptr)
        *errorOut = bestError;

    return std::to_string (bestP) + "/" + std::to_string (bestQ);
}

std::string ratioName (const std::string& ratio)
{
    static const std::map<std::string, std::string> names {
        { "1/1", "unison" },
        { "2/1", "octave" },
        { "3/2", "perfect 5th" },
        { "4/3", "perfect 4th" },
        { "5/4", "major 3rd" },
        { "6/5", "minor 3rd" },
        { "5/3", "major 6th" },
        { "8/5", "minor 6th" },
        { "9/8", "major whole tone" },
        { "10/9", "minor whole tone" },
        { "16/15", "diatonic semitone" },
        { "15/8", "major 7th" },
        { "9/5", "minor 7th" },
        { "16/9", "Pythagorean minor 7th" },
        { "7/4", "harmonic 7th" },
        { "7/6", "subminor 3rd" },
        { "9/7", "supermajor 3rd" },
        { "8/7", "septimal whole tone" },
        { "7/5", "septimal tritone" },
        { "10/7", "septimal tritone" },
        { "12/7", "supermajor 6th" },
        { "14/9", "subminor 6th" },
        { "11/9", "neutral 3rd" },
        { "12/11", "neutral 2nd" },
        { "11/8", "undecimal superfourth" },
        { "16/11", "undecimal subfifth" },
        { "11/6", "neutral 7th" },
        { "18/11", "neutral 6th" },
        { "13/8", "tridecimal neutral 6th" },
        { "13/12", "tridecimal neutral 2nd" },
        { "45/32", "augmented 4th" },
        { "64/45", "diminished 5th" },
    };

    if (const auto it = names.find (ratio); it != names.end())
        return it->second;

    return {};
}
} // namespace cv
