#include "Theory.h"

#include <cstdio>
#include <cstdlib>

namespace cv
{
int pitchClassOf (const Spelling& s) noexcept
{
    return floorMod (naturalPitchClass[(size_t) floorMod (s.letter, 7)] + s.accidental, 12);
}

std::string accidentalText (int accidental)
{
    std::string text;

    for (int i = 0; i < std::abs (accidental); ++i)
        text += accidental > 0 ? '#' : 'b';

    return text;
}

std::string upsText (int ups)
{
    std::string text;

    for (int i = 0; i < std::abs (ups); ++i)
        text += ups > 0 ? '^' : 'v';

    return text;
}

std::string toString (const Spelling& s)
{
    return upsText (s.ups) + letterNames[(size_t) floorMod (s.letter, 7)] + accidentalText (s.accidental);
}

Spelling simpleSpelling (int pitchClass, bool preferFlats) noexcept
{
    static constexpr int sharpLetter[12] { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    static constexpr int flatLetter[12] { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
    static constexpr bool isBlack[12] { false, true, false, true, false, false, true, false, true, false, true, false };

    const int pc = floorMod (pitchClass, 12);

    if (! isBlack[pc])
        return { sharpLetter[pc], 0, 0 };

    return preferFlats ? Spelling { flatLetter[pc], -1, 0 } : Spelling { sharpLetter[pc], 1, 0 };
}

Spelling spellAbove (const Spelling& root, int degreeNumber, int semitones) noexcept
{
    const int letter = floorMod (root.letter + degreeNumber - 1, 7);
    const int target = floorMod (pitchClassOf (root) + semitones, 12);
    const int accidental = floorMod (target - naturalPitchClass[(size_t) letter] + 6, 12) - 6;
    return { letter, accidental, 0 };
}

std::string formatCents (double cents, bool withSign)
{
    const long rounded = std::lround (cents);
    std::string text;

    if (withSign)
        text = rounded > 0 ? "+" : (rounded < 0 ? minusSign : "");
    else if (rounded < 0)
        text = minusSign;

    return text + std::to_string (std::labs (rounded)) + centSign;
}

std::string formatNumber (double value, int maxDecimals)
{
    char buffer[64];
    std::snprintf (buffer, sizeof (buffer), "%.*f", maxDecimals, value);
    std::string text (buffer);

    if (text.find ('.') != std::string::npos)
    {
        while (! text.empty() && text.back() == '0')
            text.pop_back();

        if (! text.empty() && text.back() == '.')
            text.pop_back();
    }

    return text == "-0" ? "0" : text;
}
} // namespace cv
