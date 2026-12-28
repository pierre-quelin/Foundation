/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/config/SchemaValidator.hpp"

#include <boost/test/unit_test.hpp>

#include <filesystem>
#include <stdexcept>
#include <string>
#include <unordered_set>

namespace
{

using tools::design::config::defaultConfigSchema;
using tools::design::config::loadValidatedJsonFile;
using tools::design::config::SchemaValidationOptions;
using tools::design::config::validateJsonSchema;
using tools::design::config::validateJsonSchemaOrThrow;
using util::json::Json;

} // namespace

BOOST_AUTO_TEST_SUITE(config_schema_validator_suite)

BOOST_AUTO_TEST_CASE(schema_accepts_fixture_and_platform_overlay)
{
    const Json doc = Json::parse(R"({
      "GlobalObjects": [
        { "Item": "Serport" }
      ],
      "Serport": {
        "InstanceOf": "os::serport::FactorySerport",
        "LogLevel": "DEBUG",
        "Platform": {
          "Local": {
            "Bridged": "os::serport::SerportBridge"
          },
          "Remote": {
            "InstanceOf": "os::serport::SerportGhost"
          }
        }
      }
    })");

    const auto issues = validateJsonSchema(doc);
    BOOST_CHECK(issues.empty());

    const auto fixturePath =
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path().parent_path() /
        "fixtures" / "main.json";
    const auto fixture = loadValidatedJsonFile(fixturePath);
    BOOST_CHECK(fixture.is_object());
}

BOOST_AUTO_TEST_CASE(schema_reports_missing_required_and_type_mismatch)
{
    const Json bad = Json::parse(R"({
      "GlobalObjects": [
        { "Comment": "missing Item key" }
      ],
      "Serport": {
        "InstanceOf": "os::serport::FactorySerport",
        "LogLevel": 42
      }
    })");

    SchemaValidationOptions opts;
    opts.filePath = "cfg/bad.json";

    const auto issues = validateJsonSchema(bad, defaultConfigSchema(), opts);
    BOOST_REQUIRE_EQUAL(issues.size(), 2U);
    BOOST_CHECK_EQUAL(issues[0].filePath, "cfg/bad.json");
    BOOST_CHECK_EQUAL(issues[0].pointer, "/GlobalObjects/0/Item");
    BOOST_CHECK(issues[0].message.find("missing required property 'Item'") != std::string::npos);

    BOOST_CHECK_EQUAL(issues[1].pointer, "/Serport/LogLevel");
    BOOST_CHECK(issues[1].message.find("expected type 'string'") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(schema_rejects_unauthorized_or_malformed_component_types)
{
    const Json doc = Json::parse(R"({
      "Port": {
        "InstanceOf": "evil::pkg::Backdoor"
      },
      "BadSyntax": {
        "InstanceOf": "bad type!"
      }
    })");

    SchemaValidationOptions opts;
    opts.filePath          = "cfg/main.json";
    opts.allowedInstanceOf = {
        "os::serport::FactorySerport",
        "os::serport::SerportBridge",
        "os::serport::SerportGhost"
    };

    BOOST_CHECK_EXCEPTION(
        validateJsonSchemaOrThrow(doc, defaultConfigSchema(), opts),
        std::runtime_error,
        [](const std::runtime_error& err) {
            const std::string msg = err.what();
            return msg.find("cfg/main.json:/Port/InstanceOf") != std::string::npos &&
                   msg.find("unauthorized component type 'evil::pkg::Backdoor'") != std::string::npos &&
                   msg.find("/BadSyntax/InstanceOf") != std::string::npos;
        });
}

BOOST_AUTO_TEST_SUITE_END()
