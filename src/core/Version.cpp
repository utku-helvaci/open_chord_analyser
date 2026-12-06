#include "Version.h"

#include <cctype>
#include <vector>

namespace cv
{
namespace
{
    struct Parsed
    {
        std::vector<long> numbers;
        bool preRelease = false;
    };

    Parsed parse (const std::string& text)
    {
        Parsed parsed;
        size_t i = 0;

        while (i < text.size() && (std::isspace ((unsigned char) text[i]) || text[i] == 'v' || text[i] == 'V'))
            ++i;

        long current = 0;
        bool inNumber = false;

        for (; i < text.size(); ++i)
        {
            const char c = text[i];

            if (std::isdigit ((unsigned char) c))
            {
                current = current * 10 + (c - '0');
                inNumber = true;
            }
            else if (c == '.')
            {
                parsed.numbers.push_back (current);
                current = 0;
                inNumber = false;
            }
            else
            {
                parsed.preRelease = c == '-';
                break; // "-beta", "+build" or anything else ends the numeric part
            }
        }

        if (inNumber || ! parsed.numbers.empty())
            parsed.numbers.push_back (current);

        return parsed;
    }
} // namespace

int compareVersions (const std::string& a, const std::string& b)
{
    const auto x = parse (a), y = parse (b);
    const size_t count = x.numbers.size() > y.numbers.size() ? x.numbers.size() : y.numbers.size();

    for (size_t i = 0; i < count; ++i)
    {
        const long p = i < x.numbers.size() ? x.numbers[i] : 0;
        const long q = i < y.numbers.size() ? y.numbers[i] : 0;

        if (p != q)
            return p < q ? -1 : 1;
    }

    if (x.preRelease != y.preRelease)
        return x.preRelease ? -1 : 1;

    return 0;
}
} // namespace cv
