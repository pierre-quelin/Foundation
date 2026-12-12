/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */
#pragma once

#include "tests/statemachine/GuardRuntime_sm_fwd.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace tests::statemachine
{

class GuardRuntime
{
public:
    struct State
    {
        enum Id : std::uint32_t
        {
            Outer_Idle,
            Outer_A,
            Outer_B,
            Outer_C,
            Outer_InnerDone,
            Done,
            MAX
        };
    };

    class FrontEndStub
    {
    public:
        template <typename Machine, typename Event>
        static void postEvent(Machine& machine, const Event& event)
        {
            machine.process_event(event);
        }

        template <typename Work>
        void schedule(Work&& work)
        {
            std::forward<Work>(work)();
        }
    };

    GuardRuntime();
    ~GuardRuntime();

    GuardRuntime(const GuardRuntime&)            = delete;
    GuardRuntime& operator=(const GuardRuntime&) = delete;

    void postGo();
    void evaluate();

    void state(State::Id id) { _stateId.store(id); }
    [[nodiscard]] State::Id currentState() const { return _stateId.load(); }
    [[nodiscard]] FrontEndStub& frontEnd() { return _frontEnd; }

    void setGuardValues(bool innerChoice, bool outerChoice,
                        bool first, bool second, bool fallback);
    [[nodiscard]] const std::vector<std::string>& guardCalls() const { return _guardCalls; }
    [[nodiscard]] std::size_t checkActions() const { return _checkActions; }

private:
    std::atomic<State::Id> _stateId{State::MAX};
    FrontEndStub _frontEnd;
    std::vector<std::string> _guardCalls;
    std::size_t _checkActions{0U};
    bool _innerChoice{false};
    bool _outerChoice{false};
    bool _first{false};
    bool _second{false};
    bool _fallback{false};

#include "tests/statemachine/GuardRuntime_sm_decl.h"
};

} // namespace tests::statemachine
