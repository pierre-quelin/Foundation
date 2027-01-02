/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file AdcGhost.cpp
 */

#include "io/adc/AdcGhost.hpp"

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

namespace io::adc
{

namespace
{
tools::design::ipc::IEventBus& requireEventBus(const tools::design::ApplicationServices& app)
{
    if (!app.eventBus)
        throw std::logic_error("Adc: eventBus not wired");
    return *app.eventBus;
}

} // namespace

AdcGhost::AdcGhost(const tools::design::ApplicationServices& a, const tools::design::config::Node& n) :
    _bus(requireEventBus(a)), _transport(_bus.transport()),
    _topics(_bus.topicScheme(), tools::design::config::instancePath(n.path()), "adc")
{
}

AdcGhost::~AdcGhost()
{
    try
    {
        stop();
    }
    catch (...)
    {
    }
}

bool AdcGhost::busOnline() const
{
    return _bus.linkState() == tools::design::ipc::LinkState::Online && _transport.isConnected();
}

void AdcGhost::start()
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

void AdcGhost::stop()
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

void AdcGhost::onStatus(const tools::design::ipc::Envelope& env)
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

void AdcGhost::onRep(const tools::design::ipc::Envelope& env)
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

io::IoError AdcGhost::sendCmd(const util::json::Json& body)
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

void AdcGhost::onValue(const tools::design::ipc::Envelope& env)
{
    double v = 0.0;
    try
    {
        v = util::json::Json::parse(env.payload).value("v", 0.0);
    }
    catch (...)
    {
        return;
    }
    {
        std::lock_guard lk(_mutex);
        _num      = v;
        _hasValue = true;
    }
    valueChanged(v);
}

io::IoError AdcGhost::init()
{
    return sendCmd({{"op", "init"}});
}

util::error::Result<double, io::IoError> AdcGhost::get() const
{
    if (!busOnline())
        return {0.0, io::IoError::DeviceUnavailable};
    std::lock_guard lk(_mutex);
    return _hasValue ? util::error::Result<double, io::IoError>{_num, io::IoError::None}
                     : util::error::Result<double, io::IoError>{0.0, io::IoError::NotInitialized};
}

} // namespace io::adc

FOUNDATION_FACTORY_REGISTER(io::adc::AdcGhost, "io::adc::AdcGhost", io_adc_AdcGhost)
