#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "Settings.h"

#if CHORDVIEW_HAS_MTS_ESP
    #include <libMTSClient.h>
#endif

namespace cv
{
ChordViewProcessor::ChordViewProcessor()
    : AudioProcessor (BusesProperties()), // MIDI only: no audio buses
      tree (settings::makeDefaults())
{
    rpnMsb.fill (127);
    rpnLsb.fill (127);

#if CHORDVIEW_HAS_MTS_ESP
    mts = MTS_RegisterClient();
    tuningProvider.setMtsClient (mts);
#endif

    tree.addListener (this);
    applySettings();
}

ChordViewProcessor::~ChordViewProcessor()
{
    tree.removeListener (this);

#if CHORDVIEW_HAS_MTS_ESP
    if (mts != nullptr)
        MTS_DeregisterClient (mts);
#endif
}

bool ChordViewProcessor::mtsSupported() const noexcept
{
#if CHORDVIEW_HAS_MTS_ESP
    return true;
#else
    return false;
#endif
}

//==============================================================================
void ChordViewProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();

    // Notes clicked in the editor join the stream at the start of the block
    uiQueue.drain ([&midi] (const juce::MidiMessage& message) { midi.addEvent (message, 0); });

    // The buffer itself is left untouched: MIDI in == MIDI out.
    for (const auto metadata : midi)
        handleMessage (metadata.getMessage());
}

void ChordViewProcessor::handleMessage (const juce::MidiMessage& message) noexcept
{
    if (message.isSysEx())
    {
#if CHORDVIEW_HAS_MTS_ESP
        // MIDI Tuning Standard SysEx retunes the local MTS-ESP table when no master is connected
        if (mts != nullptr)
        {
            MTS_ParseMIDIDataU (mts, message.getRawData(), message.getRawDataSize());
            state.changes.fetch_add (1, std::memory_order_relaxed);
        }
#endif
        return;
    }

    const int channel = message.getChannel();

    if (channel < 1 || channel > 16)
        return;

    const int ch = channel - 1;

    if (message.isNoteOn())
    {
        const auto slot = (size_t) NoteState::slot (ch, message.getNoteNumber());
        state.velocity[slot].store (message.getVelocity(), std::memory_order_relaxed);
        state.sustained[slot].store (0, std::memory_order_relaxed);
        state.strikes[slot].fetch_add (1, std::memory_order_relaxed);
    }
    else if (message.isNoteOff())
    {
        const auto slot = (size_t) NoteState::slot (ch, message.getNoteNumber());

        if (state.velocity[slot].load (std::memory_order_relaxed) > 0 && state.pedal[(size_t) ch].load (std::memory_order_relaxed))
            state.sustained[slot].store (1, std::memory_order_relaxed);

        state.velocity[slot].store (0, std::memory_order_relaxed);
    }
    else if (message.isPitchWheel())
    {
        state.pitchBend[(size_t) ch].store (message.getPitchWheelValue() - 8192, std::memory_order_relaxed);
    }
    else if (message.isController())
    {
        handleController (ch, message.getControllerNumber(), message.getControllerValue());
    }
    else
    {
        return;
    }

    state.changes.fetch_add (1, std::memory_order_relaxed);
}

void ChordViewProcessor::clearChannel (int ch, bool includeHeld) noexcept
{
    for (int note = 0; note < NoteState::numNotes; ++note)
    {
        const auto slot = (size_t) NoteState::slot (ch, note);
        state.sustained[slot].store (0, std::memory_order_relaxed);

        if (includeHeld)
            state.velocity[slot].store (0, std::memory_order_relaxed);
    }
}

void ChordViewProcessor::handleController (int ch, int controller, int value) noexcept
{
    const auto c = (size_t) ch;

    switch (controller)
    {
        case 64: // sustain pedal
        {
            const bool down = value >= 64;
            state.pedal[c].store (down, std::memory_order_relaxed);

            if (! down)
                clearChannel (ch, false);

            break;
        }

        case 120: // all sound off
        case 123: // all notes off
            clearChannel (ch, true);
            break;

        case 121: // reset all controllers
            state.pitchBend[c].store (0, std::memory_order_relaxed);
            state.pedal[c].store (false, std::memory_order_relaxed);
            clearChannel (ch, false);
            break;

        case 101: rpnMsb[c] = value; break;
        case 100: rpnLsb[c] = value; break;

        case 98: // an NRPN deselects the RPN
        case 99:
            rpnMsb[c] = rpnLsb[c] = 127;
            break;

        case 6: // data entry MSB
            if (rpnMsb[c] == 0 && rpnLsb[c] == 0)
            {
                bendSemitones[c] = value;
                state.rpnBendRange[c].store ((float) value, std::memory_order_relaxed);
            }
            else if (rpnMsb[c] == 0 && rpnLsb[c] == 6 && (ch == 0 || ch == 15))
            {
                // MPE Configuration Message: `value` member channels next to the manager channel.
                // Per the MPE spec this also resets bend ranges: 48 for members, 2 for the manager.
                (ch == 0 ? state.mpeLowerMembers : state.mpeUpperMembers).store (value, std::memory_order_relaxed);

                for (int i = 1; i <= value && i < 16; ++i)
                    state.rpnBendRange[(size_t) (ch == 0 ? i : 15 - i)].store (48.0f, std::memory_order_relaxed);

                state.rpnBendRange[c].store (2.0f, std::memory_order_relaxed);
            }
            break;

        case 38: // data entry LSB: bend range cents
            if (rpnMsb[c] == 0 && rpnLsb[c] == 0)
                state.rpnBendRange[c].store ((float) bendSemitones[c] + (float) value / 100.0f, std::memory_order_relaxed);
            break;

        default:
            break;
    }
}

//==============================================================================
juce::var ChordViewProcessor::getSetting (const juce::Identifier& id) const
{
    const juce::ScopedLock sl (settingsLock);
    return tree.getProperty (id);
}

void ChordViewProcessor::setSetting (const juce::Identifier& id, const juce::var& value)
{
    JUCE_ASSERT_MESSAGE_THREAD
    const juce::ScopedLock sl (settingsLock);
    tree.setProperty (id, value, nullptr);
}

void ChordViewProcessor::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& id)
{
    if (! applyingBulkChange && id != settings::editorWidth && id != settings::editorHeight)
        applySettings();
}

void ChordViewProcessor::applySettings()
{
    const juce::ScopedLock sl (settingsLock);
    auto get = [this] (const juce::Identifier& id) { return tree.getProperty (id); };

    tuningProvider.configure ((TuningMode) juce::jlimit (0, 3, (int) get (settings::tuningMode)),
                              (int) get (settings::edoSize),
                              (int) get (settings::edoReferenceKey),
                              get (settings::sclText).toString(),
                              get (settings::sclName).toString(),
                              get (settings::kbmText).toString(),
                              get (settings::kbmName).toString());

    EngineSettings engineSettings;
    engineSettings.channel = juce::jlimit (0, 16, (int) get (settings::channel));
    engineSettings.sustainPedal = (bool) get (settings::sustainPedal);
    engineSettings.latch = (bool) get (settings::latch);
    engineSettings.pitchBend = (bool) get (settings::pitchBend);
    engineSettings.bendRange = juce::jlimit (0.0, 96.0, (double) get (settings::bendRange));
    engineSettings.mpe = (bool) get (settings::mpe);
    engineSettings.keyMode = juce::jlimit (0, 24, (int) get (settings::keyMode));
    engineSettings.analysis.accidentals = (AccidentalPref) juce::jlimit (0, 2, (int) get (settings::accidentals));
    engineSettings.analysis.jazz = (bool) get (settings::jazzSymbols);
    engineSettings.analysis.tolerance = juce::jlimit (1.0, 49.0, (double) get (settings::tolerance));
    engineSettings.analysis.jiTolerance = 20.0;
    chordEngine.setSettings (engineSettings);
}

//==============================================================================
void ChordViewProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    std::unique_ptr<juce::XmlElement> xml;

    {
        const juce::ScopedLock sl (settingsLock);
        xml = tree.createXml();
    }

    if (xml != nullptr)
        copyXmlToBinary (*xml, destData);
}

void ChordViewProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (settings::treeType))
        return;

    // Start from the defaults so that settings added in later versions get sensible values
    auto loaded = settings::makeDefaults();
    const auto stored = juce::ValueTree::fromXml (*xml);

    for (int i = 0; i < stored.getNumProperties(); ++i)
    {
        const auto name = stored.getPropertyName (i);

        if (loaded.hasProperty (name))
            loaded.setProperty (name, stored.getProperty (name), nullptr);
    }

    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        replaceSettings (loaded);
    }
    else
    {
        juce::WeakReference<ChordViewProcessor> weak (this);
        juce::MessageManager::callAsync ([weak, loaded] {
            if (auto* processor = weak.get())
                processor->replaceSettings (loaded);
        });
    }
}

void ChordViewProcessor::replaceSettings (const juce::ValueTree& newSettings)
{
    {
        const juce::ScopedLock sl (settingsLock);
        const juce::ScopedValueSetter<bool> bulk (applyingBulkChange, true);
        tree.copyPropertiesFrom (newSettings, nullptr); // the editor still hears about every property
    }

    applySettings();
}

juce::AudioProcessorEditor* ChordViewProcessor::createEditor()
{
    return new ChordViewEditor (*this);
}
} // namespace cv

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new cv::ChordViewProcessor();
}
