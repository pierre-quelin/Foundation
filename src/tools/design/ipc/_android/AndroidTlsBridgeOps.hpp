/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file AndroidTlsBridgeOps.hpp
 * @brief Internal seam between @ref tools::design::ipc::LanBridgeTransport and Android JNI SSLSocket helper.
 */
#pragma once

#include "tools/design/ipc/LanBridgeTransport.hpp"

#include <functional>
#include <memory>
#include <string>

namespace tools::design::ipc::android
{

/** @brief Status returned by blocking frame read on the Android TLS helper. */
enum class ReadFrameStatus
{
    Ok,
    Closed,
    Timeout,
    Error,
};

/** @brief Result of reading one NDJSON frame line. */
struct ReadFrameResult
{
    ReadFrameStatus status{ReadFrameStatus::Closed};
    std::string line;
};

/** @brief Injectable backend seam allowing host unit tests without an Android JVM. */
class AndroidTlsBridgeOps
{
public:
    virtual ~AndroidTlsBridgeOps() = default;

    [[nodiscard]] virtual bool isReady() const noexcept = 0;
    virtual bool open(const LanBridgeOptions& options) = 0;
    virtual void close() noexcept = 0;
    virtual bool sendLine(const std::string& ndjsonLine) = 0;
    virtual ReadFrameResult readLine() = 0;
    [[nodiscard]] virtual std::string localSha256Fingerprint() const = 0;
    [[nodiscard]] virtual std::string lastPeerFingerprint() const = 0;
};

using AndroidTlsBridgeOpsFactory = std::function<std::unique_ptr<AndroidTlsBridgeOps>()>;

/** @brief Override the ops factory for host unit tests (pass nullptr to restore default JNI ops). */
void setAndroidTlsBridgeOpsFactory(AndroidTlsBridgeOpsFactory factory);

/** @brief Create an ops instance from the active factory or default JNI backend. */
std::unique_ptr<AndroidTlsBridgeOps> makeAndroidTlsBridgeOps();

} // namespace tools::design::ipc::android
