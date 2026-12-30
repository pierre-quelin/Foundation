/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file AdcBridge.hpp
 */

#pragma once

#include "io/adc/AdcTopics.hpp"
#include "io/adc/IADC.h"
#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/ILaunchable.hpp"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/ipc/IEventBus.hpp"
#include "tools/design/ipc/ITransport.hpp"
#include "tools/design/signal/Signal.hpp"

#include <memory>
#include <mutex>

namespace io::adc
{

/** @brief Publishes local @ref io::adc::IADC readings and handles commands over the EventBus. */
class AdcBridge : public tools::design::factory::IObject,
                  public tools::design::factory::ILaunchable
{
public:
    /** @brief AdcBridge. */
    AdcBridge(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);
    /** @brief AdcBridge. */
    AdcBridge(const tools::design::ApplicationServices& app,
              const tools::design::config::Node& node,
              std::shared_ptr<IADC> instance);
    ~AdcBridge() override;
    AdcBridge(const AdcBridge&)            = delete;
    AdcBridge& operator=(const AdcBridge&) = delete;
    void launch() override { start(); }
    /** @brief start. */
    void start();
    /** @brief stop. */
    void stop();

private:
    void onCmd(const tools::design::ipc::Envelope& env);
    void publishState();
    void publishStatus(bool ready);
    tools::design::ipc::IEventBus& _bus;
    tools::design::ipc::ITransport& _transport;
    AdcTopics _topics;
    std::shared_ptr<IADC> _ownedInstance;
    IADC& _instance;
    mutable std::mutex _mutex;
    bool _started                              = false;
    tools::design::ipc::SubscriptionId _cmdSub = 0;
    tools::design::signal::ScopedConnection _sigConn;
};

} // namespace io::adc
