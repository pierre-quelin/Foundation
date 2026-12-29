/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SerportGhost.hpp
 * @brief ISerport over EventBus / ITransport (no local hardware).
 */
#pragma once

#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/ILaunchable.hpp"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/ipc/IEventBus.hpp"
#include "tools/design/ipc/ITransport.hpp"
#include "os/serport/ISerport.h"
#include "os/serport/SerportTopics.hpp"
#include "util/json/Json.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace os::serport
{

class SerportGhost : public tools::design::factory::IObject,
                     public ISerport,
                     public tools::design::factory::ILaunchable
{
public:
    SerportGhost(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);

    ~SerportGhost() override;

    SerportGhost(const SerportGhost&)            = delete;
    SerportGhost& operator=(const SerportGhost&) = delete;

    void launch() override;

    void start();
    void stop();

    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size) override;
    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size, util::chrono::Delay delay) override;
    [[nodiscard]] util::error::IoResult<SerialError> write(const char* buffer, unsigned int size) override;
    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNRead() override;
    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNWrite() override;
    [[nodiscard]] SerialError flush() override;
    [[nodiscard]] SerialError wflush() override;
    [[nodiscard]] SerialError rflush() override;
    [[nodiscard]] SerialError cancel() override;
    [[nodiscard]] SerialError setParams(BitRate bRate, DataBit nData, Parity parity, StopBit nStop) override;
    [[nodiscard]] SerialError setFlowCtrl(FlowCtrl flowCtrl) override;
    [[nodiscard]] SerialError setModemCtrl(const ModemCtrl& modem) override;
    [[nodiscard]] ModemStatus getModemStatus() const override;
    [[nodiscard]] bool isReady() const override;
    [[nodiscard]] SerialError reset() override;

private:
    struct PendingCmd
    {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        bool ok   = false;
        std::string body;
    };

    [[nodiscard]] bool busOnline() const;
    [[nodiscard]] std::string nextCorr();
    [[nodiscard]] bool waitCmd(const std::string& corr,
                               util::chrono::Delay timeout,
                               std::string* bodyOut);
    [[nodiscard]] SerialError sendCmd(const util::json::Json& body, util::chrono::Delay timeout);
    void onRx(const tools::design::ipc::Envelope& env);
    void onRep(const tools::design::ipc::Envelope& env);
    void onStatus(const tools::design::ipc::Envelope& env);

    tools::design::ipc::IEventBus& _bus;
    tools::design::ipc::ITransport& _transport;
    SerportTopics _topics;

    mutable std::mutex _mutex;
    bool _started = false;
    bool _ready   = false;
    std::deque<char> _rx;

    tools::design::ipc::SubscriptionId _rxSub     = 0;
    tools::design::ipc::SubscriptionId _repSub    = 0;
    tools::design::ipc::SubscriptionId _statusSub = 0;

    std::atomic<std::uint64_t> _corr{1};
    std::unordered_map<std::string, std::shared_ptr<PendingCmd>> _pending;
};

} // namespace os::serport
