/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SemB.hpp
 * @brief Binary semaphore.
 */
#pragma once

#include "os/sync/SemC.hpp"

/** @brief Mutexes, binary semaphores, and counting semaphores. */
namespace os::sync
{

/** @brief Binary semaphore supporting blocking, non-blocking, and timed acquire. */
class SemB
{
public:
    /** @brief SemB. */
    explicit SemB(bool initiallyAvailable = false) : _sem(initiallyAvailable ? 1 : 0, 1)
    {
    }

    /** @brief acquire. */
    void acquire() { _sem.acquire(); }

    /** @brief try_acquire. */
    [[nodiscard]] bool try_acquire() { return _sem.try_acquire(); }

    /** @brief acquire_for. */
    [[nodiscard]] bool acquire_for(util::chrono::Delay timeout) { return _sem.acquire_for(timeout); }

    /** @brief release. */
    void release() { _sem.release(); }

private:
    SemC _sem;
};

} // namespace os::sync
