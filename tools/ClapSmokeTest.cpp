// Minimal CLAP host: loads the .clap, checks its note ports and that MIDI events pass through.
// Usage: clap_smoke_test "Chord View.clap"

#include <clap/clap.h>

#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <vector>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("  [%s] %s\n", ok ? " ok " : "FAIL", what);

    if (! ok)
        ++failures;
}

struct InputList
{
    std::vector<clap_event_midi_t> events;

    static uint32_t size (const clap_input_events_t* list) { return (uint32_t) static_cast<InputList*> (list->ctx)->events.size(); }

    static const clap_event_header_t* get (const clap_input_events_t* list, uint32_t index)
    {
        return &static_cast<InputList*> (list->ctx)->events[index].header;
    }
};

struct OutputList
{
    std::vector<clap_event_midi_t> midi;
    int otherEvents = 0;

    static bool push (const clap_output_events_t* list, const clap_event_header_t* event)
    {
        auto* self = static_cast<OutputList*> (list->ctx);

        if (event->space_id == CLAP_CORE_EVENT_SPACE_ID && event->type == CLAP_EVENT_MIDI)
            self->midi.push_back (*reinterpret_cast<const clap_event_midi_t*> (event));
        else
            ++self->otherEvents;

        return true;
    }
};

clap_event_midi_t midiEvent (uint32_t time, uint8_t status, uint8_t data1, uint8_t data2)
{
    clap_event_midi_t event {};
    event.header.size = sizeof (event);
    event.header.time = time;
    event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    event.header.type = CLAP_EVENT_MIDI;
    event.port_index = 0;
    event.data[0] = status;
    event.data[1] = data1;
    event.data[2] = data2;
    return event;
}

const void* hostExtension (const clap_host_t*, const char*) { return nullptr; }
void hostRequest (const clap_host_t*) {}
} // namespace

int main (int argc, char* argv[])
{
    if (argc < 2)
    {
        std::printf ("usage: %s <plugin.clap>\n", argv[0]);
        return 2;
    }

    std::printf ("%s\n", argv[1]);
    void* library = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
    check (library != nullptr, "loads");

    if (library == nullptr)
    {
        std::printf ("    %s\n", dlerror());
        return 1;
    }

    const auto* entry = static_cast<const clap_plugin_entry_t*> (dlsym (library, "clap_entry"));
    check (entry != nullptr && entry->init (argv[1]), "clap_entry initialises");

    const auto* factory = static_cast<const clap_plugin_factory_t*> (entry->get_factory (CLAP_PLUGIN_FACTORY_ID));
    check (factory != nullptr && factory->get_plugin_count (factory) == 1, "one plugin in the factory");

    const auto* descriptor = factory->get_plugin_descriptor (factory, 0);
    std::printf ("  %s (%s) %s, features:", descriptor->name, descriptor->id, descriptor->version);

    for (const char* const* feature = descriptor->features; feature != nullptr && *feature != nullptr; ++feature)
        std::printf (" %s", *feature);

    std::printf ("\n");

    const clap_host_t host { CLAP_VERSION, nullptr, "chord-view-clap-test", "", "", "1.0", hostExtension, hostRequest, hostRequest, hostRequest };
    const auto* plugin = factory->create_plugin (factory, &host, descriptor->id);
    check (plugin != nullptr && plugin->init (plugin), "creates and initialises");

    const auto* notePorts = static_cast<const clap_plugin_note_ports_t*> (plugin->get_extension (plugin, CLAP_EXT_NOTE_PORTS));
    check (notePorts != nullptr && notePorts->count (plugin, true) == 1 && notePorts->count (plugin, false) == 1,
           "one note input and one note output");

    const auto* audioPorts = static_cast<const clap_plugin_audio_ports_t*> (plugin->get_extension (plugin, CLAP_EXT_AUDIO_PORTS));
    check (audioPorts == nullptr || (audioPorts->count (plugin, true) == 0 && audioPorts->count (plugin, false) == 0),
           "no audio ports (MIDI effect)");

    check (plugin->activate (plugin, 48000.0, 32, 512), "activates");
    check (plugin->start_processing (plugin), "starts processing");

    InputList input;
    input.events = { midiEvent (0, 0x90, 60, 100), midiEvent (10, 0x90, 64, 90), midiEvent (20, 0x90, 67, 80), midiEvent (100, 0x80, 60, 0) };
    const clap_input_events_t inEvents { &input, InputList::size, InputList::get };

    OutputList output;
    const clap_output_events_t outEvents { &output, OutputList::push };

    clap_process_t process {};
    process.steady_time = 0;
    process.frames_count = 512;
    process.in_events = &inEvents;
    process.out_events = &outEvents;

    const auto status = plugin->process (plugin, &process);
    check (status != CLAP_PROCESS_ERROR, "processes a block");

    bool same = output.midi.size() == input.events.size();

    for (size_t i = 0; same && i < output.midi.size(); ++i)
        same = std::memcmp (output.midi[i].data, input.events[i].data, 3) == 0 && output.midi[i].header.time == input.events[i].header.time;

    check (same, "MIDI out == MIDI in");

    if (! same)
        for (const auto& event : output.midi)
            std::printf ("    out @%u: %02x %02x %02x\n", event.header.time, event.data[0], event.data[1], event.data[2]);

    plugin->stop_processing (plugin);
    plugin->deactivate (plugin);
    plugin->destroy (plugin);
    entry->deinit();
    dlclose (library);

    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
