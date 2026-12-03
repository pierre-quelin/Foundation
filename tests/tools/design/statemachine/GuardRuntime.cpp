/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tests/statemachine/GuardRuntime.h"

#include "tests/statemachine/GuardRuntime_sm.h"

namespace tests::statemachine
{

GuardRuntime::GuardRuntime() : _stateMachine{std::make_unique<GuardRuntimeSm>()}
{
    static_cast<GuardRuntimeSm_&>(*_stateMachine).owner = this;
    _stateMachine->start();
}

GuardRuntime::~GuardRuntime() = default;

void GuardRuntime::postGo()
{
    _stateMachine->process_event(GoEvt{});
}

void GuardRuntime::evaluate()
{
    _stateMachine->process_event(EvaluateEvt{});
}

void GuardRuntime::setGuardValues(const bool innerChoice,
                                  const bool outerChoice,
                                  const bool first,
                                  const bool second,
                                  const bool fallback)
{
    _guardCalls.clear();
    _checkActions = 0U;
    _innerChoice = innerChoice;
    _outerChoice = outerChoice;
    _first       = first;
    _second      = second;
    _fallback    = fallback;
}

bool GuardRuntime::innerChoice()
{
    _guardCalls.emplace_back("innerChoice");
    return _innerChoice;
}

bool GuardRuntime::outerChoice()
{
    _guardCalls.emplace_back("outerChoice");
    return _outerChoice;
}

bool GuardRuntime::first()
{
    _guardCalls.emplace_back("first");
    return _first;
}

bool GuardRuntime::second()
{
    _guardCalls.emplace_back("second");
    return _second;
}

bool GuardRuntime::fallback()
{
    _guardCalls.emplace_back("fallback");
    return _fallback;
}

void GuardRuntime::idleOnCheck()
{
    ++_checkActions;
}

} // namespace tests::statemachine
