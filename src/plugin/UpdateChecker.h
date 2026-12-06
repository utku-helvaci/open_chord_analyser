#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

namespace cv
{
/** Asks GitHub for the newest release of this plugin and reports when it is newer than this build.

    Checks run on a background thread, at most once a day, and only when asked (the editor asks
    when it opens). One instance is shared by every Chord View in the process. Results and the
    on/off preference live in the user's settings file, so they are shared between DAWs too.
    Checks are off when the build doesn't know its repository, or when the environment variable
    CHORDVIEW_NO_UPDATE_CHECK is set.
*/
class UpdateChecker final : public juce::ChangeBroadcaster,
                            private juce::Thread
{
public:
    enum class Status
    {
        notConfigured, // this build doesn't know which GitHub repository to ask
        disabled,      // switched off
        unknown,       // never checked
        checking,
        upToDate,
        updateAvailable,
        failed
    };

    struct Info
    {
        Status status = Status::unknown;
        juce::String latestVersion; // e.g. "0.2.0"; empty if nothing has been released
        juce::String releaseUrl;    // release page of latestVersion
        juce::String error;
        juce::Time lastChecked;
    };

    UpdateChecker();
    ~UpdateChecker() override;

    Info getInfo() const;
    bool isEnabled() const;
    void setEnabled (bool shouldCheck);

    /** Starts a check if checks are on and the last successful one is more than a day old. */
    void checkIfDue();

    /** Starts a check right away (also when automatic checks are off). */
    void checkNow();

    /** Opens the newest release's page in the browser. */
    void openReleasePage() const;

    /** True while a check is running. */
    bool isChecking() const { return isThreadRunning(); }

    static juce::String currentVersion();
    static juce::String repository(); // "owner/name", empty if unknown
    static juce::String describe (const Info&);

    /** Where the preference and the last result are kept (per user, shared by all hosts). */
    static juce::PropertiesFile::Options storeOptions();

private:
    void run() override;
    void publish (const Info&);

    mutable juce::CriticalSection lock;
    Info info;
    bool enabled = true;
    std::unique_ptr<juce::PropertiesFile> store;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateChecker)
};
} // namespace cv
