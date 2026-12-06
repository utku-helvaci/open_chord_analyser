#include "PluginEditor.h"

#include "Settings.h"
#include "ui/Theme.h"

namespace cv
{
namespace
{
    constexpr int headerHeight = 48;
    constexpr int margin = 12;
} // namespace

ChordViewEditor::ChordViewEditor (ChordViewProcessor& p)
    : AudioProcessorEditor (p), proc (p), settingsPanel (p)
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (display);
    addAndMakeVisible (wheel);
    addAndMakeVisible (keyboard);
    addChildComponent (settingsPanel);

    display.onClearHistory = [this] { proc.engine().clearHistory(); };

    wheel.onPress = [this] (const std::vector<double>& pitches) { startAudition (pitches); };
    wheel.onRelease = [this] { stopAudition(); };
    wheel.onSetKey = [this] (int keyIndex) { proc.setSetting (settings::keyMode, keyIndex + 1); };
    wheel.onSetMode = [this] (WheelMode mode) { proc.setSetting (settings::wheelMode, (int) mode); };

    keyboard.onPressPitch = [this] (double cents) { startAudition ({ cents }); };
    keyboard.onPressKey = [this] (int key) {
        stopAudition();
        auditionChannel = juce::jlimit (1, 16, (int) proc.getSetting (settings::auditionChannel));
        proc.sendFromUi (juce::MidiMessage::noteOn (auditionChannel, key, (juce::uint8) (int) proc.getSetting (settings::auditionVelocity)));
        auditionKeys.push_back (key);
    };
    keyboard.onRelease = [this] { stopAudition(); };

    settingsPanel.onClose = [this] { showSettings (false); };

    // Header
    channelBox.addItem ("All channels", 1);

    for (int i = 1; i <= 16; ++i)
        channelBox.addItem ("Channel " + juce::String (i), i + 1);

    channelBox.setTooltip ("MIDI channel to analyse (everything is passed through)");
    channelBox.onChange = [this] { proc.setSetting (settings::channel, channelBox.getSelectedId() - 1); };
    addAndMakeVisible (channelBox);

    latchButton.setTooltip ("Keep showing the last chord after you let go");
    latchButton.onClick = [this] { proc.setSetting (settings::latch, latchButton.getToggleState()); };
    addAndMakeVisible (latchButton);

    tuningBox.addItemList ({ "12-TET", "EDO", "Scala file", "MTS-ESP" }, 1);
    tuningBox.setTooltip ("Tuning used to turn MIDI keys into pitches - match your synth");
    tuningBox.onChange = [this] { proc.setSetting (settings::tuningMode, tuningBox.getSelectedItemIndex()); };
    addAndMakeVisible (tuningBox);

    edoSlider.setRange (5.0, 99.0, 1.0);
    edoSlider.setTextValueSuffix ("-EDO");
    edoSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 26);
    edoSlider.setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Vertical);
    edoSlider.setTooltip ("Equal divisions of the octave");
    edoSlider.onValueChange = [this] { proc.setSetting (settings::edoSize, (int) edoSlider.getValue()); };
    addChildComponent (edoSlider);

    loadButton.setTooltip ("Load a Scala scale file (.scl)");
    loadButton.onClick = [this] { settingsPanel.loadScalaFile (false); };
    addChildComponent (loadButton);

    settingsButton.setClickingTogglesState (true);
    settingsButton.onClick = [this] { showSettings (settingsButton.getToggleState()); };
    addAndMakeVisible (settingsButton);

    updateButton.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.22f));
    updateButton.setTooltip ("A newer Chord View is out: open its release page on GitHub");
    updateButton.onClick = [this] { proc.updates().openReleasePage(); };
    addChildComponent (updateButton);

    proc.settingsTree().addListener (this);
    refreshHeader();

    // Read the stored size first: setting the resize limits resizes (and would store) the empty editor
    const int width = juce::jlimit (760, 2400, (int) proc.getSetting (settings::editorWidth));
    const int height = juce::jlimit (500, 1400, (int) proc.getSetting (settings::editorHeight));
    setResizable (true, true);
    setResizeLimits (760, 500, 2400, 1400);
    setSize (width, height);
    rememberSize = true;

    refreshNow (juce::Time::getMillisecondCounterHiRes() * 0.001);
    startTimerHz (30);

    refreshUpdateButton();
    proc.updates().checkIfDue(); // at most once a day, in the background
}

ChordViewEditor::~ChordViewEditor()
{
    stopAudition();
    proc.settingsTree().removeListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void ChordViewEditor::timerCallback()
{
    refreshNow (juce::Time::getMillisecondCounterHiRes() * 0.001);
}

void ChordViewEditor::refreshNow (double now)
{
    proc.tuning().refresh();
    const bool changed = proc.engine().update (now);

    if (proc.updates().getInfo().status != lastUpdateStatus)
        refreshUpdateButton();

    if (changed || viewDirty || proc.engine().version() != lastVersion)
    {
        lastVersion = proc.engine().version();
        viewDirty = false;
        pushView();
    }
}

ViewState ChordViewEditor::makeViewState() const
{
    using namespace settings;
    const auto& engine = proc.engine();
    const auto& tuning = proc.tuning();

    ViewState v;
    v.analysis = engine.analysis();
    v.previous = engine.lastChord();
    v.onlyLatched = engine.onlyLatched();
    v.notes = engine.notes();
    v.hasKey = engine.hasKey();
    v.key = engine.key();
    v.keyAutomatic = engine.keyIsAutomatic();
    v.roman = engine.roman();

    for (const auto& entry : engine.history())
        v.history.push_back (entry.symbol);

    v.accidentals = (AccidentalPref) juce::jlimit (0, 2, (int) proc.getSetting (accidentals));
    v.glyphs = (bool) proc.getSetting (prettyAccidentals);
    v.showJi = (bool) proc.getSetting (showJi);
    v.audition = (bool) proc.getSetting (audition);

    v.tuningMode = tuning.mode();
    v.edo = tuning.effectiveEdo();
    v.edoReference = tuning.effectiveEdoReference();
    v.tuningText = tuning.description();

    switch ((int) proc.getSetting (keyboardView))
    {
        case 1:  v.keyboard = KeyboardMode::piano; break;
        case 2:  v.keyboard = KeyboardMode::midiKeys; break;
        case 3:  v.keyboard = KeyboardMode::edoStrip; break;
        default: v.keyboard = v.edo > 0 && v.edo != 12 ? KeyboardMode::edoStrip : KeyboardMode::piano; break;
    }

    static constexpr int ranges[4][2] { { 21, 108 }, { 0, 127 }, { 36, 96 }, { 36, 84 } };
    const int range = juce::jlimit (0, 3, (int) proc.getSetting (keyboardRange));
    v.keyboardLow = ranges[range][0];
    v.keyboardHigh = ranges[range][1];

    v.wheel = (WheelMode) juce::jlimit (0, 2, (int) proc.getSetting (wheelMode));
    return v;
}

void ChordViewEditor::pushView()
{
    const auto view = makeViewState();
    display.update (view);
    wheel.update (view);
    keyboard.update (view);
}

//==============================================================================
void ChordViewEditor::startAudition (const std::vector<double>& pitches)
{
    stopAudition();
    auditionChannel = juce::jlimit (1, 16, (int) proc.getSetting (settings::auditionChannel));
    const auto velocity = (juce::uint8) juce::jlimit (1, 127, (int) proc.getSetting (settings::auditionVelocity));

    for (const double cents : pitches)
    {
        const int key = proc.tuning().keyNearestPitch (cents);

        if (key < 0 || std::find (auditionKeys.begin(), auditionKeys.end(), key) != auditionKeys.end())
            continue;

        proc.sendFromUi (juce::MidiMessage::noteOn (auditionChannel, key, velocity));
        auditionKeys.push_back (key);
    }
}

void ChordViewEditor::stopAudition()
{
    for (const int key : auditionKeys)
        proc.sendFromUi (juce::MidiMessage::noteOff (auditionChannel, key));

    auditionKeys.clear();
}

//==============================================================================
void ChordViewEditor::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& id)
{
    if (id == settings::editorWidth || id == settings::editorHeight)
        return;

    refreshHeader();
    viewDirty = true;
}

void ChordViewEditor::refreshUpdateButton()
{
    const auto info = proc.updates().getInfo();
    lastUpdateStatus = info.status;
    const bool available = info.status == UpdateChecker::Status::updateAvailable;
    updateButton.setVisible (available);
    resized();
    repaint();
}

void ChordViewEditor::refreshHeader()
{
    channelBox.setSelectedId ((int) proc.getSetting (settings::channel) + 1, juce::dontSendNotification);
    latchButton.setToggleState ((bool) proc.getSetting (settings::latch), juce::dontSendNotification);
    tuningBox.setSelectedItemIndex ((int) proc.getSetting (settings::tuningMode), juce::dontSendNotification);
    edoSlider.setValue ((int) proc.getSetting (settings::edoSize), juce::dontSendNotification);

    const int mode = (int) proc.getSetting (settings::tuningMode);
    edoSlider.setVisible (mode == 1);
    loadButton.setVisible (mode == 2);
    resized();
}

void ChordViewEditor::showSettings (bool shouldShow)
{
    settingsButton.setToggleState (shouldShow, juce::dontSendNotification);
    settingsPanel.setVisible (shouldShow);

    if (shouldShow)
    {
        settingsPanel.refresh();
        settingsPanel.toFront (false);
    }
}

//==============================================================================
void ChordViewEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    // Logo: three stacked notes on a ring
    const auto logo = juce::Rectangle<float> ((float) margin + 2.0f, (headerHeight - 26.0f) * 0.5f, 26.0f, 26.0f);
    g.setColour (theme::accent.withAlpha (0.25f));
    g.drawEllipse (logo.reduced (1.0f), 2.0f);
    const juce::Colour dots[3] { theme::root, theme::accent, theme::accent };

    for (int i = 0; i < 3; ++i)
    {
        const float angle = juce::MathConstants<float>::twoPi * (float) i / 3.0f;
        const auto c = logo.getCentre() + juce::Point<float> (std::sin (angle), -std::cos (angle)) * 8.5f;
        g.setColour (dots[i]);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (c));
    }

    // Title and version (they give way to the update button when the window is narrow)
    if (! titleHidden)
    {
        const auto titleFont = theme::font (18.0f, true);
        const float x = logo.getRight() + 10.0f;
        g.setColour (theme::text);
        g.setFont (titleFont);
        g.drawText ("Chord View", juce::Rectangle<float> (x, 0.0f, 200.0f, (float) headerHeight), juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        g.setFont (theme::font (12.0f));
        g.drawText ("v" + UpdateChecker::currentVersion(),
                    juce::Rectangle<float> (x + theme::textWidth (titleFont, "Chord View") + 7.0f, 2.0f, 80.0f, (float) headerHeight),
                    juce::Justification::centredLeft);
    }

    g.setColour (theme::outline);
    g.fillRect (0, headerHeight - 1, getWidth(), 1);
}

void ChordViewEditor::resized()
{
    auto header = getLocalBounds().removeFromTop (headerHeight).reduced (margin, 9);
    settingsButton.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);

    if (edoSlider.isVisible())
    {
        edoSlider.setBounds (header.removeFromRight (126));
        header.removeFromRight (8);
    }

    if (loadButton.isVisible())
    {
        loadButton.setBounds (header.removeFromRight (92));
        header.removeFromRight (8);
    }

    tuningBox.setBounds (header.removeFromRight (118));
    header.removeFromRight (12);
    latchButton.setBounds (header.removeFromRight (82));
    header.removeFromRight (8);
    channelBox.setBounds (header.removeFromRight (136));
    header.removeFromRight (12);

    // Update button: after the title if there is room, otherwise in the title's place (shortened if need be)
    const int titleStart = margin + 2 + 26 + 10;
    const int titleEnd = titleStart + (int) std::ceil (theme::textWidth (theme::font (18.0f, true), "Chord View") + 7.0f
                                                       + theme::textWidth (theme::font (12.0f), "v" + UpdateChecker::currentVersion())) + 14;
    const auto latest = proc.updates().getInfo().latestVersion;
    const auto fullText = "Update to " + latest + juce::String::fromUTF8 (" \xE2\x86\x97");
    const auto shortText = latest + juce::String::fromUTF8 (" \xE2\x86\x97");
    auto widthOf = [] (const juce::String& text) { return (int) theme::textWidth (theme::font (14.0f), text) + 28; };

    titleHidden = false;

    if (header.getRight() - titleEnd >= widthOf (fullText))
    {
        updateButton.setButtonText (fullText);
        updateButton.setBounds (titleEnd, header.getY(), widthOf (fullText), header.getHeight());
    }
    else
    {
        const auto text = header.getRight() - titleStart >= widthOf (fullText) ? fullText : shortText;
        updateButton.setButtonText (text);
        updateButton.setBounds (titleStart, header.getY(), juce::jmin (widthOf (text), header.getRight() - titleStart), header.getHeight());
        titleHidden = updateButton.isVisible();
    }

    auto body = getLocalBounds().withTrimmedTop (headerHeight).reduced (margin);
    const int keyboardHeight = juce::jlimit (96, 170, getHeight() / 5);
    keyboard.setBounds (body.removeFromBottom (keyboardHeight));
    body.removeFromBottom (margin);

    settingsPanel.setBounds (body);

    const int wheelSize = juce::jmin (body.getHeight(), (int) ((float) body.getWidth() * 0.44f));
    wheel.setBounds (body.removeFromRight (wheelSize));
    body.removeFromRight (margin);
    display.setBounds (body);

    if (rememberSize)
    {
        proc.setSetting (settings::editorWidth, getWidth());
        proc.setSetting (settings::editorHeight, getHeight());
    }
}
} // namespace cv
