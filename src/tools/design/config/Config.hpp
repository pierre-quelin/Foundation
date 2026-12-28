/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Config.hpp
 * @brief Configuration center factories.
 */
#pragma once

#include "tools/design/config/IConfigCenter.hpp"
#include "tools/design/config/Node.hpp"
#include "tools/design/config/SchemaValidator.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_set>

namespace tools::design::config
{

[[nodiscard]] ConfigCenterPtr createLocal(const std::filesystem::path& path);
[[nodiscard]] ConfigCenterPtr createLocal(
    const std::filesystem::path& path,
    const util::json::Json& schema,
    const std::unordered_set<std::string>& allowedInstanceOf = {});

[[nodiscard]] ConfigCenterPtr createLocalFromString(std::string_view json);
[[nodiscard]] ConfigCenterPtr createLocalFromString(
    std::string_view json,
    const util::json::Json& schema,
    const std::unordered_set<std::string>& allowedInstanceOf = {});

/** @brief Alias for createLocal. */
[[nodiscard]] inline ConfigCenterPtr load(const std::filesystem::path& path)
{
    return createLocal(path);
}

/** @brief Alias for createLocal with explicit schema / allowed component types. */
[[nodiscard]] inline ConfigCenterPtr load(
    const std::filesystem::path& path,
    const util::json::Json& schema,
    const std::unordered_set<std::string>& allowedInstanceOf = {})
{
    return createLocal(path, schema, allowedInstanceOf);
}

/** @brief Alias for createLocalFromString. */
[[nodiscard]] inline ConfigCenterPtr parse(std::string_view json)
{
    return createLocalFromString(json);
}

/** @brief Alias for createLocalFromString with explicit schema / allowed component types. */
[[nodiscard]] inline ConfigCenterPtr parse(
    std::string_view json,
    const util::json::Json& schema,
    const std::unordered_set<std::string>& allowedInstanceOf = {})
{
    return createLocalFromString(json, schema, allowedInstanceOf);
}

} // namespace tools::design::config
