/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file PwmGhost.cpp
 */

#include "io/pwm/PwmGhost.hpp"

#include "tools/design/config/Reference.hpp"
#include "tools/design/factory/InstanceRegistry.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"
#include "tools/design/ipc/IpcException.hpp"
#include "tools/design/ipc/LinkState.hpp"
#include "tools/design/time/ITimeManager.hpp"
#include "util/chrono/Delay.hpp"

#include <stdexcept>
#include <utility>

namespace io::pwm
{

namespace
{

tools::design::ipc::IEventBus& requireEventBus(const tools::design::ApplicationServices& app)
{
    if (!app.eventBus)
        throw std::logic_error("Pwm: eventBus not wired");
    return *app.eventBus;
}

} // namespace

PwmGhost::PwmGhost(const tools::design::ApplicationServices& a, const tools::design::config::Node& n) :
    _bus(requireEventBus(a)), _transport(_bus.transport()),
    _topics(_bus.topicScheme(), tools::design::config::instancePath(n.path()), "pwm")
{
}

PwmGhost::~PwmGhost()
{
    try
    {
        stop();
    }
    catch (...)
    {
    }
}

bool PwmGhost::busOnline() const
{
    return _bus.linkState() == tools::design::ipc::LinkState::Online && _transport.isConnected();
}

void PwmGhost::start()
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
}

void PwmGhost::stop()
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
}

void PwmGhost::onStatus(const tools::design::ipc::Envelope& env)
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

void PwmGhost::onRep(const tools::design::ipc::Envelope& env)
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

io::IoError PwmGhost::sendCmd(const util::json::Json& body)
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
    (void)tools::design::time::waitFor(
        p->cv, lk, util::chrono::Delay::fromMilliseconds(500), [&]() { return p->done; });
    const bool ok = p->done && p->ok;
    lk.unlock();
    std::lock_guard ml(_mutex);
    _pending.erase(corr);
    return ok ? io::IoError::None : io::IoError::Timeout;
}

io::IoError PwmGhost::publishPatch(const util::json::Json& patch)
{
    if (!busOnline())
        return io::IoError::DeviceUnavailable;
    try
    {
        _transport.publish({_topics.set(), patch.dump(), false});
        return io::IoError::None;
    }
    catch (const tools::design::ipc::IpcException&)
    {
        return io::IoError::IoFailure;
    }
}

void PwmGhost::onValue(const tools::design::ipc::Envelope& env)
{
    try
    {
        const auto j = util::json::Json::parse(env.payload);
        std::lock_guard lk(_mutex);
        if (j.contains("state"))
            _enumState = j["state"].get<int>();
        if (j.contains("percent"))
            _percent = j["percent"].get<float>();
        if (j.contains("periodMs"))
            _periodMs = j["periodMs"].get<long long>();
    }
    catch (...)
    {
    }
}

io::IoError PwmGhost::init()
{
    return sendCmd({{"op", "init"}});
}

IPWM::State PwmGhost::state() const
{
    std::lock_guard lk(_mutex);
    return static_cast<State>(_enumState);
}

io::IoError PwmGhost::state(const State& s)
{
    const auto err = publishPatch({{"state", static_cast<int>(s)}});
    if (err == io::IoError::None)
    {
        std::lock_guard lk(_mutex);
        _enumState = static_cast<int>(s);
    }
    return err;
}

IPWM::DutyCycleCtrl PwmGhost::dutyCycleCtrl() const
{
    std::lock_guard lk(_mutex);
    return DutyCycleCtrl{_percent, util::chrono::Delay::fromMilliseconds(_periodMs)};
}

io::IoError PwmGhost::dutyCycleCtrl(const DutyCycleCtrl& v)
{
    const auto err = publishPatch({{"percent", v.percent}, {"periodMs", v.period.toMillisecondsCount()}});
    if (err == io::IoError::None)
    {
        std::lock_guard lk(_mutex);
        _percent  = v.percent;
        _periodMs = v.period.toMillisecondsCount();
    }
    return err;
}

} // namespace io::pwm

FOUNDATION_FACTORY_REGISTER(io::pwm::PwmGhost, "io::pwm::PwmGhost", io_pwm_PwmGhost)
