#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace cv
{
/** Live MIDI state. Written only by the audio thread, read by the UI. Every field is a relaxed
    atomic, so neither side ever blocks; the UI polls it at frame rate. */
struct NoteState
{
    static constexpr int numChannels = 16;
    static constexpr int numNotes = 128;
    static constexpr int numSlots = numChannels * numNotes;

    std::array<std::atomic<uint8_t>, numSlots> velocity {};  // key down: velocity; 0 = key up
    std::array<std::atomic<uint8_t>, numSlots> sustained {}; // released while the sustain pedal was down
    std::array<std::atomic<uint32_t>, numSlots> strikes {};  // note-on counter (catches very short notes)
    std::array<std::atomic<int>, numChannels> pitchBend {};  // -8192..8191
    std::array<std::atomic<float>, numChannels> rpnBendRange {}; // semitones from RPN 0 (or MPE config); < 0 = unset
    std::array<std::atomic<bool>, numChannels> pedal {};
    std::atomic<int> mpeLowerMembers { 0 }; // member channels from MPE configuration messages (0 = no zone)
    std::atomic<int> mpeUpperMembers { 0 };
    std::atomic<uint32_t> changes { 0 }; // bumped on every change

    NoteState()
    {
        for (auto& range : rpnBendRange)
            range.store (-1.0f);
    }

    static constexpr int slot (int channel0, int note) noexcept { return channel0 * numNotes + note; }
};

/** MIDI messages from the UI (clicked chords and keys) to the audio thread. Single producer
    (message thread), single consumer (audio thread), no allocation. Short messages only. */
class UiMidiQueue
{
public:
    void push (const juce::MidiMessage& message)
    {
        const auto size = message.getRawDataSize();

        if (size < 1 || size > 3)
            return;

        const auto* data = message.getRawData();
        uint32_t packed = data[0];

        if (size > 1)
            packed |= (uint32_t) data[1] << 8;

        if (size > 2)
            packed |= (uint32_t) data[2] << 16;

        const auto scope = fifo.write (1);

        if (scope.blockSize1 > 0)
            buffer[(size_t) scope.startIndex1] = packed;
        else if (scope.blockSize2 > 0)
            buffer[(size_t) scope.startIndex2] = packed;
    }

    template <typename Callback>
    void drain (Callback&& callback)
    {
        const auto scope = fifo.read (fifo.getNumReady());

        for (int i = 0; i < scope.blockSize1; ++i)
            callback (unpack (buffer[(size_t) (scope.startIndex1 + i)]));

        for (int i = 0; i < scope.blockSize2; ++i)
            callback (unpack (buffer[(size_t) (scope.startIndex2 + i)]));
    }

private:
    static juce::MidiMessage unpack (uint32_t packed)
    {
        return juce::MidiMessage ((int) (packed & 0xff), (int) ((packed >> 8) & 0xff), (int) ((packed >> 16) & 0xff));
    }

    static constexpr int capacity = 1024;
    juce::AbstractFifo fifo { capacity };
    std::array<uint32_t, capacity> buffer {};
};
} // namespace cv
