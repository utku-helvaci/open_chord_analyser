#include "Scala.h"

#include "Theory.h"

#include <cmath>
#include <cstdlib>
#include <limits>
#include <sstream>

namespace cv
{
namespace
{
    std::string trim (const std::string& s)
    {
        const auto begin = s.find_first_not_of (" \t\r\n");

        if (begin == std::string::npos)
            return {};

        const auto end = s.find_last_not_of (" \t\r\n");
        return s.substr (begin, end - begin + 1);
    }

    /** Non-comment lines (comments start with '!'). */
    std::vector<std::string> dataLines (const std::string& text)
    {
        std::vector<std::string> lines;
        std::istringstream stream (text);
        std::string line;

        while (std::getline (stream, line))
        {
            if (! line.empty() && line.back() == '\r')
                line.pop_back();

            if (! line.empty() && line.front() == '!')
                continue;

            lines.push_back (line);
        }

        return lines;
    }

    std::string firstToken (const std::string& line)
    {
        std::istringstream stream (line);
        std::string token;
        stream >> token;
        return token;
    }

    bool parseInt (const std::string& line, int& out)
    {
        const auto token = firstToken (line);

        if (token.empty())
            return false;

        char* end = nullptr;
        const long value = std::strtol (token.c_str(), &end, 10);

        if (end == token.c_str() || *end != '\0')
            return false;

        out = (int) value;
        return true;
    }

    /** A Scala pitch: "701.955" (cents, has a dot) or "3/2" / "2" (ratio). */
    bool parsePitch (const std::string& line, double& cents)
    {
        const auto token = firstToken (line);

        if (token.empty())
            return false;

        if (token.find ('.') != std::string::npos)
        {
            char* end = nullptr;
            cents = std::strtod (token.c_str(), &end);
            return end != token.c_str();
        }

        const auto slash = token.find ('/');
        char* end = nullptr;
        const double numerator = std::strtod (token.substr (0, slash).c_str(), &end);
        double denominator = 1.0;

        if (slash != std::string::npos)
            denominator = std::strtod (token.substr (slash + 1).c_str(), nullptr);

        if (numerator <= 0.0 || denominator <= 0.0)
            return false;

        cents = 1200.0 * std::log2 (numerator / denominator);
        return true;
    }

    void setError (std::string* error, const std::string& message)
    {
        if (error != nullptr)
            *error = message;
    }
} // namespace

std::optional<ScalaScale> parseScala (const std::string& text, std::string* error)
{
    const auto lines = dataLines (text);

    if (lines.size() < 2)
    {
        setError (error, "Not a Scala file: missing description or note count");
        return std::nullopt;
    }

    ScalaScale scale;
    scale.description = trim (lines[0]);

    int count = 0;

    if (! parseInt (lines[1], count) || count < 1 || count > 4096)
    {
        setError (error, "Invalid note count in Scala file");
        return std::nullopt;
    }

    for (int i = 0; i < count; ++i)
    {
        const size_t index = 2 + (size_t) i;
        double cents = 0.0;

        if (index >= lines.size() || ! parsePitch (lines[index], cents))
        {
            setError (error, "Scala file has fewer valid pitches than declared");
            return std::nullopt;
        }

        scale.cents.push_back (cents);
    }

    if (scale.cents.back() <= 0.0)
    {
        setError (error, "Scala period must be larger than 1/1");
        return std::nullopt;
    }

    return scale;
}

std::optional<KeyboardMapping> parseKeyboardMapping (const std::string& text, std::string* error)
{
    auto lines = dataLines (text);

    // Skip blank lines in .kbm files (they carry no meaning there)
    std::vector<std::string> values;

    for (const auto& line : lines)
        if (! trim (line).empty())
            values.push_back (trim (line));

    if (values.size() < 7)
    {
        setError (error, "Keyboard mapping needs 7 header values");
        return std::nullopt;
    }

    KeyboardMapping map;

    if (! parseInt (values[0], map.mapSize) || ! parseInt (values[1], map.firstNote) || ! parseInt (values[2], map.lastNote)
        || ! parseInt (values[3], map.middleNote) || ! parseInt (values[4], map.referenceNote)
        || ! parseInt (values[6], map.octaveDegree))
    {
        setError (error, "Invalid number in keyboard mapping header");
        return std::nullopt;
    }

    map.referenceFrequency = std::strtod (firstToken (values[5]).c_str(), nullptr);

    if (map.mapSize < 0 || map.mapSize > 4096 || map.referenceFrequency <= 0.0)
    {
        setError (error, "Invalid map size or reference frequency");
        return std::nullopt;
    }

    for (int i = 0; i < map.mapSize; ++i)
    {
        const size_t index = 7 + (size_t) i;
        int degree = -1;

        if (index < values.size() && firstToken (values[index]) != "x")
            if (! parseInt (values[index], degree))
                degree = -1;

        map.mapping.push_back (degree);
    }

    return map;
}

double frequencyToMidiCents (double hz)
{
    return 6900.0 + 1200.0 * std::log2 (hz / 440.0);
}

TuningTable twelveTetTable()
{
    TuningTable table {};

    for (int i = 0; i < 128; ++i)
        table[(size_t) i] = 100.0 * i;

    return table;
}

TuningTable makeTuningTable (const ScalaScale& scale, const KeyboardMapping& map)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    TuningTable table = twelveTetTable();

    if (scale.cents.empty())
        return table;

    const int size = (int) scale.cents.size();
    const double period = scale.cents.back();

    auto degreeCents = [&] (int degree) {
        const int within = floorMod (degree, size);
        return (within == 0 ? 0.0 : scale.cents[(size_t) within - 1]) + floorDiv (degree, size) * period;
    };

    // Relative pitch (cents above the middle note) of each key, or NaN if unmapped
    auto relative = [&] (int key) {
        const int offset = key - map.middleNote;

        if (map.mapSize == 0)
            return degreeCents (offset);

        const int position = floorMod (offset, map.mapSize);
        const int periods = floorDiv (offset, map.mapSize);
        const int degree = position < (int) map.mapping.size() ? map.mapping[(size_t) position] : -1;

        if (degree < 0)
            return nan;

        const int octaveDegree = map.octaveDegree > 0 ? map.octaveDegree : size;
        return degreeCents (degree) + periods * degreeCents (octaveDegree);
    };

    double reference = relative (map.referenceNote);

    if (! std::isfinite (reference))
        reference = 0.0;

    const double referenceCents = frequencyToMidiCents (map.referenceFrequency);

    for (int key = 0; key < 128; ++key)
    {
        if (key < map.firstNote || key > map.lastNote)
            continue; // left in 12-TET

        const double rel = relative (key);
        table[(size_t) key] = std::isfinite (rel) ? rel - reference + referenceCents : nan;
    }

    return table;
}

int detectEdo (const TuningTable& table, double& stepNearestC4)
{
    double step = 0.0;
    int previous = -1;

    for (int key = 0; key < 128; ++key)
    {
        if (! std::isfinite (table[(size_t) key]))
            return 0;

        if (previous >= 0)
        {
            const double diff = table[(size_t) key] - table[(size_t) previous];

            if (step == 0.0)
                step = diff;
            else if (std::abs (diff - step) > 0.01)
                return 0;
        }

        previous = key;
    }

    if (step <= 0.0)
        return 0;

    const double divisions = 1200.0 / step;
    const int n = (int) std::lround (divisions);

    if (n < 1 || std::abs (divisions - n) > 1.0e-3)
        return 0;

    // The step closest to C4 (6000) is named C
    double best = table[0];

    for (const double cents : table)
        if (std::abs (cents - 6000.0) < std::abs (best - 6000.0))
            best = cents;

    // ...extended beyond the keyboard if the table doesn't reach C4
    best += std::round ((6000.0 - best) / step) * step;
    stepNearestC4 = best;
    return n;
}
} // namespace cv
