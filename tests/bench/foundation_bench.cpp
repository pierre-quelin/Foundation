/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/config/Config.hpp"
#include "tools/design/config/Reference.hpp"
#include "tools/design/ipc/TopicScheme.hpp"
#include "tools/design/ipc/TransportLoopback.hpp"
#include "tools/design/scheduler/EventScheduler.hpp"
#include "tools/design/statemachine/SmdParser.hpp"
#include "util/logger/Logger.hpp"
#include "util/logger/LoggerSinks.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

namespace
{

using Clock = std::chrono::steady_clock;

template <typename Fn>
void runBench(const char* name, std::size_t iterations, Fn&& fn)
{
    const auto t0 = Clock::now();
    fn();
    const auto t1 = Clock::now();
    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    const double nsPerOp =
        iterations > 0 ? static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()) /
                             static_cast<double>(iterations)
                       : 0.0;

    std::cout << "| `" << name << "` | " << iterations << " | " << us << " | "
              << std::fixed << std::setprecision(1) << nsPerOp << " |\n";
}

void benchConfigAndReference()
{
    constexpr const char* json = R"({
      "Board": {
        "Objects": {
          "Led": { "Channel": "LED0", "Brightness": 128 }
        },
        "Primary": "Led",
        "Alias": "Board.Primary"
      }
    })";
    const auto center = tools::design::config::createLocalFromString(json);
    const auto root   = center->root();
    const auto board  = root["Board"];

    volatile std::size_t acc = 0;
    for (std::size_t i = 0; i < 500; ++i)
    {
        const auto n = tools::design::config::follow(root, board, "Primary");
        acc += static_cast<std::size_t>(n["Brightness"].value<int>());
    }
    (void)acc;
}

void benchEventScheduler()
{
    tools::design::scheduler::EventScheduler evt(4096, "BenchEvt");
    evt.start();
    std::atomic<std::size_t> count{0};
    for (std::size_t i = 0; i < 2000; ++i)
    {
        evt.schedule([&count]() { count.fetch_add(1, std::memory_order_relaxed); });
    }
    (void)evt.synchronise();
    evt.quit();
    evt.join();
}

void benchTransportLoopback()
{
    tools::design::ipc::TransportLoopback transport;
    transport.connect();

    std::atomic<std::size_t> rx{0};
    (void)transport.subscribe("app/bench/#", [&rx](const tools::design::ipc::Envelope&)
    {
        rx.fetch_add(1, std::memory_order_relaxed);
    });

    for (std::size_t i = 0; i < 1000; ++i)
    {
        tools::design::ipc::Envelope env;
        env.topic = "app/bench/tick";
        env.payload = "payload";
        env.retained = false; // (à adapter selon le nom exact des champs de Envelope)
        transport.publish(env);
    }
    transport.disconnect();
}

void benchLogger()
{
    std::ostringstream oss;
    auto logs = std::make_shared<util::logger::LogService>(
        util::logger::InitParams{util::logger::sinks::ostream(oss)});
    util::logger::Logger logger{logs, "Bench"};
    logger.setLogLevel(util::logger::LogService::LogLevel::INFO);
    for (std::size_t i = 0; i < 1000; ++i)
    {
        logger.log(util::logger::LogService::LogLevel::INFO, "iter {}", i);
    }
}

void benchSmdParser()
{
    const std::string smdPath = std::string(FOUNDATION_SOURCE_DIR) + "/tests/tools/design/statemachine/GuardRuntime.smd";
    for (std::size_t i = 0; i < 20; ++i)
    {
        (void)tools::design::statemachine::smd::SmdParser::loadFile(smdPath);
    }
}

} // namespace

int main()
{
    std::cout << "| Benchmark | Iterations | Elapsed (us) | ns/op |\n";
    std::cout << "|---|---:|---:|---:|\n";

    runBench("config::follow", 500, benchConfigAndReference);
    runBench("EventScheduler::schedule+drain", 2000, benchEventScheduler);
    runBench("TransportLoopback::publish", 1000, benchTransportLoopback);
    runBench("Logger::log(ostream)", 1000, benchLogger);
    runBench("SmdParser::parseSmdFile", 20, benchSmdParser);
    return 0;
}
