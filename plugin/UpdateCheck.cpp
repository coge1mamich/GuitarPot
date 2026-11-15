#include "plugin/UpdateCheck.h"

namespace potlab {

std::optional<Version> parseVersion(const juce::String& text) {
    auto s = text.trim();
    if (s.startsWithIgnoreCase("v")) s = s.substring(1);
    if (s.isEmpty() || !juce::CharacterFunctions::isDigit(s[0])) return std::nullopt;

    int parts[3] { 0, 0, 0 };
    int index = 0;
    auto p = s.getCharPointer();
    while (index < 3 && juce::CharacterFunctions::isDigit(*p)) {
        int n = 0;
        while (juce::CharacterFunctions::isDigit(*p)) n = juce::jmin(n * 10 + static_cast<int>(*p++ - '0'), 1000000);
        parts[index++] = n;
        if (*p == '.') ++p;
        else break;
    }
    return Version { parts[0], parts[1], parts[2] };
}

int compareVersions(Version a, Version b) {
    if (a.major != b.major) return a.major < b.major ? -1 : 1;
    if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
    if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
    return 0;
}

UpdateResult evaluateLatestRelease(const juce::String& currentVersion, const juce::String& json) {
    UpdateResult failed;
    const auto current = parseVersion(currentVersion);
    if (!current || json.isEmpty()) return failed;

    const auto parsed = juce::JSON::parse(json);
    if (!parsed.isObject()) return failed;
    const auto tag = parsed.getProperty("tag_name", juce::var()).toString();
    const auto latest = parseVersion(tag);
    if (!latest) return failed;

    UpdateResult r;
    r.latest = tag;
    if (compareVersions(*latest, *current) <= 0) {
        r.status = UpdateStatus::UpToDate;
        return r;
    }
    r.status = UpdateStatus::Available;
    const auto page = parsed.getProperty("html_url", juce::var()).toString();
    r.url = page.startsWith("https://") ? page : juce::String(kRepoReleasesUrl);
    return r;
}

juce::String fetchLatestReleaseJson(int timeoutMs) {
    int status = 0;
    const auto options = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                             .withConnectionTimeoutMs(timeoutMs)
                             .withExtraHeaders("Accept: application/vnd.github+json\r\nUser-Agent: GuitarPot-update-check")
                             .withStatusCode(&status);
    const auto stream = juce::URL(kLatestReleaseApiUrl).createInputStream(options);
    if (stream == nullptr || status != 200) return {};
    return stream->readEntireStreamAsString();
}

}  // namespace potlab
