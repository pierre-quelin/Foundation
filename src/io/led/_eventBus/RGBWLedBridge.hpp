/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file RGBWLedBridge.hpp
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

#include <memory>
#include <mutex>

namespace io::led
{

/** @brief Exposes a local @ref io::led::IRGBWLed instance over the EventBus. */
class RGBWLedBridge : public tools::design::factory::IObject,
                      public tools::design::factory::ILaunchable
{
public:
    /** @brief RGBWLedBridge. */
    RGBWLedBridge(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);
    /** @brief RGBWLedBridge. */
    RGBWLedBridge(const tools::design::ApplicationServices& app,
                  const tools::design::config::Node& node,
                  std::shared_ptr<IRGBWLed> instance);
    ~RGBWLedBridge() override;
    RGBWLedBridge(const RGBWLedBridge&)            = delete;
    RGBWLedBridge& operator=(const RGBWLedBridge&) = delete;
    void launch() override { start(); }
    /** @brief start. */
    void start();
    /** @brief stop. */
    void stop();

private:
    void onSet(const tools::design::ipc::Envelope& env);
    void onCmd(const tools::design::ipc::Envelope& env);
    void publishState();
    void publishStatus(bool ready);
    tools::design::ipc::IEventBus& _bus;
    tools::design::ipc::ITransport& _transport;
    LedTopics _topics;
    std::shared_ptr<IRGBWLed> _ownedInstance;
    IRGBWLed& _instance;
    mutable std::mutex _mutex;
    bool _started                              = false;
    tools::design::ipc::SubscriptionId _setSub = 0;
    tools::design::ipc::SubscriptionId _cmdSub = 0;
};

} // namespace io::led
