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
    BOOST_CHECK(smh.find("<boost/mp11.hpp>") != std::string::npos);
    BOOST_CHECK(smh.find("<boost/msm/backmp11/state_machine.hpp>") != std::string::npos);
    BOOST_CHECK(smh.find("<boost/msm/front/functor_row.hpp>") != std::string::npos);
    BOOST_CHECK(smh.find("BOOST_MPL_LIMIT_VECTOR_SIZE") == std::string::npos);
    BOOST_CHECK(smh.find("boost::mp11::mp_list<") != std::string::npos);
    BOOST_CHECK(smh.find("boost::msm::backmp11::state_machine<MyDeviceSm_>") != std::string::npos);
    BOOST_CHECK(smh.find("struct TransferEvt") != std::string::npos);
    BOOST_CHECK(smh.find("struct CheckEvt") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_Idle, TransferEvt, None, Act_triggerCheck_Transfer>") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_Idle, CheckEvt, Ready_WaitingTray, None, Grd_guard_2_Check>") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_Idle, CheckEvt, Ready_NoTray, None, Grd_guard_else_2_Check>") != std::string::npos);
    BOOST_CHECK(smh.find("callEntry_Ready_WaitingTray") != std::string::npos);
    BOOST_CHECK(smh.find("callExit_Ready_WaitingTray") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_WaitingTray, TrayPresentEvt, Ready_Tray>") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_Idle, HeartbeatEvt, None, Act_action_idleOnHeartbeat>") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_WaitingTray, BlockedEvt, Ready_Jam, Act_action_waitingTrayOnBlocked, Grd_guard_3_Blocked>") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_Tray, TransferEvt, Ready_WaitingTray, None, Grd_guard_4_Transfer>") != std::string::npos);
    BOOST_CHECK(smh.find("Row<Ready_Tray, TrayAbsentEvt, Ready_NoTray, Act_action_trayOnTrayAbsent>") != std::string::npos);
    BOOST_CHECK(smh.find("TransitionRowCount = 22u") != std::string::npos);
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
    const auto triggerPosition = smh.find("Row<Idle, StartEvt, None, Act_triggerCheck_Start>", tableStart);
    const auto firstGuardPosition = smh.find("Row<Idle, CheckEvt, Ready, Act_action_idleOnCheck, Grd_guard_1_Check>", tableStart);
    const auto elsePosition = smh.find("Row<Idle, CheckEvt, Rejected, None, Grd_guard_else_1_Check>", tableStart);
    const auto secondGuardPosition = smh.find("Row<Idle, CheckEvt, Rejected, None, Grd_guard_2_Check>", tableStart);
    BOOST_REQUIRE(triggerPosition != std::string::npos);
    BOOST_REQUIRE(firstGuardPosition != std::string::npos);
    BOOST_REQUIRE(elsePosition != std::string::npos);
    BOOST_REQUIRE(secondGuardPosition != std::string::npos);
    BOOST_CHECK(secondGuardPosition < elsePosition);
    BOOST_CHECK(elsePosition < firstGuardPosition);
    BOOST_CHECK(firstGuardPosition < triggerPosition);

    BOOST_CHECK(smh.find("struct Grd_guard_else_1_Check") != std::string::npos);
    BOOST_CHECK(smh.find("action_idleOnCheck") != std::string::npos);
    const auto cacheResetPosition = smh.find("this->resetGuardEvaluations();");
    const auto eventDispatchPosition = smh.find("return Base::process_event(event);");
    BOOST_REQUIRE(cacheResetPosition != std::string::npos);
    BOOST_REQUIRE(eventDispatchPosition != std::string::npos);
    BOOST_CHECK(cacheResetPosition < eventDispatchPosition);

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
    BOOST_CHECK_NO_THROW((void)StateMachineCppGenerator::emit(doc));
}

BOOST_AUTO_TEST_CASE(statemachine_cpp_generator_emits_virtual_handlers)
{
    constexpr const char* json = R"({
      "$schema": "foundation-smd-5",
      "machine": "BaseHal",
      "genopt": { "namespace": "sample::statemachine", "virtualHandlers": true },
      "initial": "Idle",
      "states": [
        {
          "name": "Idle",
          "events": [
            { "event": "^entry", "action": "^handler" },
            { "event": "^exit", "action": "^handler" },
            { "event": "go", "to": "Done", "action": "^handler" }
          ],
          "guards": [{ "guard": "canAdvance", "to": "Done" }]
        },
        { "name": "Done" }
      ]
    })";

    const auto files = StateMachineCppGenerator::emit(SmdParser::parse(json));
    BOOST_CHECK(files.count(handlersFile("BaseHal")) == 0);

    const auto& decl = files.at(smDeclFile("BaseHal"));
    BOOST_CHECK(decl.find("protected:") != std::string::npos);
    BOOST_CHECK(decl.find("virtual void idleEntry() {}") != std::string::npos);
    BOOST_CHECK(decl.find("virtual void idleExit() {}") != std::string::npos);
    BOOST_CHECK(decl.find("virtual bool canAdvance() { return false; }") != std::string::npos);
    BOOST_CHECK(decl.find("virtual void idleOnGo() {}") != std::string::npos);
    BOOST_CHECK(decl.find("private:\n\n    std::unique_ptr<BaseHalSm> _stateMachine;") !=
                std::string::npos);
}
