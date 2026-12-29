/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file BoardBridge.cpp
 */

#include "io/board/BoardBridge.hpp"

#include "tools/design/config/Reference.hpp"
#include "tools/design/factory/InstanceRegistry.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"
#include "tools/design/ipc/IpcException.hpp"
#include "tools/design/ipc/LinkState.hpp"

#include <chrono>
#include <stdexcept>
#include <utility>

namespace io::board
{

namespace
{
tools::design::ipc::IEventBus& requireEventBus(const tools::design::ApplicationServices& app)
{
    if (!app.eventBus)
        throw std::logic_error("Board: eventBus not wired");
    return *app.eventBus;
}

std::shared_ptr<IBoard> requireBridgedInstance(const tools::design::ApplicationServices& app,
                                const tools::design::config::Node& node)
{
    if (!app.instances)
        throw std::logic_error("BoardBridge: InstanceRegistry not configured");
    const auto key = tools::design::config::instancePath(node.path());
    if (auto p = app.instances->find<IBoard>(key))
        return p;
    throw std::logic_error("BoardBridge: no local IBoard at '" + key + "'");
}

} // namespace

BoardBridge::BoardBridge(const tools::design::ApplicationServices& a, const tools::design::config::Node& n) :
    BoardBridge(a, n, requireBridgedInstance(a, n)) {}

BoardBridge::BoardBridge(const tools::design::ApplicationServices& a,
                         const tools::design::config::Node& n,
                         std::shared_ptr<IBoard> inst) :
    _bus(requireEventBus(a)), _transport(_bus.transport()),
    _topics(_bus.topicScheme(), tools::design::config::instancePath(n.path()), "board"),
    _ownedInstance(std::move(inst)), _instance(*_ownedInstance) {}

BoardBridge::~BoardBridge()
{
    try
    {
        stop();
    }
    catch (...)
    {
    }
}

void BoardBridge::publishStatus(bool ready)
{
    tools::design::ipc::Envelope env{_topics.status(), util::json::Json{{"ready", ready}}.dump(), true};
    _transport.publish(env);
}

void BoardBridge::start()
{
    {
        std::lock_guard lk(_mutex);
        if (_started)
            return;
        _started = true;
    }
    _cmdSub  = _transport.subscribe(_topics.cmd(), [this](const auto& e)
                                   { onCmd(e); });
    _sigConn = _instance.stateChanged.connect([this](IBoard::State)
                                              { publishState(); });
    publishState();
    publishStatus(true);
}

void BoardBridge::stop()
{
    {
        std::lock_guard lk(_mutex);
        if (!_started)
            return;
        _started = false;
    }
    _sigConn.disconnect();
    if (_cmdSub)
    {
        _transport.unsubscribe(_cmdSub);
        _cmdSub = 0;
    }
    try
    {
        publishStatus(false);
    }
    catch (...)
    {
    }
}

void BoardBridge::onCmd(const tools::design::ipc::Envelope& env)
{
    util::json::Json rep{{"ok", false}};
    try
    {
        const auto req = util::json::Json::parse(env.payload);
        rep["corr"]    = req.value("corr", "");
        if (req.value("op", "") == "init")
        {
            rep["ok"] = (_instance.init() == io::IoError::None);
            publishState();
        }
    }
    catch (...)
    {
    }
    try
    {
        _transport.publish({_topics.rep(), rep.dump(), false});
    }
    catch (const tools::design::ipc::IpcException&)
    {
    }
}

void BoardBridge::publishState()
{
    _transport.publish({_topics.value(), util::json::Json{{"state", static_cast<int>(_instance.state())}}.dump(), true});
}

} // namespace io::board

FOUNDATION_FACTORY_REGISTER(io::board::BoardBridge, "io::board::BoardBridge", io_board_BoardBridge)
