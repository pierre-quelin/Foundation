/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file PwmBridge.cpp
 */

#include "io/pwm/PwmBridge.hpp"

#include "tools/design/config/Reference.hpp"
#include "tools/design/factory/InstanceRegistry.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"
#include "tools/design/ipc/IpcException.hpp"
#include "tools/design/ipc/LinkState.hpp"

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

std::shared_ptr<IPWM> requireBridgedInstance(const tools::design::ApplicationServices& app,
                              const tools::design::config::Node& node)
{
    if (!app.instances)
        throw std::logic_error("PwmBridge: InstanceRegistry not configured");
    const auto key = tools::design::config::instancePath(node.path());
    if (auto p = app.instances->find<IPWM>(key))
        return p;
    throw std::logic_error("PwmBridge: no local IPWM at '" + key + "'");
}

} // namespace

PwmBridge::PwmBridge(const tools::design::ApplicationServices& a, const tools::design::config::Node& n) :
    PwmBridge(a, n, requireBridgedInstance(a, n)) {}

PwmBridge::PwmBridge(const tools::design::ApplicationServices& a,
                     const tools::design::config::Node& n,
                     std::shared_ptr<IPWM> inst) :
    _bus(requireEventBus(a)), _transport(_bus.transport()),
    _topics(_bus.topicScheme(), tools::design::config::instancePath(n.path()), "pwm"),
    _ownedInstance(std::move(inst)), _instance(*_ownedInstance) {}

PwmBridge::~PwmBridge()
{
    try
    {
        stop();
    }
    catch (...)
    {
    }
}

void PwmBridge::publishStatus(bool ready)
{
    tools::design::ipc::Envelope env{_topics.status(), util::json::Json{{"ready", ready}}.dump(), true};
    _transport.publish(env);
}

void PwmBridge::start()
{
    {
        std::lock_guard lk(_mutex);
        if (_started)
            return;
        _started = true;
    }
    _setSub = _transport.subscribe(_topics.set(), [this](const auto& e)
                                   { onSet(e); });
    _cmdSub = _transport.subscribe(_topics.cmd(), [this](const auto& e)
                                   { onCmd(e); });

    publishState();
    publishStatus(true);
}

void PwmBridge::stop()
{
    {
        std::lock_guard lk(_mutex);
        if (!_started)
            return;
        _started = false;
    }
    if (_setSub)
    {
        _transport.unsubscribe(_setSub);
        _setSub = 0;
    }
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

void PwmBridge::onCmd(const tools::design::ipc::Envelope& env)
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

void PwmBridge::publishState()
{
    const auto d = _instance.dutyCycleCtrl();
    util::json::Json j{{"state", static_cast<int>(_instance.state())},
                       {"percent", d.percent},
                       {"periodMs", d.period.toMillisecondsCount()}};
    _transport.publish({_topics.value(), j.dump(), true});
}

void PwmBridge::onSet(const tools::design::ipc::Envelope& env)
{
    try
    {
        const auto j = util::json::Json::parse(env.payload);
        if (j.contains("percent") || j.contains("periodMs"))
        {
            auto d = _instance.dutyCycleCtrl();
            if (j.contains("percent"))
                d.percent = j["percent"].get<float>();
            if (j.contains("periodMs"))
                d.period = util::chrono::Delay::fromMilliseconds(j["periodMs"].get<long long>());
            (void)_instance.dutyCycleCtrl(d);
        }
        if (j.contains("state"))
            (void)_instance.state(static_cast<IPWM::State>(j["state"].get<int>()));
        publishState();
    }
    catch (...)
    {
    }
}

} // namespace io::pwm

FOUNDATION_FACTORY_REGISTER(io::pwm::PwmBridge, "io::pwm::PwmBridge", io_pwm_PwmBridge)
