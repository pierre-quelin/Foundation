/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Env.cpp
 * @brief Portable environment variable lookup implementation.
 */

#include "os/env/Env.hpp"

#if defined(_WIN32)
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    ifndef NOMINMAX
#        define NOMINMAX
#    endif
#    include <windows.h>
#else
#    include <cstdlib>
#endif

namespace os::env
{

std::optional<std::string> get(std::string_view name)
{
    if (name.empty() || name.find('\0') != std::string_view::npos)
    {
        return std::nullopt;
    }

    const std::string key(name);
#if defined(_WIN32)
    SetLastError(ERROR_SUCCESS);
    const DWORD required = GetEnvironmentVariableA(key.c_str(), nullptr, 0);
    if (required == 0)
    {
        return GetLastError() == ERROR_ENVVAR_NOT_FOUND
                   ? std::nullopt
                   : std::optional<std::string>{std::string{}};
    }
    if (required == 1)
    {
        return std::string{};
    }

    std::string value(required, '\0');
    SetLastError(ERROR_SUCCESS);
    const DWORD written = GetEnvironmentVariableA(key.c_str(), value.data(), required);
    if (written == 0)
    {
        return GetLastError() == ERROR_ENVVAR_NOT_FOUND
                   ? std::nullopt
                   : std::optional<std::string>{std::string{}};
    }
    value.resize(written);
    return value;
#else
    const char* value = std::getenv(key.c_str());
    if (value == nullptr)
    {
        return std::nullopt;
    }
    return std::string(value);
#endif
}

} // namespace os::env