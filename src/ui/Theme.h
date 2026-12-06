#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <string>

namespace cv::theme
{
inline const juce::Colour background { 0xff0e1014 };
inline const juce::Colour panel { 0xff15181f };
inline const juce::Colour raised { 0xff1c2028 };
inline const juce::Colour raisedHover { 0xff252a35 };
inline const juce::Colour outline { 0xff2a2f3b };
inline const juce::Colour text { 0xffe8eaf0 };
inline const juce::Colour textDim { 0xff9ba2b3 };
inline const juce::Colour textFaint { 0xff616879 };

inline const juce::Colour accent { 0xff4fc3f7 }; // chord tones
inline const juce::Colour root { 0xffffbf47 };   // the root
inline const juce::Colour up { 0xff6ee7a0 };     // raised (^)
inline const juce::Colour down { 0xffb794ff };   // lowered (v)
inline const juce::Colour mid { 0xffff9f7a };    // neutral / mid (~)

juce::Font font (float height, bool bold = false);

/** UTF-8 from the analysis core -> display text; optionally with real ♯ / ♭ glyphs. */
juce::String pretty (const std::string& utf8, bool glyphs);

/** Display text -> plain ASCII-ish text for the clipboard (♯ -> #, ♭ -> b). */
juce::String forClipboard (const juce::String&);

/** Colour for a chord-tone label: up/down/mid marks get their own colours. */
juce::Colour labelColour (const std::string& label, juce::Colour plain);

/** Width of a string in a font. */
float textWidth (const juce::Font&, const juce::String&);
} // namespace cv::theme
