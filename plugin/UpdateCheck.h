#pragma once

// Update check for the Updates tab: version parsing / comparison and the reading of GitHub's "latest release" answer are
// pure functions (tested); only fetchLatestReleaseJson touches the network. Nothing about the user or the project is sent:
// it is one plain GET of a public URL.

#include <optional>

#include <juce_core/juce_core.h>

namespace potlab {

inline constexpr const char* kRepoUrl = "https://github.com/coge1mamich/GuitarPot";
inline constexpr const char* kRepoReleasesUrl = "https://github.com/coge1mamich/GuitarPot/releases";
inline constexpr const char* kLatestReleaseApiUrl = "https://api.github.com/repos/coge1mamich/GuitarPot/releases/latest";

struct Version {
    int major = 0, minor = 0, patch = 0;
};

// "0.1.0", "v1.2.3", "2.5-beta.1" -> a Version (a missing part is 0, a suffix is ignored); no leading number -> nullopt.
std::optional<Version> parseVersion(const juce::String&);
int compareVersions(Version a, Version b);   // <0, 0, >0

enum class UpdateStatus { UpToDate, Available, Failed };

struct UpdateResult {
    UpdateStatus status = UpdateStatus::Failed;
    juce::String latest;   // the release tag, e.g. "v0.2.0" (Available / UpToDate)
    juce::String url;      // the release page to open (https only), Available only
};

// currentVersion: this build's version string; json: the body of the latest-release request ("" = the request failed).
UpdateResult evaluateLatestRelease(const juce::String& currentVersion, const juce::String& json);

// One blocking GET (call it off the message thread). Returns the body, or "" on any failure (offline, timeout, HTTP error).
juce::String fetchLatestReleaseJson(int timeoutMs = 5000);

}  // namespace potlab
