/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file BoardGhost.cpp
 */

#include "io/board/BoardGhost.hpp"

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
tools::design::ipc::IEventBus& requireEventBus(tools::design::ApplicationServices& app)
{
    if (!app.eventBus)
        throw std::logic_error("Board: eventBus not wired");
    return *app.eventBus;
}

} // namespace

BoardGhost::BoardGhost(tools::design::ApplicationServices& a, const tools::design::config::Node& n) :
    _bus(requireEventBus(a)), _transport(_bus.transport()),
    _topics(_bus.topicScheme(), tools::design::config::instancePath(n.path()), "board")
{
    _enumState = static_cast<int>(State::NotReady);
    if (n.contains("Objects"))
        for (const auto& [k, _] : n["Objects"].items())
            _items.emplace(k, tools::design::factory::createShared<tools::design::factory::IObject>(a, n, k));
}

BoardGhost::~BoardGhost()
{
    try
    {
        stop();
    }
    catch (...)
    {
    }
}

bool BoardGhost::busOnline() const
{
    return _bus.linkState() == tools::design::ipc::LinkState::Online && _transport.isConnected();
}

void BoardGhost::start()
{
    {
        std::lock_guard lk(_mutex);
        if (_started)
            return;
        _started = true;
    }
    const auto v = _transport.subscribe(_topics.value(), [this](const auto& e)
                                        { onValue(e); });
    const auto r = _transport.subscribe(_topics.rep(), [this](const auto& e)
                                        { onRep(e); });
    const auto s = _transport.subscribe(_topics.status(), [this](const auto& e)
                                        { onStatus(e); });
    {
        std::lock_guard lk(_mutex);
        _valueSub  = v;
        _repSub    = r;
        _statusSub = s;
    }
    for (const auto& [_, it] : _items)
        if (auto* l = dynamic_cast<tools::design::factory::ILaunchable*>(it.get()))
            l->launch();
}

void BoardGhost::stop()
{
    tools::design::ipc::SubscriptionId v = 0, r = 0, s = 0;
    {
        std::lock_guard lk(_mutex);
        if (!_started)
            return;
        v         = _valueSub;
        r         = _repSub;
        s         = _statusSub;
        _valueSub = _repSub = _statusSub = 0;
        _started                         = false;
        _ready                           = false;
    }
    if (v)
        _transport.unsubscribe(v);
    if (r)
        _transport.unsubscribe(r);
    if (s)
        _transport.unsubscribe(s);
    for (const auto& [_, it] : _items)
    {
        it.get();
    }
}

void BoardGhost::onStatus(const tools::design::ipc::Envelope& env)
{
    try
    {
        const bool rdy = util::json::Json::parse(env.payload).value("ready", false);
        std::lock_guard lk(_mutex);
        _ready = rdy;
    }
    catch (...)
    {
    }
}

void BoardGhost::onRep(const tools::design::ipc::Envelope& env)
{
    try
    {
        const auto j    = util::json::Json::parse(env.payload);
        const auto corr = j.value("corr", "");
        std::shared_ptr<PendingCmd> p;
        {
            std::lock_guard lk(_mutex);
            if (auto it = _pending.find(corr); it != _pending.end())
                p = it->second;
        }
        if (!p)
            return;
        {
            std::lock_guard lk(p->m);
            p->ok   = j.value("ok", false);
            p->done = true;
        }
        p->cv.notify_all();
    }
    catch (...)
    {
    }
}

io::IoError BoardGhost::sendCmd(const util::json::Json& body)
{
    if (!busOnline())
        return io::IoError::DeviceUnavailable;
    const auto corr = std::to_string(_corr.fetch_add(1));
    auto msg        = body;
    msg["corr"]     = corr;
    auto p          = std::make_shared<PendingCmd>();
    {
        std::lock_guard lk(_mutex);
        _pending[corr] = p;
    }
    try
    {
        _transport.publish({_topics.cmd(), msg.dump(), false});
    }
    catch (const tools::design::ipc::IpcException&)
    {
        std::lock_guard lk(_mutex);
        _pending.erase(corr);
        return io::IoError::IoFailure;
    }
    std::unique_lock lk(p->m);
    const auto dl = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    while (!p->done && p->cv.wait_until(lk, dl) != std::cv_status::timeout)
    {
    }
    const bool ok = p->done && p->ok;
    lk.unlock();
    std::lock_guard ml(_mutex);
    _pending.erase(corr);
    return ok ? io::IoError::None : io::IoError::Timeout;
}

void BoardGhost::onValue(const tools::design::ipc::Envelope& env)
{
    int st = static_cast<int>(State::NotReady);
    try
    {
        st = util::json::Json::parse(env.payload).value("state", st);
    }
    catch (...)
    {
        return;
    }
    bool ch = false;
    {
        std::lock_guard lk(_mutex);
        ch         = (_enumState != st);
        _enumState = st;
    }
    if (ch)
        stateChanged(static_cast<State>(st));
}

io::IoError BoardGhost::init()
{
    return sendCmd({{"op", "init"}});
}

IBoard::State BoardGhost::state()
{
    std::lock_guard lk(_mutex);
    return static_cast<State>(_enumState);
}

std::shared_ptr<tools::design::factory::IObject> BoardGhost::findItem(const std::string& name) const
{
    const auto it = _items.find(name);
    return it != _items.end() ? it->second : nullptr;
}

} // namespace io::board

FOUNDATION_FACTORY_REGISTER(io::board::BoardGhost, "io::board::BoardGhost", io_board_BoardGhost)
