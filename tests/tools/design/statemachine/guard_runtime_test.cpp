/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tests/statemachine/GuardRuntime.h"

#include <boost/test/unit_test.hpp>

#include <string>
#include <vector>

using tests::statemachine::GuardRuntime;

BOOST_AUTO_TEST_CASE(guard_runtime_prefers_leaf_transition_over_composite)
{
    GuardRuntime machine;
    BOOST_CHECK(machine.currentState() == GuardRuntime::State::Outer_Idle);

    machine.setGuardValues(true, true, false, false, false);
    machine.postGo();

    BOOST_CHECK(machine.currentState() == GuardRuntime::State::Outer_InnerDone);
    BOOST_REQUIRE_EQUAL(machine.guardCalls().size(), 1u);
    BOOST_CHECK_EQUAL(machine.guardCalls()[0], "innerChoice");
}

BOOST_AUTO_TEST_CASE(guard_runtime_uses_composite_transition_when_leaf_guard_fails)
{
    GuardRuntime machine;
    machine.setGuardValues(false, true, false, false, false);

    machine.postGo();

    BOOST_CHECK(machine.currentState() == GuardRuntime::State::Done);
    BOOST_REQUIRE_EQUAL(machine.guardCalls().size(), 2u);
    BOOST_CHECK_EQUAL(machine.guardCalls()[0], "innerChoice");
    BOOST_CHECK_EQUAL(machine.guardCalls()[1], "outerChoice");
}

BOOST_AUTO_TEST_CASE(guard_runtime_keeps_state_when_all_event_guards_fail)
{
    GuardRuntime machine;
    machine.setGuardValues(false, false, false, false, false);

    machine.postGo();

    BOOST_CHECK(machine.currentState() == GuardRuntime::State::Outer_Idle);
    BOOST_REQUIRE_EQUAL(machine.guardCalls().size(), 2u);
    BOOST_CHECK_EQUAL(machine.guardCalls()[0], "innerChoice");
    BOOST_CHECK_EQUAL(machine.guardCalls()[1], "outerChoice");
}

BOOST_AUTO_TEST_CASE(guard_runtime_short_circuits_completion_guards_and_takes_else)
{
    GuardRuntime machine;
    machine.setGuardValues(false, false, false, true, false);

    machine.evaluate();

    BOOST_CHECK(machine.currentState() == GuardRuntime::State::Outer_C);
    BOOST_REQUIRE_EQUAL(machine.guardCalls().size(), 2u);
    BOOST_CHECK_EQUAL(machine.guardCalls()[0], "first");
    BOOST_CHECK_EQUAL(machine.guardCalls()[1], "fallback");
    BOOST_CHECK_EQUAL(machine.checkActions(), 0u);
}

BOOST_AUTO_TEST_CASE(guard_runtime_stops_after_first_matching_completion_guard)
{
    GuardRuntime machine;
    machine.setGuardValues(false, false, true, true, false);

    machine.evaluate();

    BOOST_CHECK(machine.currentState() == GuardRuntime::State::Outer_A);
    BOOST_REQUIRE_EQUAL(machine.guardCalls().size(), 2u);
    BOOST_CHECK_EQUAL(machine.guardCalls()[0], "first");
    BOOST_CHECK_EQUAL(machine.guardCalls()[1], "second");
    BOOST_CHECK_EQUAL(machine.checkActions(), 0u);
}

BOOST_AUTO_TEST_CASE(guard_runtime_runs_action_only_on_guard_true_branch)
{
    GuardRuntime machine;
    machine.setGuardValues(false, false, true, false, true);

    machine.evaluate();

    BOOST_CHECK(machine.currentState() == GuardRuntime::State::Outer_B);
    BOOST_REQUIRE_EQUAL(machine.guardCalls().size(), 3u);
    BOOST_CHECK_EQUAL(machine.guardCalls()[0], "first");
    BOOST_CHECK_EQUAL(machine.guardCalls()[1], "second");
    BOOST_CHECK_EQUAL(machine.guardCalls()[2], "fallback");
    BOOST_CHECK_EQUAL(machine.checkActions(), 1u);
}
