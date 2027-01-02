/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file LedBridge.cpp
 */

#include "io/led/LedBridge.hpp"

#include "tools/design/config/Reference.hpp"
#include "tools/design/factory/InstanceRegistry.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"
#include "tools/design/ipc/IpcException.hpp"
#include "tools/design/ipc/LinkState.hpp"

#include <stdexcept>
#include <utility>

namespace io::led
{

namespace
{
tools::design::ipc::IEventBus& requireEventBus(const tools::design::ApplicationServices& app)
{
    if (!app.eventBus)
        throw std::logic_error("Led: eventBus not wired");
    return *app.eventBus;
}

std::shared_ptr<ILed> requireBridgedInstance(const tools::design::ApplicationServices& app,
                              const tools::design::config::Node& node)
{
    if (!app.instances)
        throw std::logic_error("LedBridge: InstanceRegistry not configured");
    const auto key = tools::design::config::instancePath(node.path());
    if (auto p = app.instances->find<ILed>(key))
        return p;
    throw std::logic_error("LedBridge: no local ILed at '" + key + "'");
}

} // namespace

LedBridge::LedBridge(const tools::design::ApplicationServices& a, const tools::design::config::Node& n) :
    LedBridge(a, n, requireBridgedInstance(a, n)) {}

LedBridge::LedBridge(const tools::design::ApplicationServices& a,
                     const tools::design::config::Node& n,
                     std::shared_ptr<ILed> inst) :
    _bus(requireEventBus(a)), _transport(_bus.transport()),
    _topics(_bus.topicScheme(), tools::design::config::instancePath(n.path()), "led"),
    _ownedInstance(std::move(inst)), _instance(*_ownedInstance) {}

LedBridge::~LedBridge()
{
    try
    {
        stop();
    }
    catch (...)
    {
    }
}

void LedBridge::publishStatus(bool ready)
{
    tools::design::ipc::Envelope env{_topics.status(), util::json::Json{{"ready", ready}}.dump(), true};
    _transport.publish(env);
}

void LedBridge::start()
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

void LedBridge::stop()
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

void LedBridge::onCmd(const tools::design::ipc::Envelope& env)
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

void LedBridge::publishState()
{
    const auto b = _instance.blinkCtrl();
    util::json::Json j{{"state", static_cast<int>(_instance.state())},
                       {"percent", b.percent},
                       {"periodMs", b.period.toMillisecondsCount()}};
    _transport.publish({_topics.value(), j.dump(), true});
}

void LedBridge::onSet(const tools::design::ipc::Envelope& env)
{
    try
    {
        const auto j = util::json::Json::parse(env.payload);
        if (j.contains("percent") || j.contains("periodMs"))
        {
            auto b = _instance.blinkCtrl();
            if (j.contains("percent"))
                b.percent = j["percent"].get<float>();
            if (j.contains("periodMs"))
                b.period = util::chrono::Delay::fromMilliseconds(j["periodMs"].get<long long>());
            (void)_instance.blinkCtrl(b);
        }
        if (j.contains("state"))
            (void)_instance.state(static_cast<ILed::State>(j["state"].get<int>()));
        publishState();
    }
    catch (...)
    {
    }
}

} // namespace io::led

FOUNDATION_FACTORY_REGISTER(io::led::LedBridge, "io::led::LedBridge", io_led_LedBridge)
