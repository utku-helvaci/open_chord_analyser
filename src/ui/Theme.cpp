#include "Theme.h"

namespace cv::theme
{
juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::String pretty (const std::string& utf8, bool glyphs)
{
    auto result = juce::String::fromUTF8 (utf8.c_str());

    if (! glyphs)
        return result;

    // In chord symbols, note names and labels every lowercase 'b' is a flat and every '#' a sharp.
    return result.replace ("#", juce::String::charToString ((juce::juce_wchar) 0x266F))
               .replace ("b", juce::String::charToString ((juce::juce_wchar) 0x266D));
}

juce::String forClipboard (const juce::String& display)
{
    return display.replace (juce::String::charToString ((juce::juce_wchar) 0x266F), "#")
               .replace (juce::String::charToString ((juce::juce_wchar) 0x266D), "b");
}

juce::Colour labelColour (const std::string& label, juce::Colour plain)
{
    if (label.empty())
        return plain;

    switch (label.front())
    {
        case '^': return up;
        case 'v': return down;
        case '~': return mid;
        default:  return plain;
    }
}

float textWidth (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}
} // namespace cv::theme
