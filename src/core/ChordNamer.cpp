#include "ChordNamer.h"

#include <array>
#include <cstdlib>

namespace cv
{
namespace
{
    constexpr int keyCount = 24;

    // Jazz glyphs (UTF-8)
    const std::string triangle = "\xCE\x94"; // Δ
    const std::string degreeSign = "\xC2\xB0"; // °
    const std::string halfDim = "\xC3\xB8";  // ø
    const std::string jazzMinus = "\xE2\x88\x92"; // −

    std::string modText (int mod)
    {
        std::string text;

        for (int i = 0; i < std::abs (mod); ++i)
            text += mod > 0 ? '^' : 'v';

        return text;
    }

    std::string joined (const std::vector<std::string>& items, const std::string& separator)
    {
        std::string out;

        for (size_t i = 0; i < items.size(); ++i)
            out += (i > 0 ? separator : std::string()) + items[i];

        return out;
    }

    std::string ordinal (int n)
    {
        return std::to_string (n) + "th";
    }

    class Evaluation
    {
    public:
        Evaluation (const std::vector<ToneOptions>& t, const std::vector<int>& c, const NamerOptions& o)
            : tones (t), choice (c), opts (o)
        {
            occupant.fill (-1);
            result.option = choice;
            result.degree.assign (tones.size(), 0);
            result.semitones.assign (tones.size(), 0);
            result.label.assign (tones.size(), {});

            for (size_t i = 0; i < tones.size(); ++i)
            {
                const auto& opt = option (i);
                result.semitones[i] = opt.key / 2;
                auto& slot = occupant[(size_t) opt.key];

                if (slot < 0)
                {
                    slot = (int) i;
                    ++distinctKeys;
                }
                else
                {
                    extras.push_back ((int) i);
                }
            }
        }

        RootedName run();

    private:
        const ToneOption& option (size_t tone) const { return tones[tone][(size_t) choice[tone]]; }
        bool has (int key) const { return occupant[(size_t) key] >= 0; }
        bool isFree (int key) const { return has (key) && ! used[(size_t) key]; }
        int modOf (int key) const { return option ((size_t) occupant[(size_t) key]).mod; }
        bool isPlain (int key) const { return isFree (key) && key % 2 == 0 && modOf (key) == 0; }

        /** The microtonal mark of a tone: "~" for mid keys, ups/downs otherwise. */
        std::string mark (int key) const
        {
            if (key < 0)
                return {};

            return key % 2 != 0 ? std::string ("~") : modText (modOf (key));
        }

        /** Assigns a role; returns the marked label (e.g. "v7"). */
        std::string take (int key, int degree, const std::string& label)
        {
            used[(size_t) key] = true;
            const auto tone = (size_t) occupant[(size_t) key];
            result.degree[tone] = degree;
            result.label[tone] = mark (key) + label;

            if (key % 2 != 0)
                score += 0.3;
            else
                score += 0.7 * std::abs (modOf (key));

            return result.label[tone];
        }

        const std::vector<ToneOptions>& tones;
        const std::vector<int>& choice;
        const NamerOptions& opts;

        std::array<int, keyCount> occupant {};
        std::array<bool, keyCount> used {};
        std::vector<int> extras;
        int distinctKeys = 0;
        double score = 0.0;
        RootedName result;
    };

    RootedName Evaluation::run()
    {
        take (0, 1, "R");

        //==============================================================================
        // Structural tones
        const int third = has (8) ? 8 : has (6) ? 6 : has (7) ? 7 : -1;

        int fifth = -1;

        if (has (14))
            fifth = 14;
        else if (third == 6 && has (12))
            fifth = 12;
        else if (third == 8 && has (16))
            fifth = 16;

        int sus = -1;

        if (third < 0)
            sus = has (10) ? 10 : has (4) ? 4 : has (3) ? 3 : -1;

        int seventh = -1;

        if (has (20))
            seventh = 20;
        else if (has (22))
            seventh = 22;
        else if (has (21))
            seventh = 21;
        else if (third == 6 && fifth == 12 && has (18))
            seventh = 18;

        Family family = Family::other;

        if (third == 8)
            family = fifth == 16 ? Family::augmented : Family::major;
        else if (third == 6)
            family = fifth == 12 ? Family::diminished : Family::minor;
        else if (third == 7)
            family = Family::neutral;
        else if (sus == 10)
            family = Family::sus4;
        else if (sus >= 0)
            family = Family::sus2;
        else if (fifth == 14 && distinctKeys == 2)
            family = Family::power;

        if (third >= 0)
            take (third, 3, third == 6 ? "b3" : "3");

        if (fifth >= 0)
            take (fifth, 5, fifth == 14 ? "5" : (fifth == 12 ? "b5" : "#5"));

        if (sus >= 0)
            take (sus, sus == 10 ? 4 : 2, sus == 10 ? "4" : "2");

        if (seventh >= 0)
            take (seventh, 7, seventh == 22 || seventh == 21 ? "7" : (seventh == 18 ? "bb7" : "b7"));

        int sixth = -1;

        if (seventh < 0)
        {
            if (has (18))
                sixth = 18;
            else if (has (17))
                sixth = 17;

            if (sixth >= 0)
                take (sixth, 6, "6");
        }

        const bool fullSeventh = seventh == 20 || seventh == 21 || seventh == 22;
        std::vector<std::string> alterations; // b5, b9, #9, #11, b13 ...
        std::vector<std::string> adds;        // 9, 11, 13 (written "add9")
        std::vector<std::string> notes;       // parenthesised: marked tones, omissions, extras

        // A flat fifth without a perfect fifth on a major/neutral chord is an altered fifth.
        bool flatFive = false;

        if (fifth < 0 && has (12) && (family == Family::major || family == Family::neutral || family == Family::other))
        {
            fifth = 12;
            flatFive = true;
            alterations.push_back (take (12, 5, "b5"));
            score += 1.6;
        }

        //==============================================================================
        // Extensions
        const bool n9 = isPlain (4);
        const bool n11 = isPlain (10);
        const bool n13 = fullSeventh && isPlain (18);

        int headline = 7;

        if (fullSeventh)
        {
            if (n13 && n9)
                headline = 13;
            else if (n11 && n9)
                headline = 11;
            else if (n9)
                headline = 9;

            if (headline >= 9)
                take (4, 2, "9");

            if (headline >= 11 && n11)
                take (10, 4, "11");

            if (headline == 13)
                take (18, 6, "13");
        }

        auto alteration = [&] (int key, int degree, const std::string& text, double cost) {
            alterations.push_back (take (key, degree, text));
            score += cost + (fullSeventh ? 0.0 : 0.6);
        };

        auto addTone = [&] (int key, int degree, const std::string& text, double cost) {
            take (key, degree, text);
            adds.push_back (text);
            score += cost;
        };

        auto markedNote = [&] (int key, int degree, const std::string& text, double cost) {
            notes.push_back (take (key, degree, text));
            score += cost;
        };

        auto extra = [&] (int key, int degree, const std::string& text) {
            notes.push_back ("+" + take (key, degree, text));
            score += 3.0;
        };

        for (int key = 1; key < keyCount; ++key)
        {
            if (! isFree (key))
                continue;

            const bool marked = key % 2 == 0 && modOf (key) != 0;

            switch (key)
            {
                case 2:  alteration (key, 2, "b9", 1.6); break;
                case 3:  alteration (key, 2, "9", 1.5); break; // "~9"
                case 4:
                    if (! fullSeventh && ! marked)
                        addTone (key, 2, "9", 0.8);
                    else
                        markedNote (key, 2, "9", 0.4);
                    break;
                case 6:  alteration (key, 2, "#9", 1.6); break;
                case 7:  extra (key, 3, "3"); break;
                case 10:
                    if (! marked)
                        addTone (key, 4, "11", 1.3);
                    else
                        markedNote (key, 4, "11", 0.6);
                    break;
                case 12: alteration (key, 4, "#11", 1.4); break;
                case 16: alteration (key, 6, fullSeventh ? "b13" : "b6", 1.8); break; // E G B D C: Cmaj9/E, not Em7b13
                case 17: alteration (key, 6, fullSeventh ? "13" : "6", 1.5); break; // "~13"
                case 18:
                    if (! marked)
                        addTone (key, 6, "13", 1.3);
                    else
                        markedNote (key, 6, "13", 0.6);
                    break;
                case 20:
                case 21:
                case 22: extra (key, 7, key == 20 ? "b7" : "7"); break;
                default: extra (key, 0, std::to_string (key / 2)); break;
            }
        }

        for (const int tone : extras)
        {
            result.label[(size_t) tone] = "*";
            score += 3.0;
        }

        if (! extras.empty())
            notes.push_back ("+" + std::to_string (extras.size()));

        //==============================================================================
        // Quality text
        const std::string thirdMark = mark (third);
        std::string seventhMark;

        if (seventh >= 0 && seventh != 18)
            seventhMark = mark (seventh);
        else if (sixth >= 0)
            seventhMark = mark (sixth);

        const std::string head = std::to_string (headline);
        const std::string majWord = opts.jazz ? triangle : "maj";

        // Quality letter with the 3rd's mark, and the 7th/6th with its own mark after a comma if different.
        auto withMarks = [&] (const std::string& letter, const std::string& sevenText) {
            if (sevenText.empty() || thirdMark == seventhMark)
                return thirdMark + letter + sevenText;

            return thirdMark + letter + "," + seventhMark + sevenText;
        };

        std::string sevenText;

        if (seventh == 20 || seventh == 21)
            sevenText = head;
        else if (seventh == 22)
            sevenText = (family == Family::minor ? (opts.jazz ? triangle : std::string ("Maj")) : majWord) + head;
        else if (sixth >= 0)
            sevenText = "6";

        std::string core;
        bool marksInCore = false;

        switch (family)
        {
            case Family::major:
            case Family::neutral:
            case Family::other:
                core = withMarks ("", sevenText);
                marksInCore = true;
                break;

            case Family::minor:
                core = withMarks (opts.jazz ? jazzMinus : std::string ("m"), sevenText);
                marksInCore = true;
                break;

            case Family::diminished:
                if (seventh == 18)
                    core = opts.jazz ? degreeSign + "7" : "dim7";
                else if (seventh == 20 || seventh == 21)
                    core = opts.jazz ? halfDim + head : "m" + head + "b5";
                else if (seventh == 22)
                    core = opts.jazz ? degreeSign + triangle + "7" : "dim(maj7)";
                else
                    core = opts.jazz ? degreeSign : "dim"; // a (mid) 6th here is listed in parentheses
                break;

            case Family::augmented:
                if (seventh == 20 || seventh == 21)
                    core = opts.jazz ? "+" + head : head + "#5";
                else if (seventh == 22)
                    core = opts.jazz ? "+" + triangle + head : "maj" + head + "#5";
                else if (sixth >= 0)
                    core = "6#5";
                else
                    core = opts.jazz ? "+" : "aug";
                break;

            case Family::sus4:
            case Family::sus2:
            {
                const std::string susWord = family == Family::sus4 ? "sus4" : "sus2";

                if (seventh == 20 || seventh == 21)
                    core = head + susWord;
                else if (seventh == 22)
                    core = majWord + head + susWord;
                else if (sixth >= 0)
                    core = "6" + susWord;
                else
                    core = susWord;
                break;
            }

            case Family::power:
            case Family::none:
                core = "5";
                break;
        }

        // Marked structural tones that the quality text doesn't already show
        auto noteMark = [&] (int key, const std::string& text) {
            if (key >= 0 && ! mark (key).empty())
                notes.insert (notes.begin(), mark (key) + text);
        };

        if (! flatFive)
            noteMark (fifth, fifth == 14 ? "5" : (fifth == 12 ? "b5" : "#5"));

        if (! marksInCore)
        {
            if (seventh >= 0)
                noteMark (seventh, seventh == 22 || seventh == 21 ? "7" : (seventh == 18 ? "bb7" : "b7"));

            if (sixth >= 0)
                noteMark (sixth, "6");

            noteMark (sus, sus == 10 ? "4" : "2");
            noteMark (third, third == 6 ? "b3" : "3");
        }

        if (family == Family::other)
            notes.push_back ("no3");

        //==============================================================================
        // Assemble
        std::string suffix = core;

        // 6/9 chords
        const bool sixNine = sixth == 18 && ! adds.empty() && adds.front() == "9";

        if (sixNine && opts.jazz)
        {
            suffix += "/9";
            adds.erase (adds.begin());
        }

        if (fullSeventh)
        {
            for (const auto& a : alterations)
                suffix += a;
        }
        else
        {
            notes.insert (notes.begin(), alterations.begin(), alterations.end());
        }

        for (const auto& a : adds)
            suffix += "add" + a;

        if (! notes.empty())
            suffix += "(" + joined (notes, ",") + ")";

        //==============================================================================
        // Score
        switch (family)
        {
            case Family::major:      break;
            case Family::minor:      score += 0.05; break;
            case Family::neutral:    score += 0.3; break;
            case Family::diminished: score += seventh == 20 ? 0.3 : (seventh == 18 ? 0.4 : 0.5); break;
            case Family::augmented:  score += 0.7; break;
            case Family::sus4:       score += 1.0; break;
            case Family::sus2:       score += 1.3; break;
            case Family::power:      score += 0.5; break;
            case Family::other:      score += 2.5; break;
            case Family::none:       break;
        }

        if (family == Family::minor && seventh == 22)
            score += 1.0;

        if (family == Family::diminished && seventh == 22)
            score += 2.5;

        if (family == Family::augmented && seventh >= 0)
            score += 0.4;

        if (sixth >= 0)
            score += family == Family::minor ? 0.9 : 0.8;

        // A 6th chord without its 5th is really an inverted triad (C E A = Am/C)
        if (sixth >= 0 && fifth < 0)
            score += 0.8;

        if (headline == 9)
            score += 0.2;
        else if (headline == 11)
            score += third == 8 ? 1.4 : 0.6;
        else if (headline == 13)
            score += 0.5;

        if (fifth < 0 && family != Family::diminished && family != Family::augmented && family != Family::power)
            score += 0.15;

        //==============================================================================
        // Long name
        std::string longName;

        auto extName = [&] (const std::string& base) {
            return headline == 7 ? base + " 7th" : base + " " + ordinal (headline);
        };

        switch (family)
        {
            case Family::major:
            case Family::other:
                if (seventh == 20 || seventh == 21)
                    longName = extName ("dominant");
                else if (seventh == 22)
                    longName = extName ("major");
                else if (sixth >= 0)
                    longName = sixNine ? "6/9" : "major 6th";
                else
                    longName = "major triad";
                if (family == Family::other)
                    longName += " (no 3rd)";
                break;

            case Family::minor:
                if (seventh == 20 || seventh == 21)
                    longName = extName ("minor");
                else if (seventh == 22)
                    longName = extName ("minor-major");
                else if (sixth >= 0)
                    longName = sixNine ? "minor 6/9" : "minor 6th";
                else
                    longName = "minor triad";
                break;

            case Family::neutral:
                if (seventh == 21)
                    longName = "neutral 7th";
                else if (seventh == 20)
                    longName = "neutral triad + minor 7th";
                else if (seventh == 22)
                    longName = "neutral triad + major 7th";
                else if (sixth >= 0)
                    longName = "neutral 6th";
                else
                    longName = "neutral triad";
                break;

            case Family::diminished:
                if (seventh == 18)
                    longName = "diminished 7th";
                else if (seventh == 20 || seventh == 21)
                    longName = extName ("half-diminished");
                else if (seventh == 22)
                    longName = "diminished major 7th";
                else
                    longName = "diminished triad";
                break;

            case Family::augmented:
                if (seventh == 20 || seventh == 21)
                    longName = extName ("augmented");
                else if (seventh == 22)
                    longName = extName ("augmented major");
                else
                    longName = "augmented triad";
                break;

            case Family::sus4:
            case Family::sus2:
            {
                const std::string susName = family == Family::sus4 ? "suspended 4th" : "suspended 2nd";

                if (seventh == 20 || seventh == 21)
                    longName = extName ("dominant") + ", " + susName;
                else if (seventh == 22)
                    longName = extName ("major") + ", " + susName;
                else
                    longName = susName;
                break;
            }

            case Family::power:
            case Family::none:
                longName = "power chord";
                break;
        }

        for (const auto& a : adds)
            longName += " add " + a;

        std::vector<std::string> markedLabels;

        for (const auto& l : result.label)
            if (! l.empty() && (l.front() == '^' || l.front() == 'v' || l.front() == '~'))
                markedLabels.push_back (l);

        if (! alterations.empty())
            longName += ", " + joined (alterations, " ");

        if (! markedLabels.empty())
            longName += " (" + joined (markedLabels, " ") + ")";

        result.score = score;
        result.suffix = suffix;
        result.longName = longName;
        result.family = family;
        result.seventhKey = seventh;
        result.hasSixth = sixth >= 0;
        return result;
    }
} // namespace

const char* familyName (Family f)
{
    switch (f)
    {
        case Family::major:      return "major";
        case Family::minor:      return "minor";
        case Family::neutral:    return "neutral";
        case Family::diminished: return "diminished";
        case Family::augmented:  return "augmented";
        case Family::sus4:       return "sus4";
        case Family::sus2:       return "sus2";
        case Family::power:      return "power";
        case Family::other:      return "other";
        case Family::none:       return "";
    }

    return "";
}

RootedName nameRooted (const std::vector<ToneOptions>& tones, const NamerOptions& opts)
{
    RootedName best;

    if (tones.empty())
        return best;

    std::vector<int> choice (tones.size(), 0);
    int combinations = 0;

    for (;;)
    {
        auto candidate = Evaluation (tones, choice, opts).run();

        if (candidate.score < best.score - 1.0e-9)
            best = std::move (candidate);

        if (++combinations >= 4096)
            break;

        size_t i = 0;

        for (; i < tones.size(); ++i)
        {
            if (++choice[i] < (int) tones[i].size())
                break;

            choice[i] = 0;
        }

        if (i == tones.size())
            break;
    }

    return best;
}
} // namespace cv
