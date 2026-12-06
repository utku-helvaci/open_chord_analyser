#pragma once

#include "ViewState.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cv
{
/** The chord name, its details and the chord history. */
class ChordDisplay final : public juce::Component
{
public:
    ChordDisplay();

    void update (const ViewState&);

    std::function<void()> onClearHistory;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void copySymbol();
    float paintRow (juce::Graphics&, float y, const juce::String& title, const juce::String& value,
                    juce::Colour colour = {}) const;
    float paintNoteChips (juce::Graphics&, float y, const Analysis&) const;
    void paintHistory (juce::Graphics&, juce::Rectangle<float>) const;

    ViewState view;
    juce::TextButton copyButton { "Copy" }, clearButton { "Clear" };
    juce::Rectangle<int> historyArea;
    juce::String copiedFlash;
    uint32_t copyFlashUntil = 0;

    static constexpr float pad = 22.0f;
    static constexpr float labelWidth = 86.0f;
};
} // namespace cv
