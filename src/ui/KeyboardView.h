#pragma once

#include "ViewState.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cv
{
/** Piano keyboard (or EDO step strip) with the sounding notes lit. */
class KeyboardView final : public juce::Component
{
public:
    KeyboardView();

    void update (const ViewState&);

    /** Audition: either a raw MIDI key (MIDI-keys view) or a pitch in MIDI-cents. */
    std::function<void (int midiKey)> onPressKey;
    std::function<void (double cents)> onPressPitch;
    std::function<void()> onRelease;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    struct Lit
    {
        int position = 0;       // MIDI key (piano) or EDO step relative to C4 (strip)
        double exact = 0.0;     // exact position in the same units (for cent markers)
        juce::Colour colour;
        juce::String label;
        float strength = 1.0f;  // dimmer when only latched
    };

    bool isStrip() const noexcept;
    void rebuild();

    // Piano geometry
    juce::Rectangle<float> keysArea() const;
    juce::Rectangle<float> pianoKey (int note) const;
    float pianoCentre (int note) const;
    int pianoNoteAt (juce::Point<float>) const;
    int whiteCount() const;

    // Strip geometry
    juce::Rectangle<float> stripKey (int step) const;
    int stripStepAt (juce::Point<float>) const;

    void paintPiano (juce::Graphics&);
    void paintStrip (juce::Graphics&);
    void paintMarker (juce::Graphics&, float x, const Lit&);
    void press (juce::Point<float>);

    ViewState view;
    std::vector<Lit> lit;
    int low = 21, high = 108;     // piano range
    int stripFirst = -31, stripCount = 93; // strip range in steps relative to C4
    int hoverPosition = -1000, pressedPosition = -1000;

    static constexpr float labelStrip = 20.0f;
};
} // namespace cv
