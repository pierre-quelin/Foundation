/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SchedulerService.hpp
 * @brief Shared / exclusive EventScheduler pool.
 */
#pragma once

#include "tools/design/config/Node.hpp"
#include "tools/design/scheduler/EventScheduler.hpp"
#include "os/thread/CpuAffinity.hpp"
#include "os/thread/ThreadPolicy.hpp"

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace tools::design
{
struct ApplicationServices;
}

namespace tools::design::scheduler
{

/** @brief SchedulerShare. */
enum class SchedulerShare
{
    Shared,
    Exclusive
};

/**
 * @brief Owns a pool of shared @c EventScheduler and creates exclusive ones on demand.
 *
 * Threads remain an implementation detail of @c EventScheduler.
 */
class SchedulerService
{
public:
    /** @brief SchedulerService. */
    explicit SchedulerService(const ApplicationServices& app, config::Node poolConfig = {});
    ~SchedulerService();

    SchedulerService(const SchedulerService&)            = delete;
    SchedulerService& operator=(const SchedulerService&) = delete;

    /** @brief acquireShared. */
    [[nodiscard]] std::shared_ptr<EventScheduler> acquireShared(
        os::thread::ThreadPriority priority = os::thread::ThreadPriority::Normal);

    /** @brief acquireExclusive. */
    [[nodiscard]] std::shared_ptr<EventScheduler> acquireExclusive(
        std::string name,
        os::thread::ThreadPriority priority = os::thread::ThreadPriority::Normal,
        os::thread::SchedulingPolicy policy    = os::thread::SchedulingPolicy::Other,
        const os::thread::CpuAffinity& affinity = os::thread::CpuAffinity::any(),
        std::size_t maxPending                     = 256);

    /** @brief sharedCount. */
    [[nodiscard]] std::size_t sharedCount() const noexcept { return _shared.size(); }

    /** @brief Number of exclusive schedulers still held by components (weak refs). */
    [[nodiscard]] std::size_t exclusiveAliveCount() const;

private:
    void ensurePool();
    void pruneExclusiveLocked();

    const ApplicationServices& _app;
    config::Node _poolConfig;
    std::size_t _sharedCount{1};
    std::size_t _maxPending{256};
    std::string _namePrefix{"EvtShared"};
    os::thread::CpuAffinity _poolAffinity{os::thread::CpuAffinity::any()};
    mutable std::mutex _mutex;
    std::vector<std::shared_ptr<EventScheduler>> _shared;
    std::vector<std::weak_ptr<EventScheduler>> _exclusive;
    std::atomic<std::size_t> _rr{0};
    bool _started{false};
};

} // namespace tools::design::scheduler
