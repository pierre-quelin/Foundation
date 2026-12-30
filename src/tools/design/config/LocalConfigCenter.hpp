/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file LocalConfigCenter.hpp
 * @brief In-memory JSON configuration (Phase 1 implementation).
 */
#pragma once

#include "tools/design/config/IConfigCenter.hpp"
#include "tools/design/config/Node.hpp"
#include "os/sync/SemM.hpp"
#include "util/json/Json.hpp"

namespace tools::design::config
{

/** @brief In-memory @ref tools::design::config::IConfigCenter backed by a JSON document. */
class LocalConfigCenter final : public IConfigCenter
{
public:
    /** @brief LocalConfigCenter. */
    explicit LocalConfigCenter(util::json::Json root);

    /** @brief root. */
    [[nodiscard]] Node root() override;
    /** @brief root. */
    [[nodiscard]] Node root() const override;

    [[nodiscard]] std::string toJsonString() const override;
    void save(const std::filesystem::path& path) const override;

private:
    mutable os::sync::SemM _mutex;
    util::json::Json _root;
};

} // namespace tools::design::config
