#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include "Slic3r/Biz/Config/SelectedPresetJson.hpp"

using Slic3r::Biz::Config::load_preset_metadata;
using Slic3r::Domain::Preset::SelectedPresetMetadata;

TEST_CASE("Preset metadata json roundtrip", "[config]")
{
    const nlohmann::ordered_json j = SelectedPresetMetadata{};

    CHECK(load_preset_metadata(j).has_value());
}

TEST_CASE("Preset metadata json without a preset name is rejected", "[config]")
{
    nlohmann::ordered_json j = SelectedPresetMetadata{};
    j["printer"].erase("name");

    const auto result = load_preset_metadata(j);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("'name'") != std::string::npos);
}
