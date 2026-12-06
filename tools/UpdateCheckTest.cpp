// Runs the plugin's update check against GitHub once and prints what the plugin would show.
// Built as version 0.0.1 with its own settings file, so any published release counts as newer.
// Usage: ChordViewUpdateCheckTest      (exit code 1 if GitHub couldn't be asked)

#include "plugin/UpdateChecker.h"

#include <juce_events/juce_events.h>

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    using Status = cv::UpdateChecker::Status;

    cv::UpdateChecker checker;
    std::printf ("This build: %s, repository: %s\n", cv::UpdateChecker::currentVersion().toRawUTF8(),
                 cv::UpdateChecker::repository().isEmpty() ? "(none)" : cv::UpdateChecker::repository().toRawUTF8());

    if (checker.getInfo().status == Status::notConfigured)
    {
        std::printf ("%s\n", cv::UpdateChecker::describe (checker.getInfo()).toRawUTF8());
        return 1;
    }

    checker.checkNow();
    const auto started = juce::Time::getMillisecondCounter();

    do
    {
        juce::Thread::sleep (50);

        if (juce::Time::getMillisecondCounter() - started > 20000)
        {
            std::printf ("Timed out\n");
            return 1;
        }
    } while (checker.isChecking());

    const auto info = checker.getInfo();
    std::printf ("Result: %s\n", cv::UpdateChecker::describe (info).toRawUTF8());
    std::printf ("Latest release: %s\nRelease page: %s\n", info.latestVersion.isEmpty() ? "(none)" : info.latestVersion.toRawUTF8(),
                 info.releaseUrl.toRawUTF8());
    return info.status == Status::failed ? 1 : 0;
}
