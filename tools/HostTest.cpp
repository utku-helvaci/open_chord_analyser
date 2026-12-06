// Loads the built plugin through JUCE's hosting layer (VST3 and LV2), the way a DAW would, and
// checks that it passes MIDI through unchanged, saves and restores its state, and opens its editor.
// Usage: ChordViewHostTest <plugin.vst3 | plugin.lv2 | LV2 URI>...

#include <juce_audio_processors/juce_audio_processors.h>

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::printf ("  [%s] %s\n", ok ? " ok " : "FAIL", what.toRawUTF8());

    if (! ok)
        ++failures;
}

juce::MidiBuffer testInput()
{
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), 10);
    midi.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 80), 20);
    midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 30);
    midi.addEvent (juce::MidiMessage::pitchWheel (2, 9000), 40);
    midi.addEvent (juce::MidiMessage::noteOff (1, 60), 100);
    return midi;
}

juce::StringArray describe (const juce::MidiBuffer& midi)
{
    juce::StringArray lines;

    for (const auto metadata : midi)
        lines.add (juce::String (metadata.samplePosition) + ": " + metadata.getMessage().getDescription());

    return lines;
}

void testPlugin (juce::AudioPluginFormatManager& manager, const juce::String& path)
{
    std::printf ("%s\n", path.toRawUTF8());

    juce::OwnedArray<juce::PluginDescription> types;

    for (auto* format : manager.getFormats())
        if (format->fileMightContainThisPluginType (path))
            format->findAllTypesForFile (types, path);

    check (! types.isEmpty(), "plugin found");

    if (types.isEmpty())
        return;

    const auto& description = *types[0];
    std::printf ("  %s, %s, version %s, by %s\n", description.name.toRawUTF8(), description.pluginFormatName.toRawUTF8(),
                 description.version.toRawUTF8(), description.manufacturerName.toRawUTF8());

    juce::String error;
    auto instance = manager.createPluginInstance (description, 48000.0, 512, error);
    check (instance != nullptr, "instantiates" + (error.isNotEmpty() ? " (" + error + ")" : juce::String()));

    if (instance == nullptr)
        return;

    check (instance->acceptsMidi(), "accepts MIDI");
    check (instance->producesMidi(), "produces MIDI");

    instance->prepareToPlay (48000.0, 512);
    const int channels = juce::jmax (1, instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels());
    juce::AudioBuffer<float> audio (channels, 512);

    for (int block = 0; block < 3; ++block)
    {
        audio.clear();
        const auto input = testInput();
        auto midi = input;
        instance->processBlock (audio, midi);
        const auto in = describe (input), out = describe (midi);
        check (in == out, "block " + juce::String (block + 1) + ": MIDI out == MIDI in (" + juce::String (midi.getNumEvents()) + " events)");

        if (in != out)
            std::printf ("    in:  %s\n    out: %s\n", in.joinIntoString (" | ").toRawUTF8(), out.joinIntoString (" | ").toRawUTF8());
    }

    juce::MidiBuffer silence;
    instance->processBlock (audio, silence);
    check (silence.isEmpty(), "adds no MIDI of its own");

    juce::MemoryBlock state;
    instance->getStateInformation (state);
    check (state.getSize() > 0, "saves its state (" + juce::String ((int) state.getSize()) + " bytes)");
    instance->setStateInformation (state.getData(), (int) state.getSize());

    juce::MemoryBlock again;
    instance->getStateInformation (again);
    check (again == state, "state survives a save/restore round trip");

    if (instance->hasEditor())
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (instance->createEditorAndMakeActive());
        check (editor != nullptr, "editor opens");

        if (editor != nullptr)
            check (editor->getWidth() == 1000 && editor->getHeight() == 620,
                   "editor size " + juce::String (editor->getWidth()) + "x" + juce::String (editor->getHeight()));
    }

    instance->releaseResources();
}
} // namespace

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager manager;
    juce::addDefaultFormatsToManager (manager);

    for (int i = 1; i < argc; ++i)
    {
        // LV2 plugins can also be given by URI (how hosts find installed ones, e.g. urn:chordview:chord-view)
        const juce::String arg (argv[i]);
        const bool isUri = arg.startsWith ("urn:") || arg.startsWith ("http://") || arg.startsWith ("https://");
        testPlugin (manager, isUri ? arg : juce::File::getCurrentWorkingDirectory().getChildFile (arg).getFullPathName());
    }

    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
