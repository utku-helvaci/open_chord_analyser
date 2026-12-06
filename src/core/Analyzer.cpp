#include "Analyzer.h"

#include "Edo.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cv
{
namespace
{
    constexpr double slashPenalty = 1.5;
    constexpr int maxChordPitchClasses = 7;

    const char* const intervalNames12[12] { "unison",     "minor 2nd", "major 2nd",   "minor 3rd", "major 3rd", "perfect 4th",
                                            "tritone",    "perfect 5th", "minor 6th", "major 6th", "minor 7th", "major 7th" };

    /** Free tuning: read an interval as the nearest 12-TET interval plus an up/down mark, or as a
        neutral ("mid") 2nd/3rd/6th/7th when it sits right between minor and major. */
    ToneOptions freeToneOptions (double cents, double tolerance)
    {
        const double c = floorModD (cents, 1200.0);
        static constexpr double neutralCentre[4] { 150.0, 350.0, 850.0, 1050.0 };
        static constexpr int neutralKey[4] { 3, 7, 17, 21 };

        for (int i = 0; i < 4; ++i)
            if (std::abs (c - neutralCentre[i]) <= 12.0)
                return { { neutralKey[i], 0 } };

        const int nearest = (int) std::lround (c / 100.0);
        const double deviation = c - 100.0 * nearest;
        const int semitones = floorMod (nearest, 12);

        if (std::abs (deviation) <= tolerance)
            return { { 2 * semitones, 0 } };

        const int dir = deviation > 0 ? 1 : -1;
        ToneOptions options { { 2 * semitones, dir } };

        if (std::abs (deviation) > 40.0) // nearly a quarter tone: could belong to either neighbour
            options.push_back ({ 2 * floorMod (nearest + dir, 12), -dir });

        return options;
    }

    ToneOptions edoToneOptions (const Edo& edo, int steps, std::vector<IntervalSpelling>& spellingsOut)
    {
        ToneOptions options;

        for (const auto& s : edo.spellInterval (steps))
        {
            const int key = 2 * semitonesOf (s.base) + (s.mid ? 1 : 0);

            if (std::none_of (options.begin(), options.end(), [key] (const ToneOption& o) { return o.key == key; }))
            {
                options.push_back ({ key, s.mid ? 0 : s.ups });
                spellingsOut.push_back (s);
            }
        }

        return options;
    }

    std::string keyLabel (const ToneOption& o)
    {
        static const char* labels[24] { "R", "", "b2", "2", "2", "", "b3", "3", "3", "", "4", "",
                                        "b5", "", "5", "", "b6", "6", "6", "", "b7", "7", "7", "" };
        const std::string mark = o.key % 2 != 0 ? std::string ("~") : upsText (o.mod);
        return mark + labels[o.key];
    }

    /** Conventional chord-root spelling: Db Eb F# Ab Bb, but C#m, G#m, D#dim, A#dim. */
    Spelling autoRootSpelling (int pc, Family family)
    {
        const bool minorish = family == Family::minor || family == Family::diminished;
        const bool dim = family == Family::diminished;

        switch (floorMod (pc, 12))
        {
            case 1:  return minorish ? Spelling { 0, 1, 0 } : Spelling { 1, -1, 0 };
            case 3:  return dim ? Spelling { 1, 1, 0 } : Spelling { 2, -1, 0 };
            case 6:  return { 3, 1, 0 };
            case 8:  return minorish ? Spelling { 4, 1, 0 } : Spelling { 5, -1, 0 };
            case 10: return dim ? Spelling { 5, 1, 0 } : Spelling { 6, -1, 0 };
            default: return simpleSpelling (pc, false);
        }
    }

    std::string stripMarks (std::string label)
    {
        while (! label.empty() && (label.front() == '^' || label.front() == 'v' || label.front() == '~'))
            label.erase (label.begin());

        return label;
    }

    std::string joinNumbers (const std::vector<long>& values)
    {
        std::string text;

        for (size_t i = 0; i < values.size(); ++i)
            text += (i > 0 ? " " : "") + std::to_string (values[i]);

        return text;
    }

    struct RootCandidate
    {
        int root = 0;
        RootedName name;
        double score = 0.0;
        std::vector<int> toneOfPc;                          // pitch class -> tone index
        std::vector<std::vector<IntervalSpelling>> spellings; // EDO: per tone, aligned with its options
    };

    struct SpellContext
    {
        const RootCandidate* candidate = nullptr;
        Spelling root;
    };
} // namespace

Spelling defaultSpelling (int pitchClass, AccidentalPref pref)
{
    if (pref == AccidentalPref::sharps)
        return simpleSpelling (pitchClass, false);

    if (pref == AccidentalPref::flats)
        return simpleSpelling (pitchClass, true);

    const int pc = floorMod (pitchClass, 12);
    return simpleSpelling (pc, pc == 3 || pc == 8 || pc == 10);
}

std::string noteName12 (int midiNote, AccidentalPref pref)
{
    const auto s = defaultSpelling (midiNote, pref);
    const int nominal = naturalPitchClass[(size_t) s.letter] + s.accidental;
    return toString (s) + std::to_string (floorDiv (midiNote - nominal, 12) - 1);
}

Analysis analyze (std::vector<NoteInput> notes, const AnalysisOptions& opt)
{
    Analysis a;

    notes.erase (std::remove_if (notes.begin(), notes.end(), [] (const NoteInput& n) { return ! std::isfinite (n.cents); }),
                 notes.end());

    if (notes.empty())
        return a;

    std::stable_sort (notes.begin(), notes.end(), [] (const NoteInput& x, const NoteInput& y) {
        return x.cents < y.cents || (x.cents == y.cents && x.midiNote < y.midiNote);
    });

    //==============================================================================
    // How to read the pitches
    TuningKind kind = opt.tuning;
    const int edoSize = std::clamp (opt.edo, 1, 999);
    const double reference = opt.edoReferenceCents;

    if (kind == TuningKind::edo && edoSize == 12 && std::abs (reference - 100.0 * std::round (reference / 100.0)) < 0.5)
        kind = TuningKind::twelveTet;

    const Edo edo (kind == TuningKind::edo ? edoSize : 12);
    const double stepCents = kind == TuningKind::edo ? edo.stepCents() : 100.0;

    auto offGrid = [&] (double cents) {
        if (kind == TuningKind::twelveTet)
            return std::abs (cents - 100.0 * std::round (cents / 100.0)) > 1.0;

        const double x = (cents - reference) / stepCents;
        return std::abs (x - std::round (x)) * stepCents > 1.0;
    };

    // Pitch-bent notes (or anything off the grid) are analysed as freely tuned pitches.
    if (kind != TuningKind::free
        && std::any_of (notes.begin(), notes.end(), [&] (const NoteInput& n) { return offGrid (n.cents); }))
        kind = TuningKind::free;

    a.tuning = kind;
    a.edo = kind == TuningKind::edo ? edoSize : 12;

    //==============================================================================
    // Steps and pitch classes
    std::vector<int> stepOf (notes.size());
    std::vector<int> pcOf (notes.size());

    for (size_t i = 0; i < notes.size(); ++i)
    {
        const double c = notes[i].cents;
        double pcCents = 0.0;

        if (kind == TuningKind::edo)
        {
            stepOf[i] = (int) std::lround ((c - reference) / stepCents);
            pcCents = floorMod (stepOf[i], edoSize) * stepCents;
        }
        else
        {
            stepOf[i] = (int) std::lround (c / 100.0);
            pcCents = kind == TuningKind::twelveTet ? 100.0 * floorMod (stepOf[i], 12) : floorModD (c, 1200.0);
        }

        const double sameThreshold = kind == TuningKind::free ? 6.0 : 0.01;
        int found = -1;

        for (size_t p = 0; p < a.pitchClassCents.size() && found < 0; ++p)
        {
            const double d = std::abs (a.pitchClassCents[p] - pcCents);

            if (std::min (d, 1200.0 - d) < sameThreshold)
                found = (int) p;
        }

        if (found < 0)
        {
            found = (int) a.pitchClassCents.size();
            a.pitchClassCents.push_back (pcCents);
        }

        pcOf[i] = found;
    }

    const int numPcs = (int) a.pitchClassCents.size();
    a.pitchClassLabels.assign ((size_t) numPcs, {});

    auto pc12 = [&] (int p) { return floorMod ((int) std::lround (a.pitchClassCents[(size_t) p] / 100.0), 12); };
    auto pcStep = [&] (int p) { return (int) std::lround (a.pitchClassCents[(size_t) p] / stepCents); };

    for (int p = 0; p < numPcs; ++p)
        if (std::find (a.pitchClasses12.begin(), a.pitchClasses12.end(), pc12 (p)) == a.pitchClasses12.end())
            a.pitchClasses12.push_back (pc12 (p));

    // Free tuning: how far each pitch class is from 12-TET, and its up/down mark
    auto deviationOf = [&] (int p) {
        return kind == TuningKind::free ? a.pitchClassCents[(size_t) p] - 100.0 * std::round (a.pitchClassCents[(size_t) p] / 100.0)
                                        : 0.0;
    };

    auto markOf = [&] (int p) {
        const double d = deviationOf (p);
        return std::abs (d) > opt.tolerance ? (d > 0 ? 1 : -1) : 0;
    };

    //==============================================================================
    // Spelling
    const bool preferFlats = opt.accidentals == AccidentalPref::flats;

    auto spell = [&] (int p, const SpellContext* ctx) -> Spelling {
        if (kind == TuningKind::edo)
        {
            // Spell chord tones from the root by interval, so names agree with the chord's degrees
            if (ctx != nullptr && ctx->candidate != nullptr)
            {
                const auto& cand = *ctx->candidate;

                if (p == cand.root)
                    return ctx->root;

                const auto tone = (size_t) cand.toneOfPc[(size_t) p];
                const int option = tone < cand.name.option.size() ? cand.name.option[tone] : 0;

                if (tone < cand.spellings.size() && option < (int) cand.spellings[tone].size())
                {
                    const auto s = edo.spellFrom (ctx->root, cand.spellings[tone][(size_t) option]);

                    if (std::abs (s.accidental) <= 2)
                        return s;
                }
            }

            return edo.spellNote (pcStep (p), opt.accidentals);
        }

        const int pc = pc12 (p);
        Spelling s;

        if (opt.accidentals != AccidentalPref::automatic)
        {
            s = simpleSpelling (pc, preferFlats);
        }
        else if (ctx != nullptr && ctx->candidate != nullptr)
        {
            const auto& cand = *ctx->candidate;
            const bool flatty = ctx->root.accidental < 0 || pitchClassOf (ctx->root) == 5;

            if (p == cand.root)
            {
                s = ctx->root;
            }
            else
            {
                const int tone = cand.toneOfPc[(size_t) p];
                const int degree = cand.name.degree[(size_t) tone];
                s = degree > 0 ? spellAbove (ctx->root, degree, floorMod (pc - pitchClassOf (ctx->root), 12))
                               : simpleSpelling (pc, flatty);

                // No double accidentals, and no Cb/Fb/E#/B# - readable beats pedantic here
                const bool whiteKeyEnharmonic = s.accidental != 0 && naturalPitchClass[(size_t) s.letter] % 12 != pc
                                                && (pc == 0 || pc == 4 || pc == 5 || pc == 11);

                if (std::abs (s.accidental) > 1 || whiteKeyEnharmonic)
                    s = simpleSpelling (pc, flatty);
            }
        }
        else
        {
            s = defaultSpelling (pc, opt.accidentals);
        }

        s.ups = markOf (p);
        return s;
    };

    auto noteText = [&] (size_t i, Spelling s) {
        int octave = 0;

        if (kind == TuningKind::edo)
        {
            octave = 4 + floorDiv (stepOf[i] - edo.nominal (s), edoSize);
        }
        else
        {
            s.ups = 0; // free tuning shows the exact deviation in cents instead
            const int nominal = naturalPitchClass[(size_t) s.letter] + s.accidental;
            octave = floorDiv (stepOf[i] - nominal, 12) - 1;
        }

        std::string text = toString (s) + std::to_string (octave);

        if (kind == TuningKind::free)
        {
            const double deviation = notes[i].cents - 100.0 * stepOf[i];

            if (std::abs (deviation) >= 0.5)
                text += " " + formatCents (deviation);
        }

        return text;
    };

    auto fillNotes = [&] (const SpellContext* ctx) {
        for (size_t i = 0; i < notes.size(); ++i)
        {
            AnalyzedNote n;
            n.input = notes[i];
            n.pitchClass = pcOf[i];
            n.name = noteText (i, spell (pcOf[i], ctx));
            n.label = a.pitchClassLabels[(size_t) pcOf[i]];
            n.deviation = kind == TuningKind::free ? notes[i].cents - 100.0 * stepOf[i] : 0.0;
            n.isRoot = pcOf[i] == a.rootPitchClass;
            n.isBass = i == 0;
            a.notes.push_back (std::move (n));
        }
    };

    // Interval options between two pitch classes
    auto toneOptions = [&] (int root, int q, std::vector<IntervalSpelling>& spellings) -> ToneOptions {
        if (q == root)
        {
            spellings.push_back ({});
            return { { 0, 0 } };
        }

        switch (kind)
        {
            case TuningKind::twelveTet:
                spellings.push_back ({});
                return { { 2 * floorMod (pcStep (q) - pcStep (root), 12), 0 } };

            case TuningKind::edo:
                return edoToneOptions (edo, pcStep (q) - pcStep (root), spellings);

            case TuningKind::free:
                break;
        }

        auto options = freeToneOptions (a.pitchClassCents[(size_t) q] - a.pitchClassCents[(size_t) root], opt.tolerance);
        spellings.assign (options.size(), {});
        return options;
    };

    const int bass = pcOf[0];

    // Close-position cents of every pitch class above the bass
    auto closePosition = [&] {
        std::vector<double> close;

        for (int p = 0; p < numPcs; ++p)
            close.push_back (floorModD (a.pitchClassCents[(size_t) p] - a.pitchClassCents[(size_t) bass], 1200.0));

        std::sort (close.begin(), close.end());
        return close;
    };

    //==============================================================================
    if (numPcs == 1)
    {
        a.kind = Analysis::Kind::note;
        a.rootPitchClass = bass;
        a.root12 = pc12 (bass);
        a.pitchClassLabels[(size_t) bass] = "R";
        fillNotes (nullptr);
        a.symbol = a.notes.front().name;
        a.longName = notes.size() > 1 ? "octaves" : "single note";
        a.degrees = "R";
        return a;
    }

    if (numPcs == 2)
    {
        a.kind = Analysis::Kind::interval;
        const int upper = bass == 0 ? 1 : 0;
        a.rootPitchClass = bass;
        a.root12 = pc12 (bass);

        size_t upperNote = 0;

        while (pcOf[upperNote] != upper)
            ++upperNote;

        const double span = notes[upperNote].cents - notes[0].cents;
        const int octaves = (int) std::floor ((span + 1.0) / 1200.0);
        const double reduced = floorModD (a.pitchClassCents[(size_t) upper] - a.pitchClassCents[(size_t) bass], 1200.0);

        std::vector<IntervalSpelling> spellings;
        const auto options = toneOptions (bass, upper, spellings);
        a.pitchClassLabels[(size_t) bass] = "R";
        a.pitchClassLabels[(size_t) upper] = keyLabel (options.front());

        bool fifth = false;
        std::string name;

        if (kind == TuningKind::edo)
        {
            const auto& s = spellings.front();
            name = longName (s);
            a.intervalNames = shortName (s);
            a.sizes = std::to_string (floorMod (pcStep (upper) - pcStep (bass), edoSize)) + " steps of " + std::to_string (edoSize);
            fifth = s.base == BaseInterval::P5 && s.ups == 0 && ! s.mid;
        }
        else
        {
            const int nearest = (int) std::lround (reduced / 100.0);
            name = intervalNames12[floorMod (nearest, 12)];

            if (kind == TuningKind::free)
            {
                const double deviation = reduced - 100.0 * nearest;

                if (std::abs (deviation) >= 0.5)
                    name += " " + formatCents (deviation);

                a.sizes = std::to_string (std::lround (reduced)) + centSign;
            }
            else
            {
                a.sizes = std::to_string (floorMod (nearest, 12)) + " semitones";
            }

            fifth = floorMod (nearest, 12) == 7 && std::abs (reduced - 700.0) <= (kind == TuningKind::free ? opt.tolerance : 0.5);
        }

        if (octaves > 0)
            name += " + " + std::to_string (octaves) + (octaves == 1 ? " octave" : " octaves");

        a.longName = name;
        a.family = fifth ? Family::power : Family::none;

        SpellContext ctx;
        RootCandidate fake;
        fake.root = bass;
        fake.toneOfPc.assign ((size_t) numPcs, 0);
        fake.toneOfPc[(size_t) upper] = 1;
        fake.name.degree = { 1, 0 };
        fake.name.option = { 0, 0 };
        fake.spellings = { { IntervalSpelling {} }, spellings };

        const Spelling lowSpelling = spell (bass, nullptr);
        Spelling plainLow = lowSpelling;

        if (kind != TuningKind::edo)
            plainLow.ups = 0; // free tuning marks are per note, not relative to the lower note
        ctx.candidate = &fake;
        ctx.root = plainLow;

        // 12-TET: spell the upper note as the right letter for the interval (C–E, not C–Fb)
        static constexpr int degreeForSemitones[12] { 1, 2, 2, 3, 3, 4, 4, 5, 6, 6, 7, 7 };
        fake.name.degree[1] = degreeForSemitones[floorMod ((int) std::lround (reduced / 100.0), 12)];
        const Spelling highSpelling = spell (upper, &ctx);

        a.symbol = fifth ? toString (lowSpelling) + "5" : toString (lowSpelling) + enDash + toString (highSpelling);
        a.degrees = "R " + a.pitchClassLabels[(size_t) upper];

        double error = 0.0;
        const auto ratio = approximateRatio (reduced, opt.jiTolerance, 15, &error);

        if (! ratio.empty())
        {
            a.ji.found = true;
            a.ji.text = ratio;
            a.ji.name = ratioName (ratio);
            a.ji.maxError = std::abs (error);
        }

        fillNotes (&ctx);
        return a;
    }

    if (numPcs > maxChordPitchClasses)
    {
        a.kind = Analysis::Kind::cluster;
        a.rootPitchClass = -1;
        a.symbol = std::to_string (numPcs) + "-note cluster";
        a.longName = "too many pitch classes to name as a chord";
        fillNotes (nullptr);
        return a;
    }

    //==============================================================================
    // Chords: try every pitch class as the root
    std::vector<RootCandidate> candidates;

    for (int r = 0; r < numPcs; ++r)
    {
        RootCandidate c;
        c.root = r;
        c.toneOfPc.assign ((size_t) numPcs, -1);

        std::vector<ToneOptions> tones;
        c.spellings.emplace_back();
        tones.push_back (toneOptions (r, r, c.spellings.back()));
        c.toneOfPc[(size_t) r] = 0;

        for (int q = 0; q < numPcs; ++q)
        {
            if (q == r)
                continue;

            c.spellings.emplace_back();
            tones.push_back (toneOptions (r, q, c.spellings.back()));
            c.toneOfPc[(size_t) q] = (int) tones.size() - 1;
        }

        c.name = nameRooted (tones, { opt.jazz });
        c.score = c.name.score + (r == bass ? 0.0 : slashPenalty);
        candidates.push_back (std::move (c));
    }

    std::stable_sort (candidates.begin(), candidates.end(),
                      [] (const RootCandidate& x, const RootCandidate& y) { return x.score < y.score; });

    auto rootSpelling = [&] (const RootCandidate& c) {
        if (kind == TuningKind::edo)
            return edo.spellNote (pcStep (c.root), opt.accidentals);

        if (opt.accidentals == AccidentalPref::automatic)
            return autoRootSpelling (pc12 (c.root), c.name.family);

        return simpleSpelling (pc12 (c.root), preferFlats);
    };

    auto symbolFor = [&] (const RootCandidate& c, SpellContext& ctx) {
        ctx.candidate = &c;
        ctx.root = rootSpelling (c);

        Spelling shown = ctx.root;

        if (kind == TuningKind::free)
            shown.ups = markOf (c.root);

        std::string symbol = toString (shown) + c.name.suffix;

        if (c.root != bass)
            symbol += "/" + toString (spell (bass, &ctx));

        return symbol;
    };

    const auto& best = candidates.front();
    SpellContext ctx;
    a.kind = Analysis::Kind::chord;
    a.symbol = symbolFor (best, ctx);
    a.longName = best.name.longName;
    a.rootPitchClass = best.root;
    a.root12 = pc12 (best.root);
    a.family = best.name.family;
    a.seventhKey = best.name.seventhKey;
    a.hasSixth = best.name.hasSixth;

    for (int p = 0; p < numPcs; ++p)
        a.pitchClassLabels[(size_t) p] = best.name.label[(size_t) best.toneOfPc[(size_t) p]];

    if (best.root != bass)
    {
        const auto& bassLabel = a.pitchClassLabels[(size_t) bass];
        const auto plain = stripMarks (bassLabel);

        if (plain == "3" || plain == "b3")
            a.longName += ", 1st inversion";
        else if (plain == "5" || plain == "b5" || plain == "#5")
            a.longName += ", 2nd inversion";
        else if (plain == "7" || plain == "b7" || plain == "bb7")
            a.longName += ", 3rd inversion";
        else
            a.longName += ", " + bassLabel + " in the bass";
    }

    for (size_t i = 1; i < candidates.size() && a.alternatives.size() < 3; ++i)
    {
        SpellContext altContext;
        const auto symbol = symbolFor (candidates[i], altContext);

        if (symbol == a.symbol || candidates[i].score > best.score + 4.0)
            continue;

        if (std::any_of (a.alternatives.begin(), a.alternatives.end(), [&] (const Candidate& x) { return x.symbol == symbol; }))
            continue;

        a.alternatives.push_back ({ symbol, candidates[i].name.longName, candidates[i].score });
    }

    // Chord tones ordered by their distance above the root
    std::vector<int> byInterval ((size_t) numPcs);
    std::iota (byInterval.begin(), byInterval.end(), 0);

    auto above = [&] (int p) { return floorModD (a.pitchClassCents[(size_t) p] - a.pitchClassCents[(size_t) best.root], 1200.0); };
    std::sort (byInterval.begin(), byInterval.end(), [&] (int x, int y) { return above (x) < above (y); });

    std::vector<long> sizes;

    for (const int p : byInterval)
    {
        a.degrees += (a.degrees.empty() ? "" : " ") + a.pitchClassLabels[(size_t) p];

        if (kind == TuningKind::edo)
        {
            const int tone = best.toneOfPc[(size_t) p];
            const auto& spellingsForTone = best.spellings[(size_t) tone];
            const int option = best.name.option[(size_t) tone];

            if (option < (int) spellingsForTone.size())
                a.intervalNames += (a.intervalNames.empty() ? "" : " ") + shortName (spellingsForTone[(size_t) option]);

            sizes.push_back (std::lround (above (p) / stepCents));
        }
        else if (kind == TuningKind::twelveTet)
        {
            sizes.push_back (std::lround (above (p) / 100.0));
        }
        else
        {
            sizes.push_back (std::lround (above (p)));
        }
    }

    if (kind == TuningKind::edo)
        a.sizes = joinNumbers (sizes) + " steps of " + std::to_string (edoSize);
    else if (kind == TuningKind::twelveTet)
        a.sizes = joinNumbers (sizes) + " semitones";
    else
        a.sizes = joinNumbers (sizes) + centSign;

    a.ji = findJustChord (closePosition(), opt.jiTolerance);
    fillNotes (&ctx);
    return a;
}
} // namespace cv
