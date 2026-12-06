#include "ChordWheel.h"

#include "Theme.h"
#include "core/Edo.h"

#include <numeric>

namespace cv
{
namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    // Radii of the chord wheel rings, as fractions of the wheel radius
    constexpr float majorOuter = 0.90f, majorInner = 0.64f;
    constexpr float minorInner = 0.43f;
    constexpr float dimInner = 0.285f;

    int pcAtFifths (int position) { return floorMod (position * 7, 12); }
    int fifthsOfPc (int pc) { return floorMod (pc * 7, 12); } // 7 is its own inverse mod 12

    juce::String spellPc (int pc, AccidentalPref pref, bool preferSharps, bool glyphs)
    {
        Spelling s;

        if (pref == AccidentalPref::automatic)
            s = preferSharps ? simpleSpelling (pc, false) : defaultSpelling (pc, pref);
        else
            s = simpleSpelling (pc, pref == AccidentalPref::flats);

        return theme::pretty (toString (s), glyphs);
    }

    /** Which ring the analysed chord belongs on, and where. */
    bool chordCell (const Analysis& a, int& ring, int& position)
    {
        if (a.root12 < 0 || (a.kind != Analysis::Kind::chord && ! (a.kind == Analysis::Kind::interval && a.family == Family::power)))
            return false;

        switch (a.family)
        {
            case Family::minor:      ring = 1; position = fifthsOfPc (a.root12 - 9); return true;
            case Family::diminished: ring = 2; position = fifthsOfPc (a.root12 - 11); return true;
            case Family::none:
            case Family::neutral:    return false;
            case Family::major:
            case Family::augmented:
            case Family::sus4:
            case Family::sus2:
            case Family::power:
            case Family::other:      ring = 0; position = fifthsOfPc (a.root12); return true;
        }

        return false;
    }

    juce::Colour toneColour (const std::string& label, bool isRoot)
    {
        return isRoot ? theme::root : theme::labelColour (label, theme::accent);
    }
} // namespace

ChordWheel::ChordWheel()
{
    setRepaintsOnMouseActivity (false);
}

void ChordWheel::update (const ViewState& state)
{
    view = state;
    repaint();
}

void ChordWheel::resized()
{
    const auto bounds = getLocalBounds().toFloat();
    centre = bounds.getCentre();
    radius = juce::jmax (40.0f, juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 12.0f);
}

juce::Point<float> ChordWheel::polar (float r, float angle) const
{
    return { centre.x + r * std::sin (angle), centre.y - r * std::cos (angle) };
}

bool ChordWheel::showsChordWheel() const noexcept
{
    return view.wheel == WheelMode::chordWheel && view.isTwelveTet();
}

ChordWheel::PitchLayout ChordWheel::pitchLayout() const
{
    PitchLayout layout;

    if (view.edo <= 0)
    {
        layout.free = true;
        layout.count = 12;
        return layout;
    }

    layout.count = view.edo;
    layout.fifths = view.wheel != WheelMode::pitchChromatic && view.edo >= 5;

    if (layout.fifths)
        layout.rings = std::gcd (view.edo, Edo (view.edo).fifth());

    return layout;
}

void ChordWheel::stepPlacement (const PitchLayout& layout, int step, int& ring, float& angle) const
{
    const int n = layout.count;
    step = floorMod (step, n);

    if (! layout.fifths || layout.rings <= 0)
    {
        ring = 0;
        angle = twoPi * (float) step / (float) n;
        return;
    }

    // Steps reachable from C by fifths share a ring; each ring is ordered by fifths.
    const int g = layout.rings;
    const int perRing = n / g;
    const int fifth = Edo (n).fifth() / g;
    ring = floorMod (step, g);
    const int target = (step - ring) / g;

    int k = 0;

    for (int i = 0; i < perRing; ++i)
        if (floorMod (i * fifth, perRing) == target)
            k = i;

    angle = twoPi * (float) k / (float) perRing;
}

float ChordWheel::ringRadius (const PitchLayout& layout, int ring) const
{
    const float outer = radius * 0.80f;

    if (layout.rings <= 1)
        return outer;

    const float spacing = juce::jmin (radius * 0.16f, radius * 0.42f / (float) (layout.rings - 1));
    return outer - spacing * (float) ring;
}

//==============================================================================
ChordWheel::Hit ChordWheel::findHit (juce::Point<float> p) const
{
    const auto offset = p - centre;
    const float distance = offset.getDistanceFromOrigin();
    const float angle = std::fmod (std::atan2 (offset.x, -offset.y) + twoPi, twoPi);

    if (showsChordWheel())
    {
        const int position = floorMod ((int) std::lround (angle / (twoPi / 12.0f)), 12);

        if (distance > radius * majorOuter || distance < radius * dimInner)
            return {};

        if (distance >= radius * majorInner)
            return { Ring::major, position };

        if (distance >= radius * minorInner)
            return { Ring::minor, position };

        return { Ring::diminished, position };
    }

    if (distance < radius * 0.3f || distance > radius * 1.02f)
        return {};

    const auto layout = pitchLayout();

    if (layout.free)
        return { Ring::pitch, floorMod ((int) std::lround (angle / (twoPi / 12.0f)), 12) };

    // Nearest step to the click
    Hit best;
    float bestDistance = 1.0e9f;

    for (int step = 0; step < layout.count; ++step)
    {
        int ring = 0;
        float a = 0.0f;
        stepPlacement (layout, step, ring, a);
        const float d = polar (ringRadius (layout, ring), a).getDistanceFrom (p);

        if (d < bestDistance)
        {
            bestDistance = d;
            best = { Ring::pitch, step };
        }
    }

    return bestDistance < radius * 0.25f ? best : Hit {};
}

void ChordWheel::mouseMove (const juce::MouseEvent& e)
{
    const auto hit = findHit (e.position);

    if (! (hit == hover))
    {
        hover = hit;
        repaint();
    }
}

void ChordWheel::mouseExit (const juce::MouseEvent&)
{
    hover = {};
    repaint();
}

void ChordWheel::mouseDown (const juce::MouseEvent& e)
{
    const auto hit = findHit (e.position);

    if (e.mods.isPopupMenu())
    {
        showMenu (hit);
        return;
    }

    if (hit.ring == Ring::none || ! view.audition || onPress == nullptr)
        return;

    std::vector<double> pitches;

    if (hit.ring == Ring::pitch)
    {
        const auto layout = pitchLayout();
        const double stepCents = layout.free ? 100.0 : 1200.0 / layout.count;
        const double base = layout.free ? 6000.0 : view.edoReference;
        pitches.push_back (base + hit.position * stepCents);
    }
    else
    {
        // A close-position triad from G3 upwards, with the root doubled an octave up
        int root = pcAtFifths (hit.position);
        std::array<int, 3> intervals { 0, 4, 7 };

        if (hit.ring == Ring::minor)
        {
            root = floorMod (root + 9, 12);
            intervals = { 0, 3, 7 };
        }
        else if (hit.ring == Ring::diminished)
        {
            root = floorMod (root + 11, 12);
            intervals = { 0, 3, 6 };
        }

        const int bass = 55 + floorMod (root - 7, 12);

        for (const int i : intervals)
            pitches.push_back (100.0 * (bass + i));

        pitches.push_back (100.0 * (bass + 12));
    }

    pressed = hit;
    onPress (pitches);
    repaint();
}

void ChordWheel::mouseUp (const juce::MouseEvent&)
{
    if (pressed.ring != Ring::none && onRelease != nullptr)
        onRelease();

    pressed = {};
    repaint();
}

void ChordWheel::showMenu (const Hit& hit)
{
    juce::PopupMenu menu;

    if (showsChordWheel() && (hit.ring == Ring::major || hit.ring == Ring::minor))
    {
        const int pc = hit.ring == Ring::major ? pcAtFifths (hit.position) : floorMod (pcAtFifths (hit.position) + 9, 12);
        const Key key { pc, hit.ring == Ring::minor };
        menu.addItem ("Set key to " + theme::pretty (keyName (key, view.accidentals), view.glyphs), [this, key] {
            if (onSetKey)
                onSetKey (key.index());
        });
    }

    menu.addItem ("Detect key automatically", true, view.keyAutomatic, [this] {
        if (onSetKey)
            onSetKey (-1);
    });

    menu.addSeparator();

    auto modeItem = [&] (const juce::String& name, WheelMode mode) {
        menu.addItem (name, true, view.wheel == mode, [this, mode] {
            if (onSetMode)
                onSetMode (mode);
        });
    };

    modeItem ("Chord wheel (circle of fifths)", WheelMode::chordWheel);
    modeItem ("Pitch wheel by fifths", WheelMode::pitchFifths);
    modeItem ("Pitch wheel chromatic", WheelMode::pitchChromatic);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

//==============================================================================
void ChordWheel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panel);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

    if (showsChordWheel())
        paintChordWheel (g);
    else
        paintPitchWheel (g);
}

void ChordWheel::paintChordWheel (juce::Graphics& g)
{
    const auto& a = view.analysis;
    const float slice = twoPi / 12.0f;
    const float gap = 0.012f;

    int chordRing = -1, chordPosition = -1;
    const bool hasChord = chordCell (a, chordRing, chordPosition);

    // The key's diatonic chords: three neighbouring major and minor cells and one diminished cell
    const bool keyShown = view.hasKey;
    const int keyPosition = keyShown ? fifthsOfPc (view.key.minor ? view.key.tonic + 3 : view.key.tonic) : 0;

    auto inKeyWindow = [&] (int ring, int position) {
        if (! keyShown)
            return false;

        const int d = floorMod (position - keyPosition + 6, 12) - 6;
        return ring == 2 ? d == 0 : std::abs (d) <= 1;
    };

    // Roman numeral of a cell inside the window
    auto romanFor = [&] (int ring, int position) -> juce::String {
        static const char* majorKey[3][3] { { "IV", "I", "V" }, { "ii", "vi", "iii" }, { "", "vii\xC2\xB0", "" } };
        static const char* minorKey[3][3] { { "VI", "III", "VII" }, { "iv", "i", "v" }, { "", "ii\xC2\xB0", "" } };
        const int d = floorMod (position - keyPosition + 6, 12) - 6;

        if (std::abs (d) > 1)
            return {};

        return juce::String::fromUTF8 ((view.key.minor ? minorKey : majorKey)[ring][d + 1]);
    };

    const float radii[4] { radius * majorOuter, radius * majorInner, radius * minorInner, radius * dimInner };
    const juce::Colour ringFill[3] { theme::raised, theme::raised.darker (0.12f), theme::raised.darker (0.25f) };

    for (int ring = 0; ring < 3; ++ring)
    {
        const float outer = radii[ring] - 1.5f;
        const float inner = radii[ring + 1] + 1.5f;

        for (int position = 0; position < 12; ++position)
        {
            const float mid = (float) position * slice;
            juce::Path cell;
            cell.addPieSegment (juce::Rectangle<float> (outer * 2.0f, outer * 2.0f).withCentre (centre), mid - slice * 0.5f + gap,
                                mid + slice * 0.5f - gap, inner / outer);

            const bool isChord = hasChord && ring == chordRing && position == chordPosition;
            const bool inWindow = inKeyWindow (ring, position);
            const Hit cellHit { (Ring) (ring + 1), position };
            const bool isHover = hover == cellHit;
            const bool isPressed = pressed == cellHit;

            auto fill = ringFill[ring];

            if (inWindow)
                fill = fill.interpolatedWith (theme::accent, 0.10f);

            if (isHover)
                fill = fill.brighter (0.12f);

            if (isChord)
                fill = theme::accent.withAlpha (0.9f);

            if (isPressed)
                fill = theme::root.withAlpha (0.85f);

            g.setColour (fill);
            g.fillPath (cell);

            if (inWindow && ! isChord)
            {
                g.setColour (theme::accent.withAlpha (0.45f));
                g.strokePath (cell, juce::PathStrokeType (1.0f));
            }

            // Label
            const int pc = ring == 0 ? pcAtFifths (position) : floorMod (pcAtFifths (position) + (ring == 1 ? 9 : 11), 12);
            juce::String label;

            if (ring == 0)
                label = theme::pretty (toString (keyTonicSpelling ({ pc, false }, view.accidentals)), view.glyphs);
            else if (ring == 1)
                label = theme::pretty (toString (keyTonicSpelling ({ pc, true }, view.accidentals)), view.glyphs) + "m";
            else
                label = spellPc (pc, view.accidentals, true, view.glyphs) + juce::String::fromUTF8 ("\xC2\xB0");

            const float labelRadius = (outer + inner) * 0.5f;
            const auto labelCentre = polar (labelRadius, mid);
            const float fontSize = ring == 0 ? juce::jlimit (11.0f, 19.0f, radius * 0.085f)
                                             : (ring == 1 ? juce::jlimit (10.0f, 15.0f, radius * 0.066f) : juce::jlimit (8.5f, 12.0f, radius * 0.05f));

            g.setColour (isChord || isPressed ? theme::background : (inWindow ? theme::text : theme::textDim));
            g.setFont (theme::font (fontSize, ring == 0 || isChord));
            const auto romanText = inWindow ? romanFor (ring, position) : juce::String();
            const float yShift = romanText.isNotEmpty() && ring < 2 ? -fontSize * 0.28f : 0.0f;
            g.drawText (label, juce::Rectangle<float> (70.0f, fontSize + 4.0f).withCentre (labelCentre.translated (0.0f, yShift)),
                        juce::Justification::centred);

            if (romanText.isNotEmpty() && ring < 2)
            {
                g.setColour (isChord ? theme::background.withAlpha (0.8f) : theme::accent.withAlpha (0.85f));
                g.setFont (theme::font (fontSize * 0.62f, true));
                g.drawText (romanText, juce::Rectangle<float> (60.0f, fontSize).withCentre (labelCentre.translated (0.0f, fontSize * 0.62f)),
                            juce::Justification::centred);
            }
        }
    }

    // Pitch-class lamps around the outside
    std::vector<std::pair<int, size_t>> active; // pc, index into analysis pitch classes

    for (size_t i = 0; i < a.pitchClassCents.size(); ++i)
        active.emplace_back (floorMod ((int) std::lround (a.pitchClassCents[i] / 100.0), 12), i);

    const float lampRadius = radius * 0.955f;
    const float lampSize = juce::jlimit (5.0f, 9.0f, radius * 0.04f);

    for (int position = 0; position < 12; ++position)
    {
        const int pc = pcAtFifths (position);
        const auto p = polar (lampRadius, (float) position * slice);
        const auto it = std::find_if (active.begin(), active.end(), [pc] (const auto& x) { return x.first == pc; });

        if (it == active.end())
        {
            g.setColour (theme::outline);
            g.drawEllipse (juce::Rectangle<float> (lampSize, lampSize).withCentre (p), 1.0f);
            continue;
        }

        const bool isRoot = (int) it->second == a.rootPitchClass;
        const auto colour = toneColour (a.pitchClassLabels[it->second], isRoot);
        g.setColour (colour.withAlpha (0.25f));
        g.fillEllipse (juce::Rectangle<float> (lampSize * 2.2f, lampSize * 2.2f).withCentre (p));
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (lampSize * 1.3f, lampSize * 1.3f).withCentre (p));
    }

    paintCentre (g, radius * dimInner - 3.0f);
}

void ChordWheel::paintCentre (juce::Graphics& g, float r)
{
    g.setColour (theme::background.withAlpha (0.6f));
    g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre));

    const auto& a = view.analysis;
    juce::String big, small;

    if (! view.roman.empty() && a.kind != Analysis::Kind::empty)
    {
        big = theme::pretty (view.roman, view.glyphs);
        small = view.hasKey ? theme::pretty (keyName (view.key, view.accidentals), view.glyphs) : juce::String();
    }
    else if (a.kind == Analysis::Kind::chord || a.kind == Analysis::Kind::interval)
    {
        big = theme::pretty (a.symbol, view.glyphs);
        small = view.hasKey ? theme::pretty (keyName (view.key, view.accidentals), view.glyphs)
                            : (view.isTwelveTet() ? juce::String ("12-TET") : view.tuningText);
    }
    else if (view.hasKey)
    {
        big = theme::pretty (toString (keyTonicSpelling (view.key, view.accidentals)), view.glyphs) + (view.key.minor ? "m" : "");
        small = view.keyAutomatic ? "detected key" : "key";
    }
    else
    {
        big = view.edo > 0 ? juce::String (view.edo) + "-EDO" : juce::String ("free");
        small = view.edo == 12 ? "play a chord" : "tuning";

        if (view.edo == 12)
            big = juce::String::fromUTF8 ("\xE2\x80\x94");
    }

    auto bigFont = theme::font (juce::jlimit (12.0f, 34.0f, r * 0.55f), true);
    const float maxWidth = r * 1.7f;

    if (theme::textWidth (bigFont, big) > maxWidth)
        bigFont = theme::font (juce::jmax (9.0f, bigFont.getHeight() * maxWidth / theme::textWidth (bigFont, big)), true);

    g.setColour (theme::text);
    g.setFont (bigFont);
    g.drawText (big, juce::Rectangle<float> (maxWidth, bigFont.getHeight() + 4.0f).withCentre (centre.translated (0.0f, -r * 0.12f)),
                juce::Justification::centred);

    g.setColour (theme::textFaint);
    g.setFont (theme::font (juce::jlimit (8.5f, 12.0f, r * 0.2f)));
    g.drawFittedText (small, juce::Rectangle<float> (maxWidth, 16.0f).withCentre (centre.translated (0.0f, r * 0.42f)).toNearestInt(),
                      juce::Justification::centred, 1, 0.7f);
}

void ChordWheel::paintPitchWheel (juce::Graphics& g)
{
    const auto layout = pitchLayout();
    const auto& a = view.analysis;
    const Edo edo (layout.free ? 12 : layout.count);
    const double stepCents = layout.free ? 100.0 : 1200.0 / layout.count;

    // Rings
    for (int ring = 0; ring < layout.rings; ++ring)
    {
        const float r = ringRadius (layout, ring);
        g.setColour (theme::outline);
        g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre), 1.0f);
    }

    // Ticks and note names
    const int perRing = layout.count / juce::jmax (1, layout.rings);
    const bool labelAll = perRing <= 41;
    const float labelSize = juce::jlimit (8.0f, 13.0f, radius * twoPi / (float) perRing * 0.32f);

    for (int step = 0; step < layout.count; ++step)
    {
        int ring = 0;
        float angle = 0.0f;
        stepPlacement (layout, step, ring, angle);
        const float r = ringRadius (layout, ring);

        const Spelling spelling = layout.free ? defaultSpelling (step, view.accidentals) : edo.spellNote (step, view.accidentals);
        const bool natural = spelling.accidental == 0 && spelling.ups == 0;
        const bool hovered = hover == Hit { Ring::pitch, step };

        g.setColour (hovered ? theme::text : (natural ? theme::textDim : theme::textFaint));
        g.fillEllipse (juce::Rectangle<float> (hovered ? 7.0f : 4.0f, hovered ? 7.0f : 4.0f).withCentre (polar (r, angle)));

        if (labelAll || spelling.ups == 0)
        {
            const float labelRadius = ring == 0 ? r + labelSize * 1.15f : r - labelSize * 1.1f;
            g.setColour (natural ? theme::textDim : theme::textFaint);
            g.setFont (theme::font (labelSize, natural));
            g.drawText (theme::pretty (toString (spelling), view.glyphs),
                        juce::Rectangle<float> (labelSize * 4.0f, labelSize + 4.0f).withCentre (polar (labelRadius, angle)),
                        juce::Justification::centred);
        }
    }

    // Sounding pitch classes, joined into the chord's shape
    struct Point
    {
        juce::Point<float> position;
        float angle;
        size_t index;
    };

    std::vector<Point> points;

    for (size_t i = 0; i < a.pitchClassCents.size(); ++i)
    {
        const double cents = a.pitchClassCents[i];
        int ring = 0;
        float angle = 0.0f;

        if (layout.fifths)
            stepPlacement (layout, (int) std::lround (cents / stepCents), ring, angle); // nearest step
        else
            angle = (float) (cents / 1200.0) * twoPi; // exact pitch

        points.push_back ({ polar (ringRadius (layout, ring), angle), angle, i });
    }

    if (points.size() >= 2)
    {
        auto sorted = points;
        std::sort (sorted.begin(), sorted.end(), [] (const Point& x, const Point& y) { return x.angle < y.angle; });

        juce::Path shape;
        shape.startNewSubPath (sorted.front().position);

        for (size_t i = 1; i < sorted.size(); ++i)
            shape.lineTo (sorted[i].position);

        shape.closeSubPath();
        g.setColour (theme::accent.withAlpha (0.10f));
        g.fillPath (shape);
        g.setColour (theme::accent.withAlpha (0.55f));
        g.strokePath (shape, juce::PathStrokeType (1.6f));
    }

    const float dot = juce::jlimit (7.0f, 13.0f, radius * 0.06f);

    for (const auto& p : points)
    {
        const bool isRoot = (int) p.index == a.rootPitchClass;
        const auto& label = a.pitchClassLabels[p.index];
        const auto colour = toneColour (label, isRoot);

        g.setColour (colour.withAlpha (0.25f));
        g.fillEllipse (juce::Rectangle<float> (dot * 2.4f, dot * 2.4f).withCentre (p.position));
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (dot * 1.5f, dot * 1.5f).withCentre (p.position));

        if (! label.empty())
        {
            g.setColour (theme::background);
            g.setFont (theme::font (dot * 0.95f, true));
            g.drawText (theme::pretty (label, view.glyphs), juce::Rectangle<float> (dot * 3.0f, dot * 1.5f).withCentre (p.position),
                        juce::Justification::centred);
        }
    }

    paintCentre (g, radius * 0.3f);

    // Caption
    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.5f));
    juce::String caption = layout.free ? "pitch classes (cents)" : juce::String (layout.count) + "-EDO";

    if (layout.fifths)
        caption << " by fifths" << (layout.rings > 1 ? " (" + juce::String (layout.rings) + " chains)" : juce::String());
    else if (! layout.free)
        caption << " chromatic";

    g.drawText (caption, getLocalBounds().reduced (12, 8).toFloat(), juce::Justification::bottomLeft);
}
} // namespace cv
