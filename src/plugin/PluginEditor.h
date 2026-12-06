#pragma once

#include "PluginProcessor.h"
#include "ui/ChordDisplay.h"
#include "ui/ChordWheel.h"
#include "ui/KeyboardView.h"
#include "ui/LookAndFeel.h"
#include "ui/SettingsPanel.h"

namespace cv
{
class ChordViewEditor final : public juce::AudioProcessorEditor,
                              private juce::Timer,
                              private juce::ValueTree::Listener
{
public:
    explicit ChordViewEditor (ChordViewProcessor&);
    ~ChordViewEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Runs one UI frame now (the timer does this 30 times a second; the screenshot tool calls it directly). */
    void refreshNow (double nowSeconds);
    void showSettings (bool shouldShow);

private:
    void timerCallback() override;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void refreshUpdateButton();

    ViewState makeViewState() const;
    void pushView();
    void refreshHeader();
    void startAudition (const std::vector<double>& pitches);
    void stopAudition();

    ChordViewProcessor& proc;
    ChordViewLookAndFeel lookAndFeel;

    ChordDisplay display;
    ChordWheel wheel;
    KeyboardView keyboard;
    SettingsPanel settingsPanel;

    juce::ComboBox channelBox, tuningBox;
    juce::ToggleButton latchButton { "Latch" };
    juce::Slider edoSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::TextButton loadButton { "Load .scl" }, settingsButton { "Settings" }, updateButton;
    juce::TooltipWindow tooltips { this, 700 };

    std::vector<int> auditionKeys;
    int auditionChannel = 1;
    bool viewDirty = true;
    bool rememberSize = false; // only once the stored size has been applied
    bool titleHidden = false;  // the update button took the title's place (narrow window)
    UpdateChecker::Status lastUpdateStatus = UpdateChecker::Status::unknown;
    uint32_t lastVersion = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordViewEditor)
};
} // namespace cv
