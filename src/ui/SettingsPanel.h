#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cv
{
class ChordViewProcessor;

/** Overlay with every option, bound to the processor's settings tree. */
class SettingsPanel final : public juce::Component,
                            private juce::ValueTree::Listener,
                            private juce::ChangeListener
{
public:
    explicit SettingsPanel (ChordViewProcessor&);
    ~SettingsPanel() override;

    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

    /** Opens a file chooser for a Scala scale (.scl) or keyboard mapping (.kbm). */
    void loadScalaFile (bool keyboardMapping);

private:
    struct Row
    {
        juce::String title;
        juce::Component* control = nullptr;
        std::unique_ptr<juce::Label> label;
        int column = 0;
        bool header = false;
        std::function<bool()> visible;
    };

    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshUpdates(); }
    void refreshUpdates();

    juce::ComboBox& addCombo (int column, const juce::String& title, const juce::Identifier& id, const juce::StringArray& items,
                              const juce::String& tooltip);
    juce::ToggleButton& addToggle (int column, const juce::String& title, const juce::Identifier& id, const juce::String& tooltip);
    juce::Slider& addSlider (int column, const juce::String& title, const juce::Identifier& id, double min, double max, double step,
                             const juce::String& suffix, const juce::String& tooltip, std::function<bool()> visible = {});
    void addHeader (int column, const juce::String& title);

    ChordViewProcessor& processor;
    std::vector<Row> rows;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles;
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::pair<juce::Component*, juce::Identifier>> bindings;

    juce::TextButton loadScl { "Load .scl" }, loadKbm { "Load .kbm" }, clearKbm { "Clear map" };
    juce::Component scalaButtons;
    juce::Label scalaInfo;
    juce::ToggleButton updateToggle { "Check for updates" };
    juce::Component updateRow;
    juce::Label updateStatus;
    juce::TextButton checkNowButton { "Check now" };
    juce::TextButton closeButton { "Done" };
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace cv
