#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

/** Scala scale (.scl) and keyboard mapping (.kbm) files -> a 128-note tuning table. */
namespace cv
{
struct ScalaScale
{
    std::string description;
    std::vector<double> cents; // degrees 1..N in cents; the last one is the period (usually 1200)
};

struct KeyboardMapping
{
    int mapSize = 0;  // 0 = linear mapping (each key is the next scale degree)
    int firstNote = 0;
    int lastNote = 127;
    int middleNote = 60;    // key that plays scale degree 0
    int referenceNote = 60; // key tuned to referenceFrequency
    double referenceFrequency = 261.6255653005986;
    int octaveDegree = 0;      // degree that is the formal octave (0 = scale size)
    std::vector<int> mapping;  // per map position: scale degree, or -1 if unmapped ("x")
};

std::optional<ScalaScale> parseScala (const std::string& text, std::string* error = nullptr);
std::optional<KeyboardMapping> parseKeyboardMapping (const std::string& text, std::string* error = nullptr);

using TuningTable = std::array<double, 128>; // absolute pitch per MIDI note in MIDI-cents (6900 = 440 Hz); NaN = unmapped

TuningTable makeTuningTable (const ScalaScale&, const KeyboardMapping&);
TuningTable twelveTetTable();

double frequencyToMidiCents (double hz);

/** If the table is an equal division of the octave, returns its size N and the pitch (in
    MIDI-cents) of the step nearest to C4; otherwise returns 0. */
int detectEdo (const TuningTable&, double& stepNearestC4);
} // namespace cv
