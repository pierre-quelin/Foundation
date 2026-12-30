/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file OutTopics.hpp
 * @brief Domain topics for remote Out over ITransport.
 */
#pragma once

#include "tools/design/ipc/TopicScheme.hpp"

#include <string>
#include <string_view>

namespace io::out
{

/** @brief EventBus topic names for an @ref io::out::IOut endpoint. */
class OutTopics
{
public:
    /** @brief OutTopics. */
    OutTopics(tools::design::ipc::TopicScheme topics, std::string objectName) :
        _topics(std::move(topics)), _object(std::move(objectName))
    {
    }

    /** @brief objectName. */
    [[nodiscard]] const std::string& objectName() const noexcept { return _object; }

    /** @brief set. */
    [[nodiscard]] std::string set() const { return channel("set"); }
    /** @brief value. */
    [[nodiscard]] std::string value() const { return channel("value"); }
    /** @brief cmd. */
    [[nodiscard]] std::string cmd() const { return channel("cmd"); }
    /** @brief rep. */
    [[nodiscard]] std::string rep() const { return channel("rep"); }
    /** @brief status. */
    [[nodiscard]] std::string status() const { return channel("status"); }

private:
    [[nodiscard]] std::string channel(std::string_view name) const
    {
        return _topics.appTopic({"out", _object, name});
    }

    tools::design::ipc::TopicScheme _topics;
    std::string _object;
};

} // namespace io::out
