/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file CpuAffinity.hpp
 * @brief Object API for CPU core selection (no bitmasks in public surface).
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

/** @brief Thread wrappers, scheduling policies, and CPU affinity helpers. */
namespace os::thread
{

/**
 * @brief Selected logical CPU cores for a thread, or @c any (OS decides).
 */
class CpuAffinity
{
public:
    /** @brief any. */
    [[nodiscard]] static CpuAffinity any();
    /** @brief cores. */
    [[nodiscard]] static CpuAffinity cores(std::initializer_list<unsigned int> ids);
    /** @brief cores. */
    [[nodiscard]] static CpuAffinity cores(std::vector<unsigned int> ids);
    /** @brief range. */
    [[nodiscard]] static CpuAffinity range(unsigned int first, unsigned int lastInclusive);

    /** @brief isAny. */
    [[nodiscard]] bool isAny() const noexcept { return _any; }

    /** @brief contains. */
    [[nodiscard]] bool contains(unsigned int id) const;

    /**
     * @brief Bit i set ⇒ core i allowed (for OS backends). Empty / any ⇒ 0.
     * @note Clamped to the first 64 logical cores.
     */
    [[nodiscard]] std::uint64_t toBitMask() const;

    /** @brief coreIds. */
    [[nodiscard]] const std::vector<unsigned int>& coreIds() const noexcept { return _cores; }

private:
    CpuAffinity() = default;

    bool _any{true};
    std::vector<unsigned int> _cores;
};

} // namespace os::thread
