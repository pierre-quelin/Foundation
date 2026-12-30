/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file BoardTopics.hpp
 */

#pragma once

#include "tools/design/ipc/TopicScheme.hpp"

#include <string>
#include <string_view>

namespace io::board
{

/** @brief EventBus topic names for an @ref io::board::IBoard endpoint. */
class BoardTopics
{
public:
    /** @brief BoardTopics. */
    BoardTopics(tools::design::ipc::TopicScheme t, std::string obj, std::string dom = "board") :
        _t(std::move(t)), _o(std::move(obj)), _d(std::move(dom)) {}
    /** @brief objectName. */
    [[nodiscard]] const std::string& objectName() const noexcept { return _o; }
    /** @brief value. */
    [[nodiscard]] std::string value() const { return ch("value"); }
    /** @brief cmd. */
    [[nodiscard]] std::string cmd() const { return ch("cmd"); }
    /** @brief rep. */
    [[nodiscard]] std::string rep() const { return ch("rep"); }
    /** @brief status. */
    [[nodiscard]] std::string status() const { return ch("status"); }

private:
    [[nodiscard]] std::string ch(std::string_view n) const { return _t.appTopic({_d, _o, n}); }
    tools::design::ipc::TopicScheme _t;
    std::string _o, _d;
};

} // namespace io::board
