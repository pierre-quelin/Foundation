/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file RGBWLedBridge.cpp
 */

#include "io/led/RGBWLedBridge.hpp"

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
        throw std::logic_error("RGBWLed: eventBus not wired");
    return *app.eventBus;
}

std::shared_ptr<IRGBWLed> requireBridgedInstance(const tools::design::ApplicationServices& app,
                                  const tools::design::config::Node& node)
{
    if (!app.instances)
        throw std::logic_error("RGBWLedBridge: InstanceRegistry not configured");
    const auto key = tools::design::config::instancePath(node.path());
    if (auto p = app.instances->find<IRGBWLed>(key))
        return p;
    throw std::logic_error("RGBWLedBridge: no local IRGBWLed at '" + key + "'");
}

} // namespace

RGBWLedBridge::RGBWLedBridge(const tools::design::ApplicationServices& a, const tools::design::config::Node& n) :
    RGBWLedBridge(a, n, requireBridgedInstance(a, n)) {}

RGBWLedBridge::RGBWLedBridge(const tools::design::ApplicationServices& a,
                             const tools::design::config::Node& n,
                             std::shared_ptr<IRGBWLed> inst) :
    _bus(requireEventBus(a)), _transport(_bus.transport()),
    _topics(_bus.topicScheme(), tools::design::config::instancePath(n.path()), "rgbwled"),
    _ownedInstance(std::move(inst)), _instance(*_ownedInstance) {}

RGBWLedBridge::~RGBWLedBridge()
{
    try
    {
        stop();
    }
    catch (...)
    {
    }
}

void RGBWLedBridge::publishStatus(bool ready)
{
    tools::design::ipc::Envelope env{_topics.status(), util::json::Json{{"ready", ready}}.dump(), true};
    _transport.publish(env);
}

void RGBWLedBridge::start()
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

void RGBWLedBridge::stop()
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

void RGBWLedBridge::onCmd(const tools::design::ipc::Envelope& env)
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

void RGBWLedBridge::publishState()
{
    const auto b = _instance.blinkCtrl();
    auto cols    = util::json::Json::object();
    for (const auto& [cid, pct] : _instance.brightness())
        cols[std::to_string(static_cast<int>(cid))] = pct;
    util::json::Json j{{"state", static_cast<int>(_instance.state())},
                       {"percent", b.percent},
                       {"periodMs", b.period.toMillisecondsCount()},
                       {"colors", std::move(cols)}};
    _transport.publish({_topics.value(), j.dump(), true});
}

void RGBWLedBridge::onSet(const tools::design::ipc::Envelope& env)
{
    try
    {
        const auto j = util::json::Json::parse(env.payload);
        if (j.contains("colors") && j["colors"].is_object())
        {
            IRGBWLed::Color patch;
            for (const auto& [k, v] : j["colors"].items())
                patch[static_cast<IRGBWLed::ColorId>(std::stoi(k))] = v.get<float>();
            (void)_instance.brightness(patch);
        }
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

FOUNDATION_FACTORY_REGISTER(io::led::RGBWLedBridge, "io::led::RGBWLedBridge", io_led_RGBWLedBridge)
