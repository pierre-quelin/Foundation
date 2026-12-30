/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file TransportByMqtt.hpp
 * @brief ITransport over Eclipse Paho MQTT C++ (auto-reconnect + resubscribe).
 */
#pragma once

#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/ipc/ITransport.hpp"
#include "tools/design/ipc/MqttTransportOptions.hpp"
#include "tools/design/resilience/Resilience.hpp"

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace mqtt
{
class async_client;
}

namespace tools::design::ipc
{

/** @brief MQTT-backed implementation of @ref tools::design::ipc::ITransport with resilience tracking. */
class TransportByMqtt final : public tools::design::factory::IObject, public ITransport
{
public:
    /** @brief TransportByMqtt. */
    explicit TransportByMqtt(MqttTransportOptions options);
    /** @brief TransportByMqtt. */
    TransportByMqtt(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);
    ~TransportByMqtt() override;

    TransportByMqtt(const TransportByMqtt&)            = delete;
    TransportByMqtt& operator=(const TransportByMqtt&) = delete;

    /** @brief connect. */
    void connect() override;
    /** @brief disconnect. */
    void disconnect() override;
    /** @brief isConnected. */
    [[nodiscard]] bool isConnected() const override;

    /** @brief publish. */
    void publish(const Envelope& envelope) override;

    /** @brief subscribe. */
    [[nodiscard]] SubscriptionId subscribe(std::string_view filter,
                                           TransportHandler handler) override;
    /** @brief unsubscribe. */
    void unsubscribe(SubscriptionId id) override;

    /** @brief resilience. */
    [[nodiscard]] tools::design::resilience::ResilienceMonitor& resilience() noexcept
    {
        return _resilience;
    }

    /** @brief resilience. */
    [[nodiscard]] const tools::design::resilience::ResilienceMonitor& resilience() const noexcept
    {
        return _resilience;
    }

private:
    struct Subscription
    {
        std::string filter;
        TransportHandler handler;
    };

    [[nodiscard]] std::string resolvePassword() const;
    void installHandlers();
    [[nodiscard]] static bool topicMatches(std::string_view filter, std::string_view topic);
    void onMessage(const std::string& topic,
                   const std::string& payload,
                   bool retained);
    void onConnected();
    void onConnectionLost();

    MqttTransportOptions _options;
    mutable std::mutex _mutex;
    std::unique_ptr<mqtt::async_client> _client;
    bool _userConnected    = false;
    SubscriptionId _nextId = 1;
    std::unordered_map<SubscriptionId, Subscription> _subs;

    tools::design::resilience::ResilienceMonitor _resilience;

    static constexpr int Qos = 1;
};

} // namespace tools::design::ipc
