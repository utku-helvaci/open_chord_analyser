#include "ChordDisplay.h"

#include "Theme.h"
#include "core/JustIntonation.h"

namespace cv
{
namespace
{
    juce::String tuningKindName (const Analysis& a)
    {
        switch (a.tuning)
        {
            case TuningKind::twelveTet: return "12-TET";
            case TuningKind::edo:       return juce::String (a.edo) + "-EDO";
            case TuningKind::free:      return "free tuning";
        }

        return {};
    }
} // namespace

ChordDisplay::ChordDisplay()
{
    copyButton.setTooltip ("Copy the chord name to the clipboard");
    copyButton.onClick = [this] { copySymbol(); };
    addAndMakeVisible (copyButton);

    clearButton.setTooltip ("Clear the chord history");
    clearButton.onClick = [this] {
        if (onClearHistory)
            onClearHistory();
    };
    addAndMakeVisible (clearButton);
}

void ChordDisplay::update (const ViewState& state)
{
    view = state;
    clearButton.setVisible (! view.history.empty());
    repaint();
}

void ChordDisplay::copySymbol()
{
    const auto& a = view.analysis.kind != Analysis::Kind::empty ? view.analysis : view.previous;

    if (a.kind == Analysis::Kind::empty)
        return;

    juce::SystemClipboard::copyTextToClipboard (theme::forClipboard (theme::pretty (a.symbol, false)));
    copyFlashUntil = juce::Time::getMillisecondCounter() + 1200;
    repaint();

    juce::Component::SafePointer<ChordDisplay> safe (this);
    juce::Timer::callAfterDelay (1300, [safe] {
        if (safe != nullptr)
            safe->repaint();
    });
}

void ChordDisplay::resized()
{
    copyButton.setBounds (getWidth() - (int) pad - 64, (int) pad, 64, 26);
    historyArea = getLocalBounds().reduced ((int) pad, 0).removeFromBottom (54).withTrimmedBottom (16);
    clearButton.setBounds (historyArea.getRight() - 54, historyArea.getCentreY() - 12, 54, 24);
}

float ChordDisplay::paintRow (juce::Graphics& g, float y, const juce::String& title, const juce::String& value,
                              juce::Colour colour) const
{
    if (value.isEmpty() || y + 22.0f > (float) historyArea.getY() - 4.0f)
        return y; // empty, or no room left above the history

    const float width = (float) getWidth() - 2.0f * pad;
    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.0f, true));
    g.drawText (title.toUpperCase(), juce::Rectangle<float> (pad, y, labelWidth, 22.0f), juce::Justification::centredLeft);

    g.setColour (colour.isTransparent() ? theme::textDim : colour);
    g.setFont (theme::font (14.5f));
    g.drawFittedText (value, juce::Rectangle<float> (pad + labelWidth, y, width - labelWidth, 22.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.8f);
    return y + 25.0f;
}

float ChordDisplay::paintNoteChips (juce::Graphics& g, float y, const Analysis& a) const
{
    if (a.notes.empty() || y + 26.0f > (float) historyArea.getY() - 4.0f)
        return y;

    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.0f, true));
    g.drawText ("NOTES", juce::Rectangle<float> (pad, y, labelWidth, 26.0f), juce::Justification::centredLeft);

    float x = pad + labelWidth;
    const float right = (float) getWidth() - pad;
    const auto nameFont = theme::font (14.0f, true);
    const auto labelFont = theme::font (12.0f, true);

    for (const auto& note : a.notes)
    {
        const auto name = theme::pretty (note.name, view.glyphs);
        const auto label = theme::pretty (note.label, view.glyphs);
        const float w = theme::textWidth (nameFont, name) + (label.isNotEmpty() ? theme::textWidth (labelFont, label) + 8.0f : 0.0f) + 16.0f;

        if (x + w > right)
        {
            g.setColour (theme::textFaint);
            g.setFont (nameFont);
            g.drawText ("+" + juce::String ((int) a.notes.size()), juce::Rectangle<float> (x, y, 40.0f, 26.0f), juce::Justification::centredLeft);
            break;
        }

        const auto chip = juce::Rectangle<float> (x, y + 1.0f, w, 24.0f);
        const auto tone = note.isRoot ? theme::root : theme::labelColour (note.label, theme::accent);

        g.setColour (tone.withAlpha (0.12f));
        g.fillRoundedRectangle (chip, 6.0f);
        g.setColour (tone.withAlpha (note.isRoot ? 0.9f : 0.35f));
        g.drawRoundedRectangle (chip.reduced (0.5f), 6.0f, note.isRoot ? 1.5f : 1.0f);

        g.setColour (theme::text);
        g.setFont (nameFont);
        g.drawText (name, chip.withTrimmedLeft (8.0f), juce::Justification::centredLeft);

        if (label.isNotEmpty())
        {
            g.setColour (tone);
            g.setFont (labelFont);
            g.drawText (label, chip.withTrimmedRight (8.0f), juce::Justification::centredRight);
        }

        if (note.isBass)
        {
            g.setColour (theme::text.withAlpha (0.55f));
            g.fillRoundedRectangle (chip.getX() + 8.0f, chip.getBottom() - 3.0f, w - 16.0f, 1.5f, 0.75f);
        }

        x += w + 6.0f;
    }

    return y + 32.0f;
}

void ChordDisplay::paintHistory (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.0f, true));
    g.drawText ("HISTORY", area.removeFromLeft (labelWidth), juce::Justification::centredLeft);

    if (view.history.empty())
    {
        g.setFont (theme::font (13.0f));
        g.drawText ("Chords you play will be listed here", area, juce::Justification::centredLeft);
        return;
    }

    area.removeFromRight (64.0f); // clear button
    const auto chipFont = theme::font (14.0f, true);

    // Fit as many of the most recent chords as possible, oldest on the left
    std::vector<std::pair<juce::String, float>> chips;
    float total = 0.0f;

    for (auto it = view.history.rbegin(); it != view.history.rend(); ++it)
    {
        const auto text = theme::pretty (*it, view.glyphs);
        const float w = theme::textWidth (chipFont, text) + 18.0f;

        if (total + w > area.getWidth())
            break;

        total += w + 6.0f;
        chips.insert (chips.begin(), { text, w });
    }

    float x = area.getX();

    for (size_t i = 0; i < chips.size(); ++i)
    {
        const bool latest = i + 1 == chips.size();
        const auto chip = juce::Rectangle<float> (x, area.getCentreY() - 13.0f, chips[i].second, 26.0f);
        g.setColour (latest ? theme::accent.withAlpha (0.16f) : theme::raised);
        g.fillRoundedRectangle (chip, 6.0f);
        g.setColour (latest ? theme::accent.withAlpha (0.6f) : theme::outline);
        g.drawRoundedRectangle (chip.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (latest ? theme::text : theme::textDim);
        g.setFont (chipFont);
        g.drawText (chips[i].first, chip, juce::Justification::centred);
        x += chips[i].second + 6.0f;
    }
}

void ChordDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panel);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

    const bool live = view.analysis.kind != Analysis::Kind::empty;
    const auto& a = live ? view.analysis : view.previous;
    const float width = bounds.getWidth() - 2.0f * pad;
    float y = pad - 4.0f;

    //==============================================================================
    // Chord symbol
    const float symbolHeight = juce::jlimit (48.0f, 84.0f, bounds.getHeight() * 0.15f);
    const auto symbolArea = juce::Rectangle<float> (pad, y, width - 76.0f, symbolHeight);

    if (a.kind == Analysis::Kind::empty)
    {
        g.setColour (theme::textFaint);
        g.setFont (theme::font (symbolHeight * 0.42f));
        g.drawText ("Play some notes", symbolArea, juce::Justification::centredLeft);
        y += symbolHeight + 2.0f;
        g.setFont (theme::font (14.0f));
        g.drawFittedText ("MIDI passes straight through. Click the wheel or the keyboard to send notes.",
                          juce::Rectangle<float> (pad, y, width, 24.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        y += 26.0f + 24.0f;
    }
    else
    {
        const auto symbol = theme::pretty (a.symbol, view.glyphs);
        auto symbolFont = theme::font (symbolHeight, true);
        const float fitted = theme::textWidth (symbolFont, symbol);

        if (fitted > symbolArea.getWidth())
            symbolFont = theme::font (juce::jmax (22.0f, symbolHeight * symbolArea.getWidth() / fitted), true);

        g.setColour (live ? theme::text : theme::textFaint);
        g.setFont (symbolFont);
        g.drawText (symbol, symbolArea, juce::Justification::centredLeft, false);

        if (! live || view.onlyLatched)
        {
            const auto tag = live ? juce::String ("LATCHED") : juce::String ("RELEASED");
            g.setFont (theme::font (10.5f, true));
            const float tagWidth = theme::textWidth (theme::font (10.5f, true), tag) + 12.0f;
            const auto tagArea = juce::Rectangle<float> (pad + juce::jmin (fitted, symbolArea.getWidth()) + 12.0f,
                                                         symbolArea.getCentreY() - 9.0f, tagWidth, 18.0f);
            g.setColour (theme::textFaint.withAlpha (0.25f));
            g.fillRoundedRectangle (tagArea, 4.0f);
            g.setColour (theme::textDim);
            g.drawText (tag, tagArea, juce::Justification::centred);
        }

        y += symbolHeight + 2.0f;

        // Long name (+ roman numeral)
        auto subtitle = juce::String::fromUTF8 (a.longName.c_str());

        if (live && ! view.roman.empty())
            subtitle = theme::pretty (view.roman, view.glyphs) + "  " + juce::String::fromUTF8 ("\xC2\xB7") + "  " + subtitle;

        g.setColour (live ? theme::textDim : theme::textFaint);
        g.setFont (theme::font (17.0f));
        g.drawFittedText (subtitle, juce::Rectangle<float> (pad, y, width, 24.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
        y += 26.0f;

        if (! a.alternatives.empty())
        {
            juce::String alternatives;

            for (const auto& alt : a.alternatives)
                alternatives << (alternatives.isEmpty() ? "" : "   ") << theme::pretty (alt.symbol, view.glyphs);

            g.setColour (theme::textFaint);
            g.setFont (theme::font (13.5f));
            g.drawFittedText ("also  " + alternatives, juce::Rectangle<float> (pad, y, width, 20.0f).toNearestInt(),
                              juce::Justification::centredLeft, 1, 0.85f);
        }

        y += 24.0f;
    }

    //==============================================================================
    // Details
    y += 6.0f;
    g.setColour (theme::outline);
    g.fillRect (pad, y, width, 1.0f);
    y += 12.0f;

    if (live)
    {
        y = paintNoteChips (g, y, a);

        if (a.kind == Analysis::Kind::chord || a.kind == Analysis::Kind::interval)
            y = paintRow (g, y, "Degrees", theme::pretty (a.degrees, view.glyphs));

        if (a.tuning == TuningKind::edo && a.intervalNames.size() > 0)
            y = paintRow (g, y, "Intervals", theme::pretty (a.intervalNames, view.glyphs));

        y = paintRow (g, y, "Size", juce::String::fromUTF8 (a.sizes.c_str()));
    }

    if (view.hasKey && view.isTwelveTet())
    {
        auto keyText = theme::pretty (keyName (view.key, view.accidentals), view.glyphs);
        keyText << (view.keyAutomatic ? "  (detected)" : "  (set)");
        y = paintRow (g, y, "Key", keyText);
    }

    // In 12-TET only well-known readings are worth showing (4:5:6 major triad, 10:12:15:18 minor 7th...);
    // microtonal tunings show any fit, and intervals show their ratio
    const bool knownReading = ! a.ji.name.empty() || a.kind == Analysis::Kind::interval;

    if (live && view.showJi && a.ji.found && (a.tuning != TuningKind::twelveTet || knownReading))
    {
        juce::String ji = juce::String::fromUTF8 (approxSign) + " " + juce::String (a.ji.text);

        if (a.ji.alternative.size() > 0)
            ji << "  =  " << juce::String (a.ji.alternative);

        if (a.ji.name.size() > 0)
            ji << "   " << juce::String (a.ji.name);

        ji << "   " << juce::String::fromUTF8 ("\xC2\xB1") << juce::String (a.ji.maxError, 1) << juce::String::fromUTF8 (centSign);
        y = paintRow (g, y, "Just ratio", ji);
    }

    if (live || view.tuningMode != TuningMode::twelveTet)
    {
        auto tuningText = view.tuningText;

        if (live && view.tuningMode == TuningMode::twelveTet && a.tuning == TuningKind::free)
            tuningText = "12-TET + pitch bend (analysed as free tuning)";
        else if (live && view.tuningMode != TuningMode::twelveTet)
            tuningText << "  " << juce::String::fromUTF8 ("\xC2\xB7") << "  analysed as " << tuningKindName (a);

        y = paintRow (g, y, "Tuning", tuningText, view.tuningMode == TuningMode::twelveTet ? theme::textFaint : theme::textDim);
    }

    juce::ignoreUnused (y);

    //==============================================================================
    paintHistory (g, historyArea.toFloat());

    if (juce::Time::getMillisecondCounter() < copyFlashUntil)
    {
        g.setColour (theme::accent);
        g.setFont (theme::font (12.0f, true));
        g.drawText ("Copied", copyButton.getBounds().translated (0, 28).toFloat(), juce::Justification::centred);
    }
}
} // namespace cv
