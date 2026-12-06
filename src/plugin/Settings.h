#pragma once

#include <juce_data_structures/juce_data_structures.h>

/** Persistent plugin settings, stored as properties of one ValueTree. */
namespace cv::settings
{
inline const juce::Identifier treeType { "ChordViewSettings" };

// Input
inline const juce::Identifier channel { "channel" };           // 0 = all, 1..16
inline const juce::Identifier latch { "latch" };               // keep the last chord after release
inline const juce::Identifier sustainPedal { "sustainPedal" }; // CC64 holds notes

// Display
inline const juce::Identifier accidentals { "accidentals" };   // 0 auto, 1 sharps, 2 flats
inline const juce::Identifier jazzSymbols { "jazzSymbols" };   // Δ ø ° − +
inline const juce::Identifier prettyAccidentals { "prettyAccidentals" }; // ♯ ♭ glyphs
inline const juce::Identifier keyboardView { "keyboardView" }; // 0 auto, 1 piano (sounding), 2 piano (MIDI keys), 3 EDO strip
inline const juce::Identifier keyboardRange { "keyboardRange" }; // 0 = 88, 1 = 128, 2 = 61, 3 = 49 keys
inline const juce::Identifier wheelMode { "wheelMode" };       // 0 chord wheel, 1 pitch wheel (fifths), 2 pitch wheel (chromatic)
inline const juce::Identifier keyMode { "keyMode" };           // 0 auto, else Key::index() + 1
inline const juce::Identifier showJi { "showJi" };             // just-intonation reading

// Tuning
inline const juce::Identifier tuningMode { "tuningMode" };     // 0 12-TET, 1 EDO, 2 Scala, 3 MTS-ESP
inline const juce::Identifier edoSize { "edoSize" };
inline const juce::Identifier edoReferenceKey { "edoReferenceKey" }; // MIDI key that plays C4
inline const juce::Identifier sclText { "sclText" };
inline const juce::Identifier sclName { "sclName" };
inline const juce::Identifier kbmText { "kbmText" };
inline const juce::Identifier kbmName { "kbmName" };
inline const juce::Identifier pitchBend { "pitchBend" };       // include pitch bend in the analysis
inline const juce::Identifier bendRange { "bendRange" };       // semitones (when not set by RPN 0)
inline const juce::Identifier mpe { "mpe" };                   // MPE: per-channel bend, 48 st member range
inline const juce::Identifier tolerance { "tolerance" };       // cents a free-tuned note may deviate and still count as in tune

// Audition (clicking the wheel or keyboard sends notes to MIDI out)
inline const juce::Identifier audition { "audition" };
inline const juce::Identifier auditionChannel { "auditionChannel" };
inline const juce::Identifier auditionVelocity { "auditionVelocity" };

// Window
inline const juce::Identifier editorWidth { "editorWidth" };
inline const juce::Identifier editorHeight { "editorHeight" };

inline juce::ValueTree makeDefaults()
{
    juce::ValueTree tree (treeType);
    tree.setProperty (channel, 0, nullptr);
    tree.setProperty (latch, false, nullptr);
    tree.setProperty (sustainPedal, true, nullptr);
    tree.setProperty (accidentals, 0, nullptr);
    tree.setProperty (jazzSymbols, false, nullptr);
    tree.setProperty (prettyAccidentals, true, nullptr);
    tree.setProperty (keyboardView, 0, nullptr);
    tree.setProperty (keyboardRange, 0, nullptr);
    tree.setProperty (wheelMode, 0, nullptr);
    tree.setProperty (keyMode, 0, nullptr);
    tree.setProperty (showJi, true, nullptr);
    tree.setProperty (tuningMode, 0, nullptr);
    tree.setProperty (edoSize, 31, nullptr);
    tree.setProperty (edoReferenceKey, 60, nullptr);
    tree.setProperty (sclText, juce::String(), nullptr);
    tree.setProperty (sclName, juce::String(), nullptr);
    tree.setProperty (kbmText, juce::String(), nullptr);
    tree.setProperty (kbmName, juce::String(), nullptr);
    tree.setProperty (pitchBend, false, nullptr);
    tree.setProperty (bendRange, 2.0, nullptr);
    tree.setProperty (mpe, false, nullptr);
    tree.setProperty (tolerance, 20.0, nullptr);
    tree.setProperty (audition, true, nullptr);
    tree.setProperty (auditionChannel, 1, nullptr);
    tree.setProperty (auditionVelocity, 96, nullptr);
    tree.setProperty (editorWidth, 1000, nullptr);
    tree.setProperty (editorHeight, 620, nullptr);
    return tree;
}
} // namespace cv::settings
