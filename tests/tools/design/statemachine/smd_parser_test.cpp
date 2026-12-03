/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/statemachine/SmdNaming.hpp"
#include "tools/design/statemachine/SmdParser.hpp"
#include "tools/design/statemachine/SmdPilotValidator.hpp"

#include <boost/test/unit_test.hpp>

#include <algorithm>
#include <filesystem>
#include <string>

using namespace tools::design::statemachine::smd;

namespace
{

[[nodiscard]] std::filesystem::path myDeviceSpecPath()
{
#ifdef FOUNDATION_SOURCE_DIR
    return std::filesystem::path(FOUNDATION_SOURCE_DIR) / "src" / "sample" / "statemachine" / "MyDevice.smd";
#else
    return std::filesystem::path("src/sample/statemachine/MyDevice.smd");
#endif
}

} // namespace

BOOST_AUTO_TEST_CASE(smd_naming_conventions)
{
    BOOST_CHECK_EQUAL(entryHandlerName("WaitingTray"), "waitingTrayEntry");
    BOOST_CHECK_EQUAL(exitHandlerName("WaitingTray"), "waitingTrayExit");
    BOOST_CHECK_EQUAL(transitionHandlerName("Idle", "transfer"), "idleOnTransfer");
    BOOST_CHECK_EQUAL(msmEventName("transfer"), "TransferEvt");
    BOOST_CHECK_EQUAL(smHeaderFile("MyDevice"), "MyDevice_sm.h");
}

BOOST_AUTO_TEST_CASE(smd_parser_loads_smd5_sample)
{
    const auto doc = SmdParser::loadFile(myDeviceSpecPath().string());
    BOOST_CHECK_EQUAL(doc.schema, "foundation-smd-5");
    BOOST_CHECK_EQUAL(doc.machine, "MyDevice");
    BOOST_CHECK_EQUAL(doc.ns, "sample::statemachine");
    BOOST_CHECK_EQUAL(doc.generator, "statemachine-cpp");
    BOOST_CHECK_EQUAL(doc.initial, "NotReady");
    BOOST_REQUIRE_EQUAL(doc.states.size(), 6u);
    BOOST_REQUIRE_EQUAL(doc.composites.size(), 1u);
    BOOST_CHECK_EQUAL(doc.composites.front().name, "Ready");
    BOOST_REQUIRE_EQUAL(doc.transitions.size(), 20u);
    BOOST_REQUIRE_EQUAL(doc.events.size(), 8u);
    BOOST_CHECK(std::find(doc.events.begin(), doc.events.end(), "check") != doc.events.end());
    BOOST_CHECK(std::find(doc.events.begin(), doc.events.end(), "transferTimeout") != doc.events.end());
    BOOST_CHECK(doc.compositeInitialLeaf.at("Ready") == "Ready_Idle");
}

BOOST_AUTO_TEST_CASE(smd_parser_preserves_guard_expressions_and_priority)
{
    constexpr const char* json = R"JSON({
      "$schema": "foundation-smd-5",
      "machine": "Gate",
      "genopt": { "namespace": "sample::statemachine" },
      "initial": "Idle",
      "states": [
        {
          "name": "Idle",
          "events": [{ "event": "start", "action": "^check" }],
          "guards": [
            { "guard": "first && (!second || third)", "to": "Ready", "else": "Rejected" },
            { "guard": "fallback", "to": "Rejected" }
          ]
        },
        { "name": "Ready" },
        { "name": "Rejected" }
      ]
    })JSON";

    const auto doc = SmdParser::parse(json);
    BOOST_REQUIRE_EQUAL(doc.transitions.size(), 3u);
    BOOST_CHECK(doc.transitions[0].kind == TransitionKind::TriggerCheck);
    BOOST_CHECK(doc.transitions[1].kind == TransitionKind::OnCheck);
    BOOST_CHECK_EQUAL(doc.transitions[1].guard, "first && (!second || third)");
    BOOST_CHECK_EQUAL(doc.transitions[1].to, "Ready");
    BOOST_CHECK_EQUAL(doc.transitions[1].elseTo, "Rejected");
    BOOST_CHECK_EQUAL(doc.transitions[1].actionHandler, "");
    BOOST_CHECK(doc.transitions[2].kind == TransitionKind::OnCheck);
    BOOST_CHECK_EQUAL(doc.transitions[2].guard, "fallback");

    const auto parsed = parseGuardExpression("first && (!second || third)");
    BOOST_REQUIRE_EQUAL(parsed.methods.size(), 3u);
    BOOST_CHECK_EQUAL(parsed.methods[0], "first");
    BOOST_CHECK_EQUAL(parsed.methods[1], "second");
    BOOST_CHECK_EQUAL(parsed.methods[2], "third");
    BOOST_CHECK_EQUAL(parsed.cppExpression,
                      "(owner->first() && (((!owner->second()) || owner->third())))");
}

BOOST_AUTO_TEST_CASE(smd_parser_expands_nested_composite_border_transitions)
{
    constexpr const char* json = R"({
      "$schema": "foundation-smd-5",
      "machine": "Nested",
      "genopt": { "namespace": "sample::statemachine" },
      "initial": "Outer",
      "states": [
        {
          "name": "Outer",
          "initial": "Inner",
          "events": [{ "event": "leave", "to": "Done" }],
          "states": [
            {
              "name": "Inner",
              "initial": "A",
              "events": [{ "event": "reset", "to": "A" }],
              "states": [{ "name": "A" }, { "name": "B" }]
            },
            { "name": "Plain" }
          ]
        },
        { "name": "Done" }
      ]
    })";

    const auto doc = SmdParser::parse(json);
    BOOST_CHECK_EQUAL(doc.initial, "Outer_Inner_A");

    std::vector<std::string> innerSources;
    std::vector<std::string> outerSources;
    for (const auto& transition : doc.transitions)
    {
        if (transition.on == "reset")
        {
            innerSources.push_back(transition.from);
            BOOST_CHECK_EQUAL(transition.to, "Outer_Inner_A");
        }
        else if (transition.on == "leave")
        {
            outerSources.push_back(transition.from);
            BOOST_CHECK_EQUAL(transition.to, "Done");
        }
    }

    BOOST_REQUIRE_EQUAL(innerSources.size(), 2u);
    BOOST_CHECK_EQUAL(innerSources[0], "Outer_Inner_A");
    BOOST_CHECK_EQUAL(innerSources[1], "Outer_Inner_B");
    BOOST_REQUIRE_EQUAL(outerSources.size(), 3u);
    BOOST_CHECK_EQUAL(outerSources[0], "Outer_Inner_A");
    BOOST_CHECK_EQUAL(outerSources[1], "Outer_Inner_B");
    BOOST_CHECK_EQUAL(outerSources[2], "Outer_Plain");
}

BOOST_AUTO_TEST_CASE(smd_parser_preserves_event_guard_negation)
{
    constexpr const char* json = R"({
      "$schema": "foundation-smd-5",
      "machine": "Gate",
      "genopt": { "namespace": "sample::statemachine" },
      "initial": "Idle",
      "states": [
        {
          "name": "Idle",
          "events": [{ "event": "start", "guard": "!isReady", "to": "Done" }]
        },
        { "name": "Done" }
      ]
    })";

    const auto doc = SmdParser::parse(json);
    BOOST_REQUIRE_EQUAL(doc.transitions.size(), 1u);
    BOOST_CHECK_EQUAL(doc.transitions.front().guard, "!isReady");
    BOOST_CHECK_EQUAL(doc.transitions.front().to, "Done");
}

BOOST_AUTO_TEST_CASE(smd_parser_extracts_lifecycle_actions_and_timers)
{
    constexpr const char* json = R"({
      "$schema": "foundation-smd-5",
      "machine": "TimerPilot",
      "genopt": { "namespace": "sample::statemachine" },
      "timeRequests": [
        { "name": "delay", "event": "timeout", "config": "Delay" }
      ],
      "initial": "Waiting",
      "states": [
        {
          "name": "Waiting",
          "events": [
            { "event": "^entry", "action": ["^handler", { "^arm": "delay" }] },
            { "event": "^exit", "action": ["^handler", { "^cancel": "delay" }] },
            { "event": "timeout", "to": "Done" }
          ]
        },
        { "name": "Done" }
      ]
    })";

    const auto doc = SmdParser::parse(json);
    BOOST_REQUIRE_EQUAL(doc.timeRequests.size(), 1u);
    BOOST_CHECK_EQUAL(doc.timeRequests.front().event, "timeout");
    BOOST_CHECK_EQUAL(doc.timeRequests.front().configKey, "Delay");
    const auto& waiting = doc.states.front();
    BOOST_CHECK(waiting.hasEntry);
    BOOST_CHECK(waiting.hasExit);
    BOOST_CHECK_EQUAL(waiting.onEntry.front().handler, "waitingEntry");
    BOOST_CHECK_EQUAL(waiting.onExit.front().handler, "waitingExit");
    BOOST_REQUIRE_EQUAL(waiting.arm.size(), 1u);
    BOOST_CHECK_EQUAL(waiting.arm.front(), "delay");
    BOOST_REQUIRE_EQUAL(waiting.cancel.size(), 1u);
    BOOST_CHECK_EQUAL(waiting.cancel.front(), "delay");
}

BOOST_AUTO_TEST_CASE(smd_parser_rejects_smd4_and_malformed_guard_expressions)
{
    constexpr const char* smd4 = R"({
      "$schema": "foundation-smd-4",
      "machine": "Old",
      "genopt": { "namespace": "sample::statemachine" },
      "regions": []
    })";
    BOOST_CHECK_THROW((void)SmdParser::parse(smd4), std::runtime_error);
    BOOST_CHECK_THROW((void)parseGuardExpression(""), std::runtime_error);
    BOOST_CHECK_THROW((void)parseGuardExpression("!"), std::runtime_error);
    BOOST_CHECK_THROW((void)parseGuardExpression("(first || second"), std::runtime_error);
    BOOST_CHECK_THROW((void)parseGuardExpression("first && (second ||)"), std::runtime_error);
    BOOST_CHECK_THROW((void)parseGuardExpression("first $ second"), std::runtime_error);
}

BOOST_AUTO_TEST_CASE(smd_parser_rejects_invalid_initial_target_and_timer)
{
    constexpr const char* invalidInitial = R"({
      "$schema": "foundation-smd-5",
      "machine": "X",
      "genopt": { "namespace": "sample::statemachine" },
      "initial": "Missing",
      "states": [{ "name": "Idle" }]
    })";
    constexpr const char* invalidTarget = R"({
      "$schema": "foundation-smd-5",
      "machine": "X",
      "genopt": { "namespace": "sample::statemachine" },
      "initial": "Idle",
      "states": [{ "name": "Idle", "events": [{ "event": "go", "to": "Missing" }] }]
    })";
    constexpr const char* invalidTimer = R"({
      "$schema": "foundation-smd-5",
      "machine": "X",
      "genopt": { "namespace": "sample::statemachine" },
      "initial": "Idle",
      "states": [{
        "name": "Idle",
        "events": [{ "event": "^entry", "action": { "^arm": "missing" } }]
      }]
    })";
    BOOST_CHECK_THROW((void)SmdParser::parse(invalidInitial), std::runtime_error);
    BOOST_CHECK_THROW((void)SmdParser::parse(invalidTarget), std::runtime_error);
    BOOST_CHECK_THROW((void)SmdParser::parse(invalidTimer), std::runtime_error);
}

BOOST_AUTO_TEST_CASE(smd_pilot_validator_expands_guard_expressions)
{
    constexpr const char* json = R"({
      "$schema": "foundation-smd-5",
      "machine": "Gate",
      "genopt": { "namespace": "sample::statemachine" },
      "initial": "Idle",
      "states": [
        { "name": "Idle", "events": [{ "event": "go", "guard": "left && !right", "to": "Done" }] },
        { "name": "Done" }
      ]
    })";
    const auto doc = SmdParser::parse(json);
    const auto methods = SmdPilotValidator::requiredMethods(doc);
    BOOST_REQUIRE_EQUAL(methods.size(), 2u);
    BOOST_CHECK_EQUAL(methods[0].name, "left");
    BOOST_CHECK(methods[0].isGuard);
    BOOST_CHECK_EQUAL(methods[1].name, "right");
    BOOST_CHECK(methods[1].isGuard);
    BOOST_CHECK_NO_THROW(SmdPilotValidator::validateSource(
        doc, "bool Gate::left() {}\nbool Gate::right() {}"));
}

BOOST_AUTO_TEST_CASE(smd_pilot_validator_loads_my_device_handlers)
{
    const auto doc = SmdParser::loadFile(myDeviceSpecPath().string());
    const auto handlersPath = myDeviceSpecPath().parent_path() / handlersFile(doc.machine);
    BOOST_REQUIRE(std::filesystem::exists(handlersPath));
    BOOST_CHECK_NO_THROW(SmdPilotValidator::validateFile(doc, handlersPath.string()));
}
