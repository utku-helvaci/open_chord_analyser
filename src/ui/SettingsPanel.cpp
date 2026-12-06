#include "SettingsPanel.h"

#include "Theme.h"
#include "core/Key.h"
#include "plugin/PluginProcessor.h"
#include "plugin/Settings.h"

namespace cv
{
namespace
{
    juce::StringArray keyNames()
    {
        juce::StringArray names { "Detect automatically" };

        for (int i = 0; i < 24; ++i)
            names.add (theme::pretty (keyName (Key::fromIndex (i), AccidentalPref::automatic), true));

        return names;
    }

    juce::StringArray channelNames (bool withAll)
    {
        juce::StringArray names;

        if (withAll)
            names.add ("All channels");

        for (int i = 1; i <= 16; ++i)
            names.add ("Channel " + juce::String (i));

        return names;
    }
} // namespace

SettingsPanel::SettingsPanel (ChordViewProcessor& p)
    : processor (p)
{
    using namespace settings;
    const auto mode = [this] { return (int) processor.getSetting (tuningMode); };

    addHeader (0, "Display");
    addCombo (0, "Accidentals", accidentals, { "Automatic", "Sharps", "Flats" },
              "Automatic spells notes from the chord (C7 has Bb, D has F#)");
    addCombo (0, "Chord symbols", jazzSymbols, { "Standard (maj7, m7b5)", "Jazz (\xCE\x94" "7, \xC3\xB8" "7)" },
              "How chord qualities are written");
    addToggle (0, juce::String::fromUTF8 ("\xE2\x99\xAF / \xE2\x99\xAD glyphs"), prettyAccidentals, "Use music symbols instead of # and b");
    addToggle (0, "Just-intonation ratios", showJi, "Show the simplest harmonic-series reading of the chord, e.g. 4:5:6:7");
    addCombo (0, "Keyboard", keyboardView, { "Automatic", "Piano (sounding pitch)", "Piano (MIDI keys)", "EDO step strip" },
              "Automatic shows a step strip for EDOs and a piano otherwise");
    addCombo (0, "Keyboard range", keyboardRange, { "88 keys", "128 keys (full MIDI)", "61 keys", "49 keys" }, "Piano range");
    addCombo (0, "Wheel", wheelMode, { "Chord wheel (circle of fifths)", "Pitch wheel by fifths", "Pitch wheel chromatic" },
              "The chord wheel needs 12-TET; other tunings use a pitch wheel");
    addCombo (0, "Key", keyMode, keyNames(), "Key used for roman numerals and the chord wheel window");

    addHeader (1, "Input");
    addCombo (1, "MIDI channel", channel, channelNames (true), "Only analyse notes on this channel (all MIDI still passes through)");
    addToggle (1, "Sustain pedal holds notes", sustainPedal, "Notes held by the sustain pedal (CC64) still count");
    addToggle (1, "Latch last chord", latch, "Keep showing the last chord after you let go");
    addToggle (1, "Follow pitch bend", pitchBend, "Include pitch bend in the analysis (bent notes are analysed microtonally)");
    addSlider (1, "Bend range", bendRange, 1.0, 96.0, 1.0, " st", "Pitch-bend range in semitones, unless set by RPN 0 / MPE",
               [this] { return (bool) processor.getSetting (settings::pitchBend); });
    addToggle (1, "MPE", mpe, "Per-note pitch bend on member channels 2-16 (48 semitones unless set)");
    addSlider (1, "In-tune tolerance", tolerance, 2.0, 45.0, 1.0, juce::String::fromUTF8 (" \xC2\xA2"),
               "Free tunings: deviations up to this from 12-TET count as in tune (bigger ones get ^ / v)");

    // Updates (a per-computer preference, not stored in the session)
    addHeader (1, "Updates");
    updateToggle.setTooltip ("Once a day, when this window opens, ask GitHub whether a newer release is out");
    updateToggle.onClick = [this] { processor.updates().setEnabled (updateToggle.getToggleState()); };
    addAndMakeVisible (updateToggle);
    rows.push_back ({ "Check for updates", &updateToggle, nullptr, 1, false, {} });

    updateStatus.setColour (juce::Label::textColourId, theme::textDim);
    updateStatus.setFont (theme::font (12.5f));
    updateStatus.setMinimumHorizontalScale (0.7f);
    checkNowButton.onClick = [this] { processor.updates().checkNow(); };
    updateRow.addAndMakeVisible (updateStatus);
    updateRow.addAndMakeVisible (checkNowButton);
    addAndMakeVisible (updateRow);
    rows.push_back ({ "", &updateRow, nullptr, 1, false, {} });
    processor.updates().addChangeListener (this);

    addHeader (2, "Tuning");
    addCombo (2, "Tuning", tuningMode, { "12-TET", "EDO", "Scala file", "MTS-ESP" },
              "How MIDI keys map to pitches. Use the same tuning as your synth.");
    addSlider (2, "EDO divisions", edoSize, 5.0, 99.0, 1.0, "", "Equal divisions of the octave",
               [mode] { return mode() == 1; });
    addSlider (2, "Key playing C4", edoReferenceKey, 0.0, 127.0, 1.0, "", "MIDI key that plays C4 (261.6 Hz) in EDO mode",
               [mode] { return mode() == 1; });

    loadScl.onClick = [this] { loadScalaFile (false); };
    loadKbm.onClick = [this] { loadScalaFile (true); };
    clearKbm.onClick = [this] {
        processor.setSetting (settings::kbmText, juce::String());
        processor.setSetting (settings::kbmName, juce::String());
    };
    scalaButtons.addAndMakeVisible (loadScl);
    scalaButtons.addAndMakeVisible (loadKbm);
    scalaButtons.addAndMakeVisible (clearKbm);
    addAndMakeVisible (scalaButtons);
    rows.push_back ({ "Scala", &scalaButtons, nullptr, 2, false, [mode] { return mode() == 2; } });

    scalaInfo.setColour (juce::Label::textColourId, theme::textDim);
    scalaInfo.setFont (theme::font (12.5f));
    scalaInfo.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (scalaInfo);
    rows.push_back ({ "", &scalaInfo, nullptr, 2, false, [mode] { return mode() >= 2; } });

    addHeader (2, "Audition");
    addToggle (2, "Click to play", audition, "Clicking the wheel or keyboard sends notes to the MIDI output");
    addCombo (2, "Output channel", auditionChannel, channelNames (false), "MIDI channel for clicked notes");
    addSlider (2, "Velocity", auditionVelocity, 1.0, 127.0, 1.0, "", "Velocity for clicked notes");

    closeButton.onClick = [this] {
        if (onClose)
            onClose();
    };
    addAndMakeVisible (closeButton);

    processor.settingsTree().addListener (this);
    refresh();
}

SettingsPanel::~SettingsPanel()
{
    processor.updates().removeChangeListener (this);
    processor.settingsTree().removeListener (this);
}

void SettingsPanel::addHeader (int column, const juce::String& title)
{
    rows.push_back ({ title, nullptr, nullptr, column, true, {} });
}

juce::ComboBox& SettingsPanel::addCombo (int column, const juce::String& title, const juce::Identifier& id,
                                         const juce::StringArray& items, const juce::String& tooltip)
{
    auto& box = *combos.emplace_back (std::make_unique<juce::ComboBox>());
    box.addItemList (items, 1);
    box.setTooltip (tooltip);
    box.onChange = [this, &box, id] {
        // Booleans stored as combos (symbol style) and ints share this path
        const int index = box.getSelectedItemIndex();

        if (id == settings::jazzSymbols)
            processor.setSetting (id, index == 1);
        else if (id == settings::auditionChannel)
            processor.setSetting (id, index + 1);
        else
            processor.setSetting (id, index);
    };
    addAndMakeVisible (box);
    bindings.emplace_back (&box, id);

    auto label = std::make_unique<juce::Label> (juce::String(), title);
    addAndMakeVisible (*label);
    rows.push_back ({ title, &box, std::move (label), column, false, {} });
    return box;
}

juce::ToggleButton& SettingsPanel::addToggle (int column, const juce::String& title, const juce::Identifier& id, const juce::String& tooltip)
{
    auto& toggle = *toggles.emplace_back (std::make_unique<juce::ToggleButton> (title));
    toggle.setTooltip (tooltip);
    toggle.onClick = [this, &toggle, id] { processor.setSetting (id, toggle.getToggleState()); };
    addAndMakeVisible (toggle);
    bindings.emplace_back (&toggle, id);
    rows.push_back ({ title, &toggle, nullptr, column, false, {} });
    return toggle;
}

juce::Slider& SettingsPanel::addSlider (int column, const juce::String& title, const juce::Identifier& id, double min, double max,
                                        double step, const juce::String& suffix, const juce::String& tooltip, std::function<bool()> visible)
{
    auto& slider = *sliders.emplace_back (std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
    slider.setRange (min, max, step);
    slider.setTextValueSuffix (suffix);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
    slider.setTooltip (tooltip);
    slider.onValueChange = [this, &slider, id] { processor.setSetting (id, slider.getValue()); };
    addAndMakeVisible (slider);
    bindings.emplace_back (&slider, id);

    auto label = std::make_unique<juce::Label> (juce::String(), title);
    addAndMakeVisible (*label);
    rows.push_back ({ title, &slider, std::move (label), column, false, std::move (visible) });
    return slider;
}

void SettingsPanel::refresh()
{
    for (auto& [component, id] : bindings)
    {
        const auto value = processor.getSetting (id);

        if (auto* box = dynamic_cast<juce::ComboBox*> (component))
        {
            int index = (int) value;

            if (id == settings::jazzSymbols)
                index = (bool) value ? 1 : 0;
            else if (id == settings::auditionChannel)
                index = (int) value - 1;

            box->setSelectedItemIndex (index, juce::dontSendNotification);
        }
        else if (auto* toggle = dynamic_cast<juce::ToggleButton*> (component))
        {
            toggle->setToggleState ((bool) value, juce::dontSendNotification);
        }
        else if (auto* slider = dynamic_cast<juce::Slider*> (component))
        {
            slider->setValue ((double) value, juce::dontSendNotification);
        }
    }

    const auto scl = processor.getSetting (settings::sclName).toString();
    const auto kbm = processor.getSetting (settings::kbmName).toString();
    const int mode = (int) processor.getSetting (settings::tuningMode);

    if (mode == 3)
        scalaInfo.setText (processor.mtsSupported() ? processor.tuning().description() : "Built without MTS-ESP", juce::dontSendNotification);
    else
        scalaInfo.setText ((scl.isNotEmpty() ? scl : juce::String ("no scale loaded")) + (kbm.isNotEmpty() ? "  +  " + kbm : juce::String()),
                           juce::dontSendNotification);

    clearKbm.setEnabled (kbm.isNotEmpty());
    refreshUpdates();
    resized();
}

void SettingsPanel::refreshUpdates()
{
    auto& updates = processor.updates();
    const auto info = updates.getInfo();
    const bool configured = info.status != UpdateChecker::Status::notConfigured;

    updateToggle.setEnabled (configured);
    updateToggle.setToggleState (updates.isEnabled(), juce::dontSendNotification);
    checkNowButton.setEnabled (configured && info.status != UpdateChecker::Status::checking);
    updateStatus.setText ("v" + UpdateChecker::currentVersion() + juce::String::fromUTF8 ("  \xC2\xB7  ") + UpdateChecker::describe (info),
                          juce::dontSendNotification);
    updateStatus.setTooltip (updateStatus.getText());
}

void SettingsPanel::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& id)
{
    if (id != settings::editorWidth && id != settings::editorHeight)
        refresh();
}

void SettingsPanel::loadScalaFile (bool keyboardMapping)
{
    chooser = std::make_unique<juce::FileChooser> (keyboardMapping ? "Load a Scala keyboard mapping" : "Load a Scala scale",
                                                   juce::File(), keyboardMapping ? "*.kbm" : "*.scl");

    juce::Component::SafePointer<SettingsPanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, keyboardMapping] (const juce::FileChooser& fc) {
                              if (safe == nullptr)
                                  return;

                              const auto file = fc.getResult();

                              if (! file.existsAsFile())
                                  return;

                              auto& proc = safe->processor;
                              const auto text = file.loadFileAsString();

                              if (keyboardMapping)
                              {
                                  proc.setSetting (settings::kbmText, text);
                                  proc.setSetting (settings::kbmName, file.getFileName());
                              }
                              else
                              {
                                  proc.setSetting (settings::sclText, text);
                                  proc.setSetting (settings::sclName, file.getFileName());
                                  proc.setSetting (settings::tuningMode, 2);
                              }
                          });
}

void SettingsPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panel);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

    g.setColour (theme::text);
    g.setFont (theme::font (18.0f, true));
    g.drawText ("Settings", juce::Rectangle<float> (22.0f, 14.0f, 300.0f, 26.0f), juce::Justification::centredLeft);
}

void SettingsPanel::resized()
{
    auto area = getLocalBounds().reduced (22, 0).withTrimmedTop (50).withTrimmedBottom (16);
    closeButton.setBounds (getWidth() - 22 - 72, 14, 72, 26);

    const int gapBetweenColumns = 24;
    const int columnWidth = (area.getWidth() - 2 * gapBetweenColumns) / 3;
    const int rowHeight = juce::jlimit (22, 30, area.getHeight() / 13);

    std::array<int, 3> y { area.getY(), area.getY(), area.getY() };

    for (auto& row : rows)
    {
        const int x = area.getX() + row.column * (columnWidth + gapBetweenColumns);
        auto& rowY = y[(size_t) row.column];

        if (row.header)
        {
            if (row.label == nullptr)
            {
                row.label = std::make_unique<juce::Label> (juce::String(), row.title.toUpperCase());
                row.label->setFont (theme::font (11.5f, true));
                row.label->setColour (juce::Label::textColourId, theme::accent);
                addAndMakeVisible (*row.label);
            }

            row.label->setBounds (x - 4, rowY, columnWidth, rowHeight - 4);
            rowY += rowHeight - 2;
            continue;
        }

        const bool visible = row.visible == nullptr || row.visible();

        if (row.control != nullptr)
            row.control->setVisible (visible);

        if (row.label != nullptr)
            row.label->setVisible (visible);

        if (! visible)
            continue;

        const auto rowArea = juce::Rectangle<int> (x, rowY, columnWidth, rowHeight - 4);

        if (row.label != nullptr)
        {
            row.label->setColour (juce::Label::textColourId, theme::textDim);
            row.label->setBounds (rowArea.withWidth (columnWidth * 2 / 5));
            row.control->setBounds (rowArea.withTrimmedLeft (columnWidth * 2 / 5));
        }
        else if (row.control != nullptr)
        {
            row.control->setBounds (rowArea);
        }

        rowY += rowHeight;
    }

    // Update status and its button share one row
    auto statusRow = updateRow.getLocalBounds();
    checkNowButton.setBounds (statusRow.removeFromRight (92));
    updateStatus.setBounds (statusRow.withTrimmedRight (6));

    // Scala buttons share one row
    auto buttons = scalaButtons.getLocalBounds();
    const int third = buttons.getWidth() / 3;
    loadScl.setBounds (buttons.removeFromLeft (third).reduced (2, 0));
    loadKbm.setBounds (buttons.removeFromLeft (third).reduced (2, 0));
    clearKbm.setBounds (buttons.reduced (2, 0));
}
} // namespace cv
