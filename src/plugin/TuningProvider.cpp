#include "TuningProvider.h"

#if CHORDVIEW_HAS_MTS_ESP
    #include <libMTSClient.h>
#endif

#include <cmath>

namespace cv
{
void TuningProvider::configure (TuningMode mode, int edoDivisions, int edoRefKey, const juce::String& sclText,
                                const juce::String& sclName, const juce::String& kbmText, const juce::String& kbmName)
{
    currentMode = mode;
    edo = juce::jlimit (5, 99, edoDivisions);
    referenceKey = juce::jlimit (0, 127, edoRefKey);
    lastError.clear();
    scaleName.clear();
    mapName.clear();
    scaleSize = 0;
    table = twelveTetTable();
    tableEdo = 12;
    tableEdoReference = 6000.0;

    if (mode == TuningMode::scala)
    {
        if (sclText.isEmpty())
        {
            lastError = "No Scala file loaded";
            return;
        }

        std::string error;
        const auto scale = parseScala (sclText.toStdString(), &error);

        if (! scale)
        {
            lastError = juce::String (error);
            return;
        }

        KeyboardMapping mapping;

        if (kbmText.isNotEmpty())
        {
            if (const auto parsed = parseKeyboardMapping (kbmText.toStdString(), &error))
            {
                mapping = *parsed;
                mapName = kbmName;
            }
            else
            {
                lastError = "Keyboard mapping ignored: " + juce::String (error);
            }
        }

        table = makeTuningTable (*scale, mapping);
        scaleSize = (int) scale->cents.size();
        scaleName = scale->description.empty() ? sclName : juce::String (scale->description);
        tableEdo = detectEdo (table, tableEdoReference);
    }

    refresh();
}

void TuningProvider::refresh()
{
#if CHORDVIEW_HAS_MTS_ESP
    if (currentMode != TuningMode::mts || mts == nullptr)
        return;

    for (int note = 0; note < 128; ++note)
        table[(size_t) note] = frequencyToMidiCents (MTS_NoteToFrequency (mts, (char) note, -1));

    tableEdo = detectEdo (table, tableEdoReference);
    scaleName = juce::String::fromUTF8 (MTS_GetScaleName (mts));
#endif
}

double TuningProvider::pitchOf (int note, int channel0) const
{
    switch (currentMode)
    {
        case TuningMode::twelveTet:
            return 100.0 * note;

        case TuningMode::edo:
            return 6000.0 + (note - referenceKey) * 1200.0 / edo;

        case TuningMode::scala:
            return table[(size_t) juce::jlimit (0, 127, note)];

        case TuningMode::mts:
#if CHORDVIEW_HAS_MTS_ESP
            if (mts != nullptr)
                return frequencyToMidiCents (MTS_NoteToFrequency (mts, (char) note, (signed char) channel0));
#endif
            juce::ignoreUnused (channel0);
            return 100.0 * note;
    }

    return 100.0 * note;
}

int TuningProvider::effectiveEdo() const noexcept
{
    switch (currentMode)
    {
        case TuningMode::twelveTet: return 12;
        case TuningMode::edo:       return edo;
        case TuningMode::scala:
        case TuningMode::mts:       return tableEdo;
    }

    return 0;
}

double TuningProvider::effectiveEdoReference() const noexcept
{
    return currentMode == TuningMode::scala || currentMode == TuningMode::mts ? tableEdoReference : 6000.0;
}

void TuningProvider::fillAnalysisOptions (AnalysisOptions& options) const
{
    const int n = effectiveEdo();

    if (n == 12 && currentMode == TuningMode::twelveTet)
    {
        options.tuning = TuningKind::twelveTet;
    }
    else if (n > 0)
    {
        options.tuning = TuningKind::edo;
        options.edo = n;
        options.edoReferenceCents = effectiveEdoReference();
    }
    else
    {
        options.tuning = TuningKind::free;
    }
}

int TuningProvider::keyNearestPitch (double cents) const
{
    int best = -1;
    double bestDistance = 1.0e18;

    for (int note = 0; note < 128; ++note)
    {
        const double pitch = pitchOf (note, 0);

        if (std::isfinite (pitch) && std::abs (pitch - cents) < bestDistance)
        {
            bestDistance = std::abs (pitch - cents);
            best = note;
        }
    }

    return best;
}

bool TuningProvider::mtsConnected() const
{
#if CHORDVIEW_HAS_MTS_ESP
    return mts != nullptr && (MTS_HasMaster (mts) || MTS_HasReceivedMTSSysEx (mts));
#else
    return false;
#endif
}

juce::String TuningProvider::description() const
{
    switch (currentMode)
    {
        case TuningMode::twelveTet:
            return "12-TET";

        case TuningMode::edo:
            return juce::String (edo) + "-EDO, key " + juce::String (referenceKey) + " = C4";

        case TuningMode::scala:
        {
            if (lastError.isNotEmpty() && scaleSize == 0)
                return "Scala: " + lastError;

            auto text = "Scala: " + (scaleName.isNotEmpty() ? scaleName : juce::String ("untitled")) + " ("
                        + juce::String (scaleSize) + " notes"
                        + (tableEdo > 0 ? ", " + juce::String (tableEdo) + "-EDO" : juce::String()) + ")";

            if (mapName.isNotEmpty())
                text += ", map " + mapName;

            return text;
        }

        case TuningMode::mts:
        {
#if CHORDVIEW_HAS_MTS_ESP
            if (! mtsConnected())
                return "MTS-ESP: no master connected (12-TET)";

            return "MTS-ESP: " + (scaleName.isNotEmpty() ? scaleName : juce::String ("connected"))
                   + (tableEdo > 0 ? " (" + juce::String (tableEdo) + "-EDO)" : juce::String());
#else
            return "MTS-ESP support not built";
#endif
        }
    }

    return {};
}
} // namespace cv
