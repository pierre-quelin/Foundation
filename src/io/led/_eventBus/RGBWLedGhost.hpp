/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file RGBWLedGhost.hpp
 */

#pragma once

#include "io/led/IRGBWLed.h"
#include "io/led/LedTopics.hpp"
#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/ILaunchable.hpp"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/ipc/IEventBus.hpp"
#include "tools/design/ipc/ITransport.hpp"
#include "util/json/Json.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace io::led
{

/** @brief Remote proxy implementing @ref io::led::IRGBWLed over the EventBus. */
class RGBWLedGhost : public tools::design::factory::IObject,
                     public IRGBWLed,
                     public tools::design::factory::ILaunchable
{
public:
    /** @brief RGBWLedGhost. */
    RGBWLedGhost(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);
    ~RGBWLedGhost() override;
    RGBWLedGhost(const RGBWLedGhost&)            = delete;
    RGBWLedGhost& operator=(const RGBWLedGhost&) = delete;
    void launch() override { start(); }
    /** @brief start. */
    void start();
    /** @brief stop. */
    void stop();
    [[nodiscard]] io::IoError init() override;
    [[nodiscard]] State state() const override;
    [[nodiscard]] io::IoError state(const State& s) override;
    [[nodiscard]] BlinkCtrl blinkCtrl() const override;
    [[nodiscard]] io::IoError blinkCtrl(const BlinkCtrl& b) override;
    [[nodiscard]] Color brightness() const override;
    [[nodiscard]] io::IoError brightness(const Color& c) override;

private:
    struct PendingCmd
    {
        std::mutex m;
        std::condition_variable cv;
        bool done = false;
        bool ok   = false;
    };
    [[nodiscard]] bool busOnline() const;
    [[nodiscard]] io::IoError sendCmd(const util::json::Json& body);
    [[nodiscard]] io::IoError publishPatch(const util::json::Json& patch);
    void onValue(const tools::design::ipc::Envelope& env);
    void onRep(const tools::design::ipc::Envelope& env);
    void onStatus(const tools::design::ipc::Envelope& env);
    tools::design::ipc::IEventBus& _bus;
    tools::design::ipc::ITransport& _transport;
    LedTopics _topics;
    mutable std::mutex _mutex;
    bool _started       = false;
    bool _ready         = false;
    int _enumState      = 0;
    float _percent      = 0.0F;
    long long _periodMs = 10;
    std::unordered_map<int, float> _colors;
    tools::design::ipc::SubscriptionId _valueSub  = 0;
    tools::design::ipc::SubscriptionId _repSub    = 0;
    tools::design::ipc::SubscriptionId _statusSub = 0;
    std::atomic<std::uint64_t> _corr{1};
    std::unordered_map<std::string, std::shared_ptr<PendingCmd>> _pending;
};

} // namespace io::led
