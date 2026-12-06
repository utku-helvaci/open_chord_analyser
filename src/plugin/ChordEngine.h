#pragma once

#include "NoteState.h"
#include "TuningProvider.h"
#include "core/Analyzer.h"
#include "core/Key.h"

#include <deque>
#include <string>
#include <vector>

namespace cv
{
struct EngineSettings
{
    int channel = 0; // 0 = all
    bool sustainPedal = true;
    bool latch = false;
    bool pitchBend = false;
    double bendRange = 2.0; // semitones, used when RPN 0 hasn't set one
    bool mpe = false;
    int keyMode = 0;          // 0 = automatic, else Key::index() + 1
    AnalysisOptions analysis; // naming options; the tuning fields come from the TuningProvider
};

struct SoundingNote
{
    int channel = 0; // 0..15
    int note = 60;
    int velocity = 100;
    double cents = 6000.0; // sounding pitch, MIDI-cents
    bool held = true;      // false = only kept by latch
};

/** Turns the live note state into what the UI shows. Message thread only. */
class ChordEngine
{
public:
    ChordEngine (const NoteState&, const TuningProvider&);

    void setSettings (const EngineSettings&);
    void invalidate() noexcept { dirty = true; }

    /** Polls the note state; returns true if anything visible changed. */
    bool update (double nowSeconds);

    const Analysis& analysis() const noexcept { return current; }
    const Analysis& lastChord() const noexcept { return last; } // last non-empty analysis
    const std::vector<SoundingNote>& notes() const noexcept { return shown; }
    bool onlyLatched() const noexcept { return latchedOnly; }

    struct HistoryEntry
    {
        std::string symbol;
        std::string roman;
    };

    const std::deque<HistoryEntry>& history() const noexcept { return historyEntries; }
    void clearHistory();

    bool hasKey() const noexcept;
    Key key() const noexcept;
    bool keyIsAutomatic() const noexcept { return settings.keyMode == 0; }
    const std::string& roman() const noexcept { return romanText; }

    uint32_t version() const noexcept { return versionCounter; }
    const EngineSettings& getSettings() const noexcept { return settings; }

private:
    double bendCents (int channel0) const;
    void collect (std::vector<SoundingNote>&, bool& anyStruck);
    void analyse();
    void updateRoman();
    bool usesKeys() const noexcept;

    const NoteState& state;
    const TuningProvider& tuning;
    EngineSettings settings;

    std::array<uint32_t, NoteState::numSlots> lastStrikes {};
    std::vector<SoundingNote> live, latched, shown;
    bool latchedOnly = false;
    bool formedByNoteOn = false; // the shown notes changed because a note was played (not released)

    Analysis current, last;
    KeyTracker keyTracker;
    std::string romanText;
    bool hadKey = false;
    Key lastKey;

    std::deque<HistoryEntry> historyEntries;
    std::string pendingSymbol;
    double pendingSince = 0.0;

    double lastTime = -1.0;
    uint32_t lastChanges = 0;
    bool dirty = true;
    uint32_t versionCounter = 0;
};
} // namespace cv
