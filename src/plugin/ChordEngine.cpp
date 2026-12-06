#include "ChordEngine.h"

#include <algorithm>
#include <cmath>

namespace cv
{
namespace
{
    bool sameNotes (const std::vector<SoundingNote>& a, const std::vector<SoundingNote>& b)
    {
        if (a.size() != b.size())
            return false;

        for (size_t i = 0; i < a.size(); ++i)
        {
            if (a[i].channel != b[i].channel || a[i].note != b[i].note || a[i].held != b[i].held
                || std::abs (a[i].cents - b[i].cents) > 0.05)
                return false;
        }

        return true;
    }
} // namespace

ChordEngine::ChordEngine (const NoteState& s, const TuningProvider& t)
    : state (s), tuning (t)
{
    for (size_t i = 0; i < lastStrikes.size(); ++i)
        lastStrikes[i] = state.strikes[i].load (std::memory_order_relaxed);
}

void ChordEngine::setSettings (const EngineSettings& newSettings)
{
    if (newSettings.latch != settings.latch)
        latched.clear();

    settings = newSettings;
    dirty = true;
}

void ChordEngine::clearHistory()
{
    historyEntries.clear();
    pendingSymbol.clear();
    ++versionCounter;
}

bool ChordEngine::usesKeys() const noexcept
{
    return tuning.effectiveEdo() == 12;
}

bool ChordEngine::hasKey() const noexcept
{
    return settings.keyMode != 0 || (usesKeys() && keyTracker.hasKey());
}

Key ChordEngine::key() const noexcept
{
    return settings.keyMode != 0 ? Key::fromIndex (settings.keyMode - 1) : keyTracker.key();
}

double ChordEngine::bendCents (int channel0) const
{
    if (! settings.pitchBend)
        return 0.0;

    // MPE zones: from configuration messages, or the whole lower zone if MPE is switched on
    int lowerMembers = state.mpeLowerMembers.load (std::memory_order_relaxed);
    const int upperMembers = state.mpeUpperMembers.load (std::memory_order_relaxed);

    if (settings.mpe && lowerMembers == 0 && upperMembers == 0)
        lowerMembers = 15;

    const bool mpeActive = lowerMembers > 0 || upperMembers > 0;
    int manager = -1;

    if (lowerMembers > 0 && channel0 >= 1 && channel0 <= lowerMembers)
        manager = 0;
    else if (upperMembers > 0 && channel0 <= 14 && channel0 >= 15 - upperMembers)
        manager = 15;

    auto range = [&] (int ch) {
        const float rpn = state.rpnBendRange[(size_t) ch].load (std::memory_order_relaxed);

        if (rpn >= 0.0f)
            return (double) rpn;

        if (mpeActive && (ch == 0 || ch == 15))
            return 2.0;

        if (mpeActive)
            return 48.0;

        return settings.bendRange;
    };

    auto bend = [&] (int ch) {
        return state.pitchBend[(size_t) ch].load (std::memory_order_relaxed) / 8192.0 * range (ch) * 100.0;
    };

    double cents = bend (channel0);

    if (manager >= 0 && manager != channel0)
        cents += bend (manager); // a zone's manager-channel bend moves all its notes

    return cents;
}

void ChordEngine::collect (std::vector<SoundingNote>& out, bool& anyStruck)
{
    out.clear();
    anyStruck = false;

    for (int ch = 0; ch < NoteState::numChannels; ++ch)
    {
        const bool channelSelected = settings.channel == 0 || settings.channel == ch + 1;
        const double bend = channelSelected ? bendCents (ch) : 0.0;

        for (int note = 0; note < NoteState::numNotes; ++note)
        {
            const auto slot = (size_t) NoteState::slot (ch, note);
            const auto strikes = state.strikes[slot].load (std::memory_order_relaxed);
            const bool struck = strikes != lastStrikes[slot];
            lastStrikes[slot] = strikes;

            if (! channelSelected)
                continue;

            const int velocity = state.velocity[slot].load (std::memory_order_relaxed);
            const bool sounding = velocity > 0 || (settings.sustainPedal && state.sustained[slot].load (std::memory_order_relaxed) != 0);

            // A note that started and ended between two frames still counts for this frame.
            if (! sounding && ! struck)
                continue;

            anyStruck = anyStruck || struck;
            const double pitch = tuning.pitchOf (note, ch);

            if (! std::isfinite (pitch))
                continue;

            out.push_back ({ ch, note, velocity > 0 ? velocity : 64, pitch + bend, true });
        }
    }
}

bool ChordEngine::update (double now)
{
    const double dt = lastTime < 0.0 ? 0.0 : std::clamp (now - lastTime, 0.0, 0.5);
    lastTime = now;
    bool changed = false;

    const auto changes = state.changes.load (std::memory_order_relaxed);

    if (changes != lastChanges || dirty || tuning.mode() == TuningMode::mts)
    {
        lastChanges = changes;
        bool anyStruck = false;
        collect (live, anyStruck);

        std::vector<SoundingNote> next;

        if (settings.latch)
        {
            if (anyStruck)
                latched = live;

            for (auto& n : latched)
            {
                const auto it = std::find_if (live.begin(), live.end(), [&] (const SoundingNote& l) {
                    return l.channel == n.channel && l.note == n.note;
                });

                n.held = it != live.end();

                if (it != live.end())
                    n.cents = it->cents;
            }

            next = latched;
        }
        else
        {
            next = live;
        }

        if (dirty || ! sameNotes (next, shown))
        {
            shown = std::move (next);
            latchedOnly = ! shown.empty() && std::none_of (shown.begin(), shown.end(), [] (const SoundingNote& n) { return n.held; });
            formedByNoteOn = anyStruck || (formedByNoteOn && dirty);
            analyse();
            changed = true;
        }

        if (anyStruck && usesKeys())
        {
            for (const auto& n : live)
                keyTracker.addOnset ((int) std::lround (n.cents / 100.0), 0.15);
        }

        dirty = false;
    }

    // Key tracking (12-TET): weight each sounding pitch class by time
    if (usesKeys() && dt > 0.0)
    {
        std::array<double, 12> sounding {};

        for (const auto& n : live)
            sounding[(size_t) floorMod ((int) std::lround (n.cents / 100.0), 12)] = 1.0;

        keyTracker.update (sounding, dt);
    }

    const bool keyNow = hasKey();

    if (keyNow != hadKey || (keyNow && key() != lastKey))
    {
        hadKey = keyNow;
        lastKey = key();
        updateRoman();
        changed = true;
    }

    // History: a chord is recorded once it has been stable for a moment - only chords that were
    // played, not the leftovers while letting go of one
    const std::string candidate = formedByNoteOn && current.kind == Analysis::Kind::chord ? current.symbol : std::string();

    if (candidate != pendingSymbol)
    {
        pendingSymbol = candidate;
        pendingSince = now;
    }
    else if (! candidate.empty() && now - pendingSince >= 0.12
             && (historyEntries.empty() || historyEntries.back().symbol != candidate))
    {
        historyEntries.push_back ({ candidate, romanText });

        while (historyEntries.size() > 24)
            historyEntries.pop_front();

        changed = true;
    }

    if (changed)
        ++versionCounter;

    return changed;
}

void ChordEngine::analyse()
{
    std::vector<NoteInput> input;
    input.reserve (shown.size());

    for (const auto& n : shown)
        input.push_back ({ n.cents, n.note, n.channel + 1, n.velocity });

    AnalysisOptions options = settings.analysis;
    tuning.fillAnalysisOptions (options);
    current = cv::analyze (std::move (input), options);

    if (current.kind != Analysis::Kind::empty)
        last = current;

    updateRoman();
}

void ChordEngine::updateRoman()
{
    romanText.clear();

    if (! hasKey() || current.tuning != TuningKind::twelveTet)
        return;

    if (current.kind == Analysis::Kind::chord || (current.kind == Analysis::Kind::interval && current.family == Family::power))
        romanText = romanNumeral (key(), current.root12, current.family, current.seventhKey, current.hasSixth,
                                  current.pitchClasses12);
}
} // namespace cv
