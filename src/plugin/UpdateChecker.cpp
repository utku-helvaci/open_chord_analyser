#include "UpdateChecker.h"

#include "core/Version.h"

#ifndef CHORDVIEW_VERSION
    #define CHORDVIEW_VERSION "0.0.0"
#endif

#ifndef CHORDVIEW_GITHUB_REPO
    #define CHORDVIEW_GITHUB_REPO ""
#endif

#ifndef CHORDVIEW_SETTINGS_NAME
    #define CHORDVIEW_SETTINGS_NAME "ChordView" // test tools use their own file
#endif

namespace cv
{
namespace
{
    constexpr juce::int64 checkIntervalMs = 24 * 60 * 60 * 1000;

    const juce::Identifier enabledKey { "checkForUpdates" };
    const juce::Identifier lastCheckKey { "lastUpdateCheck" };
    const juce::Identifier latestVersionKey { "latestVersion" };
    const juce::Identifier releaseUrlKey { "latestReleaseUrl" };

    bool isNewer (const juce::String& latest)
    {
        return latest.isNotEmpty() && compareVersions (latest.toStdString(), CHORDVIEW_VERSION) > 0;
    }

    juce::String defaultReleaseUrl()
    {
        return "https://github.com/" + UpdateChecker::repository() + "/releases/latest";
    }
} // namespace

juce::PropertiesFile::Options UpdateChecker::storeOptions()
{
    // ~/.config/ChordView/ChordView.settings, %APPDATA%\ChordView\..., ~/Library/Application Support/ChordView/...
    juce::PropertiesFile::Options options;
    options.applicationName = CHORDVIEW_SETTINGS_NAME;
    options.folderName = CHORDVIEW_SETTINGS_NAME;
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.millisecondsBeforeSaving = -1; // saved explicitly
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    return options;
}

juce::String UpdateChecker::currentVersion()
{
    return CHORDVIEW_VERSION;
}

juce::String UpdateChecker::repository()
{
    return CHORDVIEW_GITHUB_REPO;
}

UpdateChecker::UpdateChecker()
    : juce::Thread ("Chord View update check")
{
    if (repository().isEmpty() || juce::SystemStats::getEnvironmentVariable ("CHORDVIEW_NO_UPDATE_CHECK", {}).isNotEmpty())
    {
        info.status = Status::notConfigured;
        return;
    }

    store = std::make_unique<juce::PropertiesFile> (storeOptions());
    enabled = store->getBoolValue (enabledKey, true);
    info.lastChecked = juce::Time (store->getValue (lastCheckKey, "0").getLargeIntValue());
    info.latestVersion = store->getValue (latestVersionKey);
    info.releaseUrl = store->getValue (releaseUrlKey, defaultReleaseUrl());

    if (! enabled)
        info.status = Status::disabled;
    else if (isNewer (info.latestVersion))
        info.status = Status::updateAvailable;
    else if (info.lastChecked.toMilliseconds() > 0)
        info.status = Status::upToDate;
}

UpdateChecker::~UpdateChecker()
{
    // The request is cancelled from its progress callback; the timeout only covers a stuck connect
    stopThread (12000);
}

UpdateChecker::Info UpdateChecker::getInfo() const
{
    const juce::ScopedLock sl (lock);
    return info;
}

bool UpdateChecker::isEnabled() const
{
    const juce::ScopedLock sl (lock);
    return enabled && info.status != Status::notConfigured;
}

void UpdateChecker::setEnabled (bool shouldCheck)
{
    {
        const juce::ScopedLock sl (lock);

        if (store == nullptr)
            return;

        enabled = shouldCheck;
        store->setValue (enabledKey, shouldCheck);
        store->saveIfNeeded();

        if (info.status != Status::checking)
        {
            if (! shouldCheck)
                info.status = Status::disabled;
            else
                info.status = isNewer (info.latestVersion) ? Status::updateAvailable
                                                           : (info.lastChecked.toMilliseconds() > 0 ? Status::upToDate : Status::unknown);
        }
    }

    sendChangeMessage();

    if (shouldCheck)
        checkIfDue();
}

void UpdateChecker::checkIfDue()
{
    {
        const juce::ScopedLock sl (lock);

        if (store == nullptr || ! enabled)
            return;

        if (juce::Time::currentTimeMillis() - info.lastChecked.toMilliseconds() < checkIntervalMs)
            return;
    }

    checkNow();
}

void UpdateChecker::checkNow()
{
    if (store == nullptr || isThreadRunning())
        return;

    startThread (juce::Thread::Priority::low);
}

void UpdateChecker::openReleasePage() const
{
    const auto url = getInfo().releaseUrl;
    juce::URL (url.startsWith ("https://github.com/") ? url : defaultReleaseUrl()).launchInDefaultBrowser();
}

void UpdateChecker::publish (const Info& next)
{
    {
        const juce::ScopedLock sl (lock);
        info = next;
    }

    sendChangeMessage(); // delivered asynchronously on the message thread
}

void UpdateChecker::run()
{
    auto next = getInfo();
    next.status = Status::checking;
    next.error.clear();
    publish (next);

    const juce::URL url ("https://api.github.com/repos/" + repository() + "/releases/latest");
    int statusCode = 0;

    const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                             .withExtraHeaders ("Accept: application/vnd.github+json\r\nUser-Agent: ChordView-update-check/"
                                                + currentVersion())
                             .withConnectionTimeoutMs (8000)
                             .withNumRedirectsToFollow (3)
                             .withStatusCode (&statusCode)
                             .withProgressCallback ([this] (int, int) { return ! threadShouldExit(); });

    juce::String body;

    if (const auto stream = url.createInputStream (options))
        body = stream->readEntireStreamAsString();

    if (threadShouldExit())
        return;

    if (statusCode == 200 || statusCode == 404) // 404: nothing released yet
    {
        next.lastChecked = juce::Time::getCurrentTime();
        next.latestVersion.clear();
        next.releaseUrl = defaultReleaseUrl();

        if (statusCode == 200)
        {
            const auto json = juce::JSON::parse (body);
            next.latestVersion = json.getProperty ("tag_name", {}).toString().trimCharactersAtStart ("vV");
            const auto page = json.getProperty ("html_url", {}).toString();

            if (page.startsWith ("https://github.com/"))
                next.releaseUrl = page;
        }

        next.status = isNewer (next.latestVersion) ? Status::updateAvailable : Status::upToDate;

        const juce::ScopedLock sl (lock);
        store->setValue (lastCheckKey, juce::String (next.lastChecked.toMilliseconds()));
        store->setValue (latestVersionKey, next.latestVersion);
        store->setValue (releaseUrlKey, next.releaseUrl);
        store->saveIfNeeded();
    }
    else
    {
        // Leave lastChecked alone so the next window that opens tries again
        next.status = Status::failed;
        next.error = statusCode == 0 ? juce::String ("GitHub could not be reached") : "GitHub answered " + juce::String (statusCode);
    }

    publish (next);
}

juce::String UpdateChecker::describe (const Info& i)
{
    const auto when = i.lastChecked.toMilliseconds() > 0 ? " (checked " + i.lastChecked.formatted ("%d %b %H:%M") + ")" : juce::String();

    switch (i.status)
    {
        case Status::notConfigured:   return "Update checks are not set up in this build";
        case Status::disabled:        return "Automatic update checks are off";
        case Status::unknown:         return "Not checked yet";
        case Status::checking:        return juce::String::fromUTF8 ("Checking GitHub\xE2\x80\xA6");
        case Status::upToDate:        return (i.latestVersion.isEmpty() ? juce::String ("No releases published yet") : juce::String ("Up to date")) + when;
        case Status::updateAvailable: return "Version " + i.latestVersion + " is available" + when;
        case Status::failed:          return "Couldn't check: " + i.error;
    }

    return {};
}
} // namespace cv
