// Renders the plugin editor to PNG files for a set of scenarios, without a DAW or a window.
// Usage: ChordViewSnapshot <output-directory>

#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"
#include "plugin/Settings.h"

#include <juce_gui_basics/juce_gui_basics.h>

using namespace cv;

namespace
{
using Messages = std::vector<juce::MidiMessage>;

struct Scenario
{
    juce::String file;
    std::function<void (ChordViewProcessor&)> configure;
    std::vector<Messages> steps; // processed one after another, with a few UI frames in between
    bool settingsOpen = false;
    int width = 1000, height = 620;
    juce::String latestRelease {}; // pretend GitHub reported this version (empty: up to date)
};

/** Writes the update checker's cache as if GitHub had just been asked, so it never goes online. */
void seedUpdateCache (const juce::String& latestRelease)
{
    juce::PropertiesFile cache (UpdateChecker::storeOptions());
    cache.setValue ("checkForUpdates", true);
    cache.setValue ("lastUpdateCheck", juce::String (juce::Time::currentTimeMillis()));
    cache.setValue ("latestVersion", latestRelease);
    cache.setValue ("latestReleaseUrl", "https://github.com/example/chord-view-snapshot/releases/latest");
    cache.saveIfNeeded();
}

Messages notesOn (std::initializer_list<int> keys, int channel = 1)
{
    Messages messages;

    for (const int key : keys)
        messages.push_back (juce::MidiMessage::noteOn (channel, key, (juce::uint8) 100));

    return messages;
}

Messages notesOff (std::initializer_list<int> keys, int channel = 1)
{
    Messages messages;

    for (const int key : keys)
        messages.push_back (juce::MidiMessage::noteOff (channel, key));

    return messages;
}

Messages join (std::initializer_list<Messages> parts)
{
    Messages all;

    for (const auto& part : parts)
        all.insert (all.end(), part.begin(), part.end());

    return all;
}

/** Pitch-bend value for a bend in cents, given a range in semitones. */
int bendValue (double cents, double rangeSemitones)
{
    return juce::jlimit (0, 16383, 8192 + (int) std::lround (cents / (rangeSemitones * 100.0) * 8192.0));
}

const char* justScale = "! ji7.scl\n7-limit just intonation\n12\n16/15\n9/8\n6/5\n5/4\n4/3\n7/5\n3/2\n8/5\n5/3\n7/4\n15/8\n2/1\n";

void render (const juce::File& directory, const Scenario& scenario)
{
    seedUpdateCache (scenario.latestRelease);
    ChordViewProcessor processor;

    if (scenario.configure)
        scenario.configure (processor);

    processor.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> base (processor.createEditor());
    auto* editor = dynamic_cast<ChordViewEditor*> (base.get());
    editor->setSize (scenario.width, scenario.height);

    double time = 1.0;

    for (const auto& step : scenario.steps)
    {
        juce::AudioBuffer<float> audio (0, 512);
        juce::MidiBuffer midi;

        for (const auto& message : step)
            midi.addEvent (message, 0);

        processor.processBlock (audio, midi);

        // A second of UI frames per step: lets the key detector and the chord history settle
        for (int frame = 0; frame < 30; ++frame)
            editor->refreshNow (time += 1.0 / 30.0);
    }

    if (scenario.settingsOpen)
        editor->showSettings (true);

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    const auto file = directory.getChildFile (scenario.file);
    file.deleteFile();

    if (juce::FileOutputStream out (file); out.openedOk())
        juce::PNGImageFormat().writeImageToStream (image, out);

    std::string history;

    for (const auto& entry : processor.engine().history())
        history += (history.empty() ? "" : " > ") + entry.symbol;

    std::printf ("%-28s %-12s history: %s\n", scenario.file.toRawUTF8(), processor.engine().analysis().symbol.c_str(), history.c_str());
}
} // namespace

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto directory = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "snapshots");
    directory.createDirectory();

    const std::vector<Scenario> scenarios {
        // ii-V-I with a turnaround: history, key detection, roman numerals, the chord wheel's key window
        { "01_progression.png",
          {},
          { notesOn ({ 57, 60, 64, 67 }),
            join ({ notesOff ({ 57, 60, 64, 67 }), notesOn ({ 50, 60, 65, 69 }) }),
            join ({ notesOff ({ 50, 60, 65, 69 }), notesOn ({ 43, 59, 62, 65 }) }),
            join ({ notesOff ({ 43, 59, 62, 65 }), notesOn ({ 52, 60, 67, 71, 74 }) }) } },

        { "02_altered_jazz.png",
          [] (ChordViewProcessor& p) { p.setSetting (settings::jazzSymbols, true); },
          { notesOn ({ 43, 53, 59, 63, 70 }) } },

        // 31-EDO harmonic seventh: C E G vBb
        { "03_edo31_harmonic7.png",
          [] (ChordViewProcessor& p) {
              p.setSetting (settings::tuningMode, 1);
              p.setSetting (settings::edoSize, 31);
              p.setSetting (settings::wheelMode, 1);
          },
          { notesOn ({ 60, 70, 78, 85 }) } },

        // 24-EDO neutral triad on a chromatic pitch wheel
        { "04_edo24_neutral.png",
          [] (ChordViewProcessor& p) {
              p.setSetting (settings::tuningMode, 1);
              p.setSetting (settings::edoSize, 24);
              p.setSetting (settings::wheelMode, 2);
          },
          { notesOn ({ 60, 67, 74 }) } },

        // Just intonation from a Scala file: 4:5:6:7
        { "05_scala_just.png",
          [] (ChordViewProcessor& p) {
              p.setSetting (settings::sclText, juce::String (justScale));
              p.setSetting (settings::sclName, "ji7.scl");
              p.setSetting (settings::tuningMode, 2);
          },
          { notesOn ({ 48, 64, 67, 70 }) } },

        // 12-TET with MPE pitch bend: the 3rd and 7th bent to just intonation
        { "06_mpe_pitchbend.png",
          [] (ChordViewProcessor& p) {
              p.setSetting (settings::pitchBend, true);
              p.setSetting (settings::mpe, true);
          },
          { join ({ notesOn ({ 60 }, 2), notesOn ({ 64 }, 3), notesOn ({ 67 }, 4), notesOn ({ 70 }, 5),
                    { juce::MidiMessage::pitchWheel (3, bendValue (-13.7, 48.0)), juce::MidiMessage::pitchWheel (5, bendValue (-31.2, 48.0)) } }) } },

        { "07_settings.png", {}, { notesOn ({ 60, 64, 67 }) }, true },

        { "08_empty.png", {}, {} },

        { "09_small_window.png", {}, { notesOn ({ 50, 57, 60, 65, 69 }) }, false, 760, 500 },

        { "10_edo31_settings.png",
          [] (ChordViewProcessor& p) {
              p.setSetting (settings::tuningMode, 1);
              p.setSetting (settings::edoSize, 31);
          },
          { notesOn ({ 60, 69, 78, 87 }) }, true },

        // A newer release on GitHub shows an update button in the header
        { "12_update_available.png", {}, { notesOn ({ 55, 59, 62, 65 }) }, false, 1000, 620, "0.2.0" },
        { "13_update_narrow.png", [] (ChordViewProcessor& p) { p.setSetting (settings::tuningMode, 1); },
          { notesOn ({ 60, 70, 78 }) }, true, 760, 500, "0.2.0" },

        // Letting go of a chord one note at a time must not add the leftovers to the history
        { "11_release_history.png",
          {},
          { notesOn ({ 48, 64, 67, 71 }), notesOff ({ 71 }), notesOff ({ 67 }), notesOff ({ 64 }), notesOff ({ 48 }),
            notesOn ({ 57, 60, 64 }) } },
    };

    for (const auto& scenario : scenarios)
        render (directory, scenario);

    return 0;
}
