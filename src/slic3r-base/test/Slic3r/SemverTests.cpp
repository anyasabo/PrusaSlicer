#include <catch2/catch_test_macros.hpp>

#include "Slic3r/Semver.hpp"

TEST_CASE("Semver::parse of a malformed version with a pre-release and metadata", "[semver]")
{
    using namespace Slic3r;
    // semver_parse() allocates the pre-release and the metadata before it parses the numbers. An error after that
    // must not leak them. Only LeakSanitizer sees the leak.
    CHECK_FALSE(Semver::parse("1x.2.3-alpha+build").has_value());
    CHECK_FALSE(Semver::parse("1.2.3.4.5-alpha+build").has_value());

    const auto valid = Semver::parse("1.2.3-alpha+build");
    REQUIRE(valid.has_value());
    CHECK(valid->maj() == 1);
    CHECK(valid->min() == 2);
    CHECK(valid->patch() == 3);
}
