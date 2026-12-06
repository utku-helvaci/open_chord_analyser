#pragma once

#include "ChordEngine.h"
#include "NoteState.h"
#include "TuningProvider.h"
#include "UpdateChecker.h"

#include <juce_audio_processors/juce_audio_processors.h>

struct MTSClient;

namespace cv
{
/** A MIDI effect: everything on the MIDI input is passed to the MIDI output unchanged, and the
    notes are tracked so the editor can show and name what is being played. */
class ChordViewProcessor final : public juce::AudioProcessor,
                                 private juce::ValueTree::Listener
{
public:
    ChordViewProcessor();
    ~ChordViewProcessor() override;

    //==============================================================================
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Chord View"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Shared with the editor (message thread)
    ChordEngine& engine() noexcept { return chordEngine; }
    TuningProvider& tuning() noexcept { return tuningProvider; }
    const NoteState& noteState() const noexcept { return state; }

    juce::var getSetting (const juce::Identifier&) const;
    void setSetting (const juce::Identifier&, const juce::var&);
    juce::ValueTree& settingsTree() noexcept { return tree; }

    /** Queue a message for the MIDI output (sent at the start of the next block). */
    void sendFromUi (const juce::MidiMessage& message) { uiQueue.push (message); }

    bool mtsSupported() const noexcept;

    /** GitHub release checks, shared by every Chord View in this process. */
    UpdateChecker& updates() noexcept { return *updateChecker; }

private:
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override { applySettings(); }

    void applySettings();
    void replaceSettings (const juce::ValueTree& newSettings);
    void handleMessage (const juce::MidiMessage&) noexcept;
    void handleController (int channel0, int controller, int value) noexcept;
    void clearChannel (int channel0, bool includeHeld) noexcept;

    NoteState state;
    UiMidiQueue uiQueue;
    TuningProvider tuningProvider;
    ChordEngine chordEngine { state, tuningProvider };
    MTSClient* mts = nullptr;

    juce::ValueTree tree;
    bool applyingBulkChange = false;
    mutable juce::CriticalSection settingsLock;

    juce::SharedResourcePointer<UpdateChecker> updateChecker;

    // Audio-thread-only RPN parsing state
    std::array<int, 16> rpnMsb {}, rpnLsb {}, bendSemitones {};

    JUCE_DECLARE_WEAK_REFERENCEABLE (ChordViewProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordViewProcessor)
};
} // namespace cv
