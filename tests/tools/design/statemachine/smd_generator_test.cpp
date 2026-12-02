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
#include "tools/design/statemachine/StateMachineCppGenerator.hpp"
#include "tools/design/statemachine/StateMachineLimits.hpp"

#include <boost/test/unit_test.hpp>

#include <string>

using namespace tools::design::statemachine::smd;

BOOST_AUTO_TEST_CASE(statemachine_cpp_generator_emits_smd5_my_device)
{
    const auto doc = SmdParser::loadFile(
        std::string{FOUNDATION_SOURCE_DIR} + "/src/sample/statemachine/MyDevice.smd");
    const auto files = StateMachineCppGenerator::emit(doc);
    BOOST_REQUIRE(files.count(smHeaderFile("MyDevice")) != 0);
    BOOST_REQUIRE(files.count(smSourceFile("MyDevice")) != 0);
    BOOST_REQUIRE(files.count(smDeclFile("MyDevice")) != 0);

    const auto& smh = files.at(smHeaderFile("MyDevice"));
    BOOST_CHECK(smh.find("struct TransferEvt") != std::string::npos);
    BOOST_CHECK(smh.find("struct CheckEvt") != std::string::npos);
    BOOST_CHECK(smh.find("SmAiRow_Ready_Idle_TransferEvt") != std::string::npos);
    BOOST_CHECK(smh.find("SmGRow_Ready_Idle_CheckEvt_Ready_WaitingTray") != std::string::npos);
    BOOST_CHECK(smh.find("SmGRow_Ready_Idle_CheckEvt_Ready_NoTray_else") != std::string::npos);
    BOOST_CHECK(smh.find("callEntry_Ready_WaitingTray") != std::string::npos);
    BOOST_CHECK(smh.find("callExit_Ready_WaitingTray") != std::string::npos);
    BOOST_CHECK(smh.find("_row<Ready_WaitingTray, TrayPresentEvt, Ready_Tray>") != std::string::npos);
    BOOST_CHECK(smh.find("SmAiRow_Ready_Idle_HeartbeatEvt") != std::string::npos);
    BOOST_CHECK(smh.find("SmRow_Ready_WaitingTray_BlockedEvt_Ready_Jam") != std::string::npos);
    BOOST_CHECK(smh.find("SmGRow_Ready_Tray_TransferEvt_Ready_WaitingTray") != std::string::npos);
    BOOST_CHECK(smh.find("SmARow_Ready_Tray_TrayAbsentEvt_Ready_NoTray") != std::string::npos);
    BOOST_CHECK(smh.find("TransitionRowCount = 22u") != std::string::npos);
    BOOST_CHECK(smh.find("static_assert(TransitionRowCount <= " +
                         std::to_string(MsmMaxTransitionRows)) != std::string::npos);
    BOOST_CHECK(smh.find("resetGuardEvaluations()") != std::string::npos);

    const auto& smcpp = files.at(smSourceFile("MyDevice"));
    BOOST_CHECK(smcpp.find("void MyDeviceSm_::callEntry_Ready_WaitingTray") != std::string::npos);
    BOOST_CHECK(smcpp.find("self.owner->enterReady_WaitingTray") != std::string::npos);
    BOOST_CHECK(smcpp.find("idleEntry();") != std::string::npos);
    BOOST_CHECK(smcpp.find("waitingTrayExit();") != std::string::npos);
    BOOST_CHECK(smcpp.find("void MyDeviceSm_::triggerCheck_Transfer(TransferEvt const&)") != std::string::npos);
    BOOST_CHECK(smcpp.find("syncComposites({\"Ready\"})") != std::string::npos);
    BOOST_CHECK(smcpp.find("owner->isReady();") != std::string::npos);

    const auto& decl = files.at(smDeclFile("MyDevice"));
    BOOST_CHECK(decl.find("friend struct MyDeviceSm_;") != std::string::npos);
    BOOST_CHECK(decl.find("void idleEntry();") != std::string::npos);
    BOOST_CHECK(decl.find("syncComposites") != std::string::npos);
    BOOST_CHECK(decl.find("void idleOnTransfer();") == std::string::npos);
    BOOST_CHECK(decl.find("std::unique_ptr<MyDeviceSm>") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(statemachine_cpp_generator_preserves_guard_order_and_evaluation)
{
    constexpr const char* json = R"({
      "$schema": "foundation-smd-5",
      "machine": "Gate",
      "genopt": { "namespace": "sample::statemachine", "trace": true },
      "initial": "Idle",
      "states": [
        {
          "name": "Idle",
          "events": [{ "event": "start", "action": "^check" }],
          "guards": [
            {
              "guard": "left && !right || third",
              "to": "Ready",
              "else": "Rejected",
              "action": "^handler"
            },
            { "guard": "fallback", "to": "Rejected" }
          ]
        },
        { "name": "Ready" },
        { "name": "Rejected" }
      ]
    })";

    const auto files = StateMachineCppGenerator::emit(SmdParser::parse(json));
    const auto& smh = files.at(smHeaderFile("Gate"));
    const auto& smcpp = files.at(smSourceFile("Gate"));
    const auto tableStart = smh.find("using transition_table");
    BOOST_REQUIRE(tableStart != std::string::npos);
    const auto triggerPosition = smh.find("SmAiRow_Idle_StartEvt_Idle", tableStart);
    const auto firstGuardPosition = smh.find("SmRow_Idle_CheckEvt_Ready", tableStart);
    const auto elsePosition = smh.find("SmGRow_Idle_CheckEvt_Rejected_else", tableStart);
    const auto secondGuardPosition = smh.find("SmGRow_Idle_CheckEvt_Rejected", tableStart);
    BOOST_REQUIRE(triggerPosition != std::string::npos);
    BOOST_REQUIRE(firstGuardPosition != std::string::npos);
    BOOST_REQUIRE(elsePosition != std::string::npos);
    BOOST_REQUIRE(secondGuardPosition != std::string::npos);
    BOOST_CHECK(secondGuardPosition < elsePosition);
    BOOST_CHECK(elsePosition < firstGuardPosition);
    BOOST_CHECK(firstGuardPosition < triggerPosition);

    BOOST_CHECK(smh.find("struct SmGRow_Idle_CheckEvt_Rejected_else") != std::string::npos);
    BOOST_CHECK(smh.find("action_idleOnCheck") != std::string::npos);
    const auto cacheResetPosition = smh.find("this->resetGuardEvaluations();");
    const auto eventDispatchPosition = smh.find("return Base::process_event(event);");
    BOOST_REQUIRE(cacheResetPosition != std::string::npos);
    BOOST_REQUIRE(eventDispatchPosition != std::string::npos);
    BOOST_CHECK(cacheResetPosition < eventDispatchPosition);
    const auto elseRowStart = smh.find("struct SmGRow_Idle_CheckEvt_Rejected_else");
    const auto elseRowEnd = smh.find("};", elseRowStart);
    BOOST_REQUIRE(elseRowStart != std::string::npos);
    BOOST_REQUIRE(elseRowEnd != std::string::npos);
    BOOST_CHECK(smh.substr(elseRowStart, elseRowEnd - elseRowStart).find("action_call") ==
                std::string::npos);

    BOOST_CHECK(smcpp.find(
                    "_guardValue_1 = ((owner->left() && (!owner->right())) || owner->third());") !=
                std::string::npos);
    BOOST_CHECK(smcpp.find("const bool guard0") == std::string::npos);
    BOOST_CHECK(smcpp.find("_guardEvaluated_1 = true;") != std::string::npos);
    BOOST_CHECK(smcpp.find("return _guardValue_1;") != std::string::npos);
    BOOST_CHECK(smcpp.find("const bool ok = !value;") != std::string::npos);
    BOOST_CHECK(smcpp.find("const bool ok = !value;") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(statemachine_cpp_generator_handles_entry_checks_and_timer_actions)
{
    constexpr const char* json = R"({
      "$schema": "foundation-smd-5",
      "machine": "TimerPilot",
      "genopt": { "namespace": "sample::statemachine", "generator": "statemachine-cpp" },
      "timeRequests": [
        { "name": "delay", "event": "timeout", "config": "Delay" }
      ],
      "initial": "Waiting",
      "states": [
        {
          "name": "Waiting",
          "events": [
            { "event": "^entry", "action": ["^handler", "^check", { "^arm": "delay" }] },
            { "event": "^exit", "action": ["^handler", { "^cancel": "delay" }] },
            { "event": "timeout", "to": "Done" }
          ],
          "guards": [{ "guard": "ready", "to": "Done" }]
        },
        { "name": "Done" }
      ]
    })";

    const auto files = StateMachineCppGenerator::emit(SmdParser::parse(json));
    const auto& smcpp = files.at(smSourceFile("TimerPilot"));
    const auto& decl = files.at(smDeclFile("TimerPilot"));
    BOOST_CHECK(smcpp.find("_stateMachine->process_event(CheckEvt{});") != std::string::npos);
    BOOST_CHECK(smcpp.find("armTimeout(_delay)") != std::string::npos);
    BOOST_CHECK(smcpp.find("cancelTimeout(_delay)") != std::string::npos);
    BOOST_CHECK(decl.find("TimeRequest _delay") != std::string::npos);
    BOOST_CHECK(decl.find("void onDelay()") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(statemachine_cpp_generator_rejects_unknown_backend)
{
    Document doc;
    doc.machine   = "X";
    doc.ns        = "sample::statemachine";
    doc.generator = "other-backend";
    doc.initial   = "Idle";
    doc.events    = {"go"};
    State idleState;
    idleState.name    = "Idle";
    idleState.initial = true;
    doc.states.push_back(idleState);

    BOOST_CHECK_THROW((void)StateMachineCppGenerator::emit(doc), std::runtime_error);
}
BOOST_AUTO_TEST_CASE(statemachine_cpp_generator_enforces_transition_row_limit)
{
    Document doc;
    doc.machine   = "TooBig";
    doc.ns        = "sample::statemachine";
    doc.generator = "statemachine-cpp";
    doc.initial   = "S0";
    doc.events    = {"check"};

    for (int i = 0; i < 32; ++i)
    {
        State state;
        state.name = "S" + std::to_string(i);
        if (i == 0)
        {
            state.initial = true;
        }
        doc.states.push_back(state);

        if (i + 1 < 32)
        {
            Transition transition;
            transition.kind  = TransitionKind::OnCheck;
            transition.from  = "S" + std::to_string(i);
            transition.on    = "check";
            transition.to    = "S" + std::to_string(i + 1);
            transition.guard = "always";
            doc.transitions.push_back(std::move(transition));
        }
    }

    BOOST_REQUIRE_EQUAL(StateMachineCppGenerator::countTransitionRows(doc), 31u);
    BOOST_CHECK_THROW((void)StateMachineCppGenerator::emit(doc), std::runtime_error);
}
