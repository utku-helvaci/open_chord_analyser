#include "KeyboardView.h"

#include "Theme.h"
#include "core/Edo.h"

namespace cv
{
namespace
{
    constexpr bool isBlack (int note)
    {
        const int pc = floorMod (note, 12);
        return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    }

    const juce::Colour whiteKey { 0xffd9dde5 };
    const juce::Colour blackKey { 0xff22262e };
} // namespace

KeyboardView::KeyboardView() = default;

void KeyboardView::update (const ViewState& state)
{
    view = state;
    low = juce::jlimit (0, 127, view.keyboardLow);
    high = juce::jlimit (low + 11, 127, view.keyboardHigh);

    // Never start or end a piano on a black key
    if (isBlack (low))
        --low;

    if (isBlack (high))
        ++high;

    rebuild();
    repaint();
}

bool KeyboardView::isStrip() const noexcept
{
    return view.keyboard == KeyboardMode::edoStrip && view.edo > 0 && view.edo != 12;
}

void KeyboardView::rebuild()
{
    lit.clear();

    const auto& a = view.analysis;
    const double stepCents = isStrip() ? 1200.0 / view.edo : 100.0;

    for (const auto& n : view.notes)
    {
        Lit l;

        if (view.keyboard == KeyboardMode::midiKeys)
        {
            l.exact = n.note;
        }
        else if (isStrip())
        {
            l.exact = (n.cents - view.edoReference) / stepCents;
        }
        else
        {
            l.exact = n.cents / 100.0;
        }

        l.position = (int) std::lround (l.exact);

        // Chord-tone label and colour from the analysis
        l.colour = theme::accent;

        for (const auto& analysed : a.notes)
        {
            if (analysed.input.midiNote == n.note && analysed.input.channel == n.channel + 1)
            {
                l.label = theme::pretty (analysed.label, view.glyphs);
                l.colour = analysed.isRoot ? theme::root : theme::labelColour (analysed.label, theme::accent);
                break;
            }
        }

        l.strength = n.held ? 1.0f : 0.45f;
        lit.push_back (l);
    }

    // EDO strip range: a few octaves around C4, moved so that every sounding note is visible
    if (isStrip())
    {
        const int n = view.edo;
        const int octaves = juce::jlimit (1, 5, 150 / n);
        stripCount = octaves * n + 1;

        int lowest = 0, highest = 0;

        for (const auto& l : lit)
        {
            lowest = juce::jmin (lowest, l.position);
            highest = juce::jmax (highest, l.position);
        }

        int first = -(octaves / 2) * n;

        if (! lit.empty())
        {
            if (lowest < first)
                first = floorDiv (lowest, n) * n;

            if (highest > first + stripCount - 1)
                first = juce::jmax (floorDiv (lowest, n) * n, (floorDiv (highest, n) + 1) * n - (stripCount - 1));
        }

        stripFirst = first;
    }
}

//==============================================================================
juce::Rectangle<float> KeyboardView::keysArea() const
{
    return getLocalBounds().toFloat().withTrimmedTop (labelStrip);
}

int KeyboardView::whiteCount() const
{
    int count = 0;

    for (int n = low; n <= high; ++n)
        count += isBlack (n) ? 0 : 1;

    return juce::jmax (1, count);
}

juce::Rectangle<float> KeyboardView::pianoKey (int note) const
{
    const auto area = keysArea();
    const float w = area.getWidth() / (float) whiteCount();

    int whitesBefore = 0;

    for (int n = low; n < note; ++n)
        whitesBefore += isBlack (n) ? 0 : 1;

    if (! isBlack (note))
        return { area.getX() + (float) whitesBefore * w, area.getY(), w, area.getHeight() };

    const float bw = w * 0.62f;
    return { area.getX() + (float) whitesBefore * w - bw * 0.5f, area.getY(), bw, area.getHeight() * 0.62f };
}

float KeyboardView::pianoCentre (int note) const
{
    return pianoKey (note).getCentreX();
}

int KeyboardView::pianoNoteAt (juce::Point<float> p) const
{
    if (! keysArea().contains (p))
        return -1000;

    for (int n = low; n <= high; ++n)
        if (isBlack (n) && pianoKey (n).contains (p))
            return n;

    for (int n = low; n <= high; ++n)
        if (! isBlack (n) && pianoKey (n).contains (p))
            return n;

    return -1000;
}

juce::Rectangle<float> KeyboardView::stripKey (int step) const
{
    const auto area = keysArea();
    const float w = area.getWidth() / (float) stripCount;
    return { area.getX() + (float) (step - stripFirst) * w, area.getY(), w, area.getHeight() };
}

int KeyboardView::stripStepAt (juce::Point<float> p) const
{
    const auto area = keysArea();

    if (! area.contains (p))
        return -1000;

    return stripFirst + (int) ((p.x - area.getX()) / (area.getWidth() / (float) stripCount));
}

//==============================================================================
void KeyboardView::paint (juce::Graphics& g)
{
    g.setColour (theme::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    if (isStrip())
        paintStrip (g);
    else
        paintPiano (g);
}

void KeyboardView::paintMarker (juce::Graphics& g, float x, const Lit& l)
{
    const float y = labelStrip - 2.0f;
    juce::Path triangle;
    triangle.addTriangle (x - 4.0f, y - 6.0f, x + 4.0f, y - 6.0f, x, y);
    g.setColour (l.colour.withAlpha (l.strength));
    g.fillPath (triangle);
}

void KeyboardView::paintPiano (juce::Graphics& g)
{
    const auto area = keysArea();
    const float w = area.getWidth() / (float) whiteCount();

    auto litAt = [this] (int note) -> const Lit* {
        for (const auto& l : lit)
            if (l.position == note)
                return &l;

        return nullptr;
    };

    // White keys, then black keys on top
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int note = low; note <= high; ++note)
        {
            if (isBlack (note) != (pass == 1))
                continue;

            const auto key = pianoKey (note);
            const auto* l = litAt (note);
            auto fill = pass == 0 ? whiteKey : blackKey;

            if (note == hoverPosition)
                fill = fill.interpolatedWith (theme::accent, 0.2f);

            if (note == pressedPosition)
                fill = fill.interpolatedWith (theme::root, 0.6f);

            if (l != nullptr)
                fill = fill.interpolatedWith (l->colour, 0.85f * l->strength);

            g.setColour (fill);

            if (pass == 0)
            {
                g.fillRect (key.reduced (0.5f, 0.0f));
            }
            else
            {
                g.fillRoundedRectangle (key.withTrimmedTop (-3.0f), 2.0f);
            }

            if (pass == 0 && floorMod (note, 12) == 0 && w >= 9.0f)
            {
                g.setColour (l != nullptr ? theme::background.withAlpha (0.7f) : theme::textFaint);
                g.setFont (theme::font (juce::jmin (11.0f, w * 0.75f)));
                g.drawText ("C" + juce::String (note / 12 - 1), key.withTrimmedBottom (3.0f), juce::Justification::centredBottom);
            }
        }
    }

    // Labels and cent markers above the keys
    for (const auto& l : lit)
    {
        if (l.position < low || l.position > high)
            continue;

        const float keyX = pianoCentre (l.position);
        const double deviation = (l.exact - l.position) * 100.0;

        if (std::abs (deviation) >= 1.0)
        {
            const int towards = deviation > 0 ? l.position + 1 : l.position - 1;
            const float x = keyX + (float) std::abs (deviation / 100.0) * (pianoCentre (juce::jlimit (low, high, towards)) - keyX);
            paintMarker (g, x, l);
        }

        if (l.label.isNotEmpty() && w >= 7.0f)
        {
            g.setColour (l.colour.withAlpha (l.strength));
            g.setFont (theme::font (juce::jlimit (9.0f, 12.0f, w * 0.9f), true));
            g.drawText (l.label, juce::Rectangle<float> (40.0f, labelStrip - 6.0f).withCentre ({ keyX, (labelStrip - 6.0f) * 0.5f }),
                        juce::Justification::centred);
        }
    }

    g.setColour (theme::outline);
    g.drawLine (area.getX(), area.getY(), area.getRight(), area.getY(), 1.0f);
}

void KeyboardView::paintStrip (juce::Graphics& g)
{
    const Edo edo (view.edo);
    const float w = keysArea().getWidth() / (float) stripCount;

    for (int step = stripFirst; step < stripFirst + stripCount; ++step)
    {
        const auto key = stripKey (step);
        const auto spelling = edo.spellNote (step, view.accidentals);

        // Naturals light, sharps/flats dark, ups and downs tinted
        juce::Colour fill = whiteKey;

        if (spelling.accidental != 0)
            fill = blackKey;

        if (spelling.ups > 0)
            fill = fill.interpolatedWith (theme::up, 0.35f);
        else if (spelling.ups < 0)
            fill = fill.interpolatedWith (theme::down, 0.35f);

        if (step == hoverPosition)
            fill = fill.interpolatedWith (theme::accent, 0.25f);

        if (step == pressedPosition)
            fill = fill.interpolatedWith (theme::root, 0.6f);

        for (const auto& l : lit)
            if (l.position == step)
                fill = fill.interpolatedWith (l.colour, 0.85f * l.strength);

        g.setColour (fill);
        g.fillRect (key.reduced (w > 4.0f ? 0.5f : 0.0f, 0.0f));

        const bool isC = floorMod (step, view.edo) == 0;

        if (isC)
        {
            g.setColour (theme::background.withAlpha (0.8f));
            g.fillRect (key.getX() - 0.5f, key.getY(), 1.0f, key.getHeight());
        }

        if (spelling.accidental == 0 && spelling.ups == 0 && w >= 6.0f)
        {
            g.setColour (theme::background.withAlpha (0.55f));
            g.setFont (theme::font (juce::jmin (11.0f, juce::jmax (8.0f, w * 1.1f)), isC));
            juce::String name = juce::String::charToString (letterNames[(size_t) spelling.letter]);

            if (isC)
                name << juce::String (4 + floorDiv (step, view.edo));

            g.drawText (name, juce::Rectangle<float> (40.0f, 16.0f).withCentre ({ key.getCentreX(), key.getBottom() - 10.0f }),
                        juce::Justification::centred);
        }
    }

    for (const auto& l : lit)
    {
        if (l.position < stripFirst || l.position >= stripFirst + stripCount)
            continue;

        const auto key = stripKey (l.position);

        if (std::abs (l.exact - l.position) * 1200.0 / view.edo >= 1.0)
            paintMarker (g, key.getCentreX() + (float) (l.exact - l.position) * key.getWidth(), l);

        if (l.label.isNotEmpty())
        {
            g.setColour (l.colour.withAlpha (l.strength));
            g.setFont (theme::font (11.0f, true));
            g.drawText (l.label, juce::Rectangle<float> (40.0f, labelStrip - 6.0f).withCentre ({ key.getCentreX(), (labelStrip - 6.0f) * 0.5f }),
                        juce::Justification::centred);
        }
    }
}

//==============================================================================
void KeyboardView::press (juce::Point<float> p)
{
    const int position = isStrip() ? stripStepAt (p) : pianoNoteAt (p);

    if (position == pressedPosition)
        return;

    if (pressedPosition != -1000 && onRelease != nullptr)
        onRelease();

    pressedPosition = position;

    if (position != -1000)
    {
        if (view.keyboard == KeyboardMode::midiKeys)
        {
            if (onPressKey != nullptr)
                onPressKey (position);
        }
        else if (onPressPitch != nullptr)
        {
            onPressPitch (isStrip() ? view.edoReference + position * 1200.0 / view.edo : position * 100.0);
        }
    }

    repaint();
}

void KeyboardView::mouseDown (const juce::MouseEvent& e)
{
    if (view.audition)
        press (e.position);
}

void KeyboardView::mouseDrag (const juce::MouseEvent& e)
{
    if (view.audition)
        press (e.position);
}

void KeyboardView::mouseUp (const juce::MouseEvent&)
{
    if (pressedPosition != -1000 && onRelease != nullptr)
        onRelease();

    pressedPosition = -1000;
    repaint();
}

void KeyboardView::mouseMove (const juce::MouseEvent& e)
{
    const int position = isStrip() ? stripStepAt (e.position) : pianoNoteAt (e.position);

    if (position != hoverPosition)
    {
        hoverPosition = position;
        repaint();
    }
}

void KeyboardView::mouseExit (const juce::MouseEvent&)
{
    hoverPosition = -1000;
    repaint();
}
} // namespace cv
