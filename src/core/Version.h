#pragma once

#include <string>

namespace cv
{
/** Compares release versions such as "0.1.0", "v0.2.0" or "1.0.0-beta.2".
    Numeric parts are compared in order (missing parts count as 0); with equal numbers a
    pre-release ("-beta") is older than the plain version.
    Returns a negative number if a is older than b, 0 if equal, positive if a is newer. */
int compareVersions (const std::string& a, const std::string& b);
} // namespace cv
