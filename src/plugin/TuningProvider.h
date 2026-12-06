#pragma once

#include "core/Analyzer.h"
#include "core/Scala.h"

#include <juce_core/juce_core.h>

struct MTSClient;

namespace cv
{
enum class TuningMode
{
    twelveTet = 0,
    edo = 1,
    scala = 2,
    mts = 3
};

/** Maps MIDI keys to sounding pitches for the active tuning. Message thread only. */
class TuningProvider
{
public:
    void setMtsClient (MTSClient* client) noexcept { mts = client; }

    void configure (TuningMode, int edoDivisions, int edoReferenceKey, const juce::String& sclText,
                    const juce::String& sclName, const juce::String& kbmText, const juce::String& kbmName);

    /** MTS-ESP: re-reads the tuning table (it can change at any time). Cheap; call every frame. */
    void refresh();

    /** Sounding pitch of a key in MIDI-cents (6000 = C4); NaN if the key is unmapped. */
    double pitchOf (int note, int channel0) const;

    /** Fills the tuning-related fields of the analysis options. */
    void fillAnalysisOptions (AnalysisOptions&) const;

    TuningMode mode() const noexcept { return currentMode; }

    /** EDO in effect (configured, or detected from a Scala/MTS table); 0 if not an EDO. */
    int effectiveEdo() const noexcept;
    double effectiveEdoReference() const noexcept;
    int edoReferenceKey() const noexcept { return referenceKey; }

    /** The MIDI key whose pitch is closest to `cents` (used to audition clicked pitches). */
    int keyNearestPitch (double cents) const;

    bool mtsConnected() const;
    juce::String description() const;
    juce::String error() const { return lastError; }

private:
    TuningMode currentMode = TuningMode::twelveTet;
    int edo = 31, referenceKey = 60;
    TuningTable table = twelveTetTable();
    int tableEdo = 12;
    double tableEdoReference = 6000.0;
    juce::String scaleName, mapName, lastError;
    int scaleSize = 0;
    MTSClient* mts = nullptr;
};
} // namespace cv
