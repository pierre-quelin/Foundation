/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Env.hpp
 * @brief Portable environment variable lookup helpers.
 */
#pragma once

#include <optional>
#include <string>
#include <string_view>

/** @brief Portable environment variable lookup helpers. */
namespace os::env
{

/**
 * @brief Read an environment variable safely.
 *
 * Uses @c GetEnvironmentVariableA on Windows and @c std::getenv elsewhere, returning an
 * owned string so callers never hold dangling pointers to environment buffers.
 *
 * @param name Environment variable name (must be non-empty and NUL-free).
 * @return Owned value when defined (including empty string), @c std::nullopt otherwise.
 */
[[nodiscard]] std::optional<std::string> get(std::string_view name);

} // namespace os::env
