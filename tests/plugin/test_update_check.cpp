#include <catch2/catch_test_macros.hpp>

#include "plugin/UpdateCheck.h"

using namespace potlab;

TEST_CASE("version strings parse with a leading v and a suffix", "[update]") {
    const auto a = parseVersion("0.1.0");
    REQUIRE(a.has_value());
    CHECK(a->major == 0);
    CHECK(a->minor == 1);
    CHECK(a->patch == 0);

    const auto b = parseVersion("v1.2.3");
    REQUIRE(b.has_value());
    CHECK(b->major == 1);
    CHECK(b->minor == 2);
    CHECK(b->patch == 3);

    const auto c = parseVersion("2.5-beta.1");   // a missing patch is 0, a suffix is ignored
    REQUIRE(c.has_value());
    CHECK(c->major == 2);
    CHECK(c->minor == 5);
    CHECK(c->patch == 0);
}

TEST_CASE("version strings that are not versions are rejected", "[update]") {
    CHECK_FALSE(parseVersion("").has_value());
    CHECK_FALSE(parseVersion("latest").has_value());
    CHECK_FALSE(parseVersion("v").has_value());
}

TEST_CASE("versions compare numerically, not as text", "[update]") {
    CHECK(compareVersions({ 0, 10, 0 }, { 0, 9, 0 }) > 0);
    CHECK(compareVersions({ 1, 0, 0 }, { 0, 99, 99 }) > 0);
    CHECK(compareVersions({ 0, 1, 0 }, { 0, 1, 1 }) < 0);
    CHECK(compareVersions({ 0, 1, 0 }, { 0, 1, 0 }) == 0);
}

TEST_CASE("a newer release is reported with its tag and page", "[update]") {
    const auto r = evaluateLatestRelease("0.1.0", R"({"tag_name":"v0.2.0","html_url":"https://example.test/r/v0.2.0"})");
    CHECK(r.status == UpdateStatus::Available);
    CHECK(r.latest == "v0.2.0");
    CHECK(r.url == "https://example.test/r/v0.2.0");
}

TEST_CASE("the same or an older release means up to date", "[update]") {
    CHECK(evaluateLatestRelease("0.2.0", R"({"tag_name":"v0.2.0","html_url":"u"})").status == UpdateStatus::UpToDate);
    CHECK(evaluateLatestRelease("0.3.0", R"({"tag_name":"v0.2.0","html_url":"u"})").status == UpdateStatus::UpToDate);
}

TEST_CASE("an unreadable answer is a failed check, never an update", "[update]") {
    CHECK(evaluateLatestRelease("0.1.0", "").status == UpdateStatus::Failed);                                // no network
    CHECK(evaluateLatestRelease("0.1.0", R"({"message":"Not Found"})").status == UpdateStatus::Failed);      // private repo
    CHECK(evaluateLatestRelease("0.1.0", "<html>proxy login</html>").status == UpdateStatus::Failed);
    CHECK(evaluateLatestRelease("0.1.0", R"({"tag_name":"nightly","html_url":"u"})").status == UpdateStatus::Failed);
    CHECK(evaluateLatestRelease("not a version", R"({"tag_name":"v9.0.0","html_url":"u"})").status == UpdateStatus::Failed);
}

TEST_CASE("only an https page from the answer is offered as a link", "[update]") {
    const auto r = evaluateLatestRelease("0.1.0", R"({"tag_name":"v0.2.0","html_url":"file:///etc/passwd"})");
    CHECK(r.status == UpdateStatus::Available);
    CHECK(r.url == kRepoReleasesUrl);   // falls back to the project's releases page
}
