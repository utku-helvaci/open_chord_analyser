#pragma once

#include "ViewState.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cv
{
/** Circle-of-fifths chord wheel (12-TET), or a pitch-class wheel for any tuning. */
class ChordWheel final : public juce::Component
{
public:
    ChordWheel();

    void update (const ViewState&);

    /** Audition: pitches in MIDI-cents to send while the mouse is held. */
    std::function<void (const std::vector<double>&)> onPress;
    std::function<void()> onRelease;
    std::function<void (int keyIndex)> onSetKey; // Key::index(), or -1 for automatic
    std::function<void (WheelMode)> onSetMode;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    enum class Ring
    {
        none,
        major,
        minor,
        diminished,
        pitch
    };

    struct Hit
    {
        Ring ring = Ring::none;
        int position = -1; // fifths position (chord wheel) or step / semitone (pitch wheel)

        bool operator== (const Hit&) const = default;
    };

    struct PitchLayout
    {
        int count = 12;      // positions on the wheel
        int rings = 1;       // EDO chains of fifths that don't connect
        bool fifths = false; // ordered by fifths
        bool free = false;   // continuous (no EDO): only 12 reference ticks
    };

    bool showsChordWheel() const noexcept;
    PitchLayout pitchLayout() const;
    void stepPlacement (const PitchLayout&, int step, int& ring, float& angle) const;
    float ringRadius (const PitchLayout&, int ring) const;

    Hit findHit (juce::Point<float>) const;
    void showMenu (const Hit&);

    void paintChordWheel (juce::Graphics&);
    void paintPitchWheel (juce::Graphics&);
    void paintCentre (juce::Graphics&, float radius);

    juce::Point<float> polar (float radius, float angle) const;

    ViewState view;
    Hit hover, pressed;
    juce::Point<float> centre;
    float radius = 100.0f;
};
} // namespace cv
