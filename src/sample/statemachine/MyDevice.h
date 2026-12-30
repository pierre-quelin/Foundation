/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file MyDevice.h
 * @brief Reference pilot — flat + nested state machine patterns (see MyDevice.smd).
 */
#pragma once

#include "io/in/IIn.h"
#include "io/out/IOut.h"
#include "sample/statemachine/MyDevice_sm_fwd.h"
#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/objkit/ObjKit.hpp"
#include "tools/design/signal/Signal.hpp"
#include "tools/design/time/TimeRequest.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/** @brief Sample state-machine device demonstrating generated Boost.MSM integration. */
namespace sample::statemachine
{

/**
 * @brief Reference device — user API: @c transfer() / @c reset().
 *
 * @c MyDevice.smd is the Foundation reference (all @c events shapes, composites, timers).
 */
class MyDevice : public tools::design::objkit::ObjKit
{
public:
    /** @brief State identifiers for the sample @ref sample::statemachine::MyDevice state machine. */
    struct State
    {
        /** @brief Id. */
        enum Id : std::uint32_t
        {
            NotReady = 0,
            Ready_Idle,
            Ready_WaitingTray,
            Ready_Tray,
            Ready_NoTray,
            Ready_Jam,
            MAX
        };
    };

    /** @brief Event message definitions for @ref sample::statemachine::MyDevice. */
    struct Msg
    {
        /** @brief Id. */
        enum Id : std::uint32_t
        {
            heartbeat = 0,
            transfer,
            reset,
            transferTimeout,
            trayPresent,
            trayAbsent,
            blocked,
            MAX
        };
    };

    /** @brief StateMachine. */
    using StateMachine = MyDeviceSm;

    /** @brief state. */
    tools::design::signal::Signal<void(State::Id)> state;

    /** @brief MyDevice. */
    MyDevice(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);

    ~MyDevice() override;

    /** @brief transfer. */
    void transfer();
    /** @brief reset. */
    void reset();

    /** @brief stateId. */
    [[nodiscard]] State::Id stateId() const
    {
        return static_cast<State::Id>(_stateId.load());
    }

private:
    void trayInputOnPresent();
    void trayInputOnAbsent();
    void onTrayInputChanged(unsigned int value);

    std::shared_ptr<io::in::IIn> _inOccupied;
    std::shared_ptr<io::out::IOut> _outTransfer;
    tools::design::signal::ScopedConnection _inOccupiedCnx;

    std::atomic<State::Id> _stateId{State::Id::NotReady};
    bool _canTransfer{true};
    bool _isReady{true};
    bool _isBlocked{false};

#if !defined(DOXYGEN_SHOULD_SKIP_THIS)
#include "sample/statemachine/MyDevice_sm_decl.h"
#endif
};

} // namespace sample::statemachine
