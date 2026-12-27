/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
* https://opensource.org/license/lgpl-3-0
 *
 * @file JniBridgeTransport.cpp
 * @brief Android Conscrypt (SSLSocket / SSLServerSocket) + AndroidKeyStore JNI backend for @ref tools::design::ipc::LanBridgeTransport.
 */
#include "tools/design/ipc/LanBridgeTransport.hpp"
#include "tools/design/ipc/_android/AndroidTlsBridgeOps.hpp"
#include "os/thread/Thread.h"

#include <atomic>
#include <mutex>
#include <utility>

#if defined(__ANDROID__)
#include <jni.h>
#endif

namespace tools::design::ipc
{

namespace android
{

namespace
{

std::mutex gFactoryMutex;
AndroidTlsBridgeOpsFactory gCustomFactory;

#if defined(__ANDROID__)
std::mutex gJniMutex;
JavaVM* gJavaVm{nullptr};
jobject gHelperGlobal{nullptr};
jclass gHelperClass{nullptr};
jmethodID gMidIsReady{nullptr};
jmethodID gMidOpen{nullptr};
jmethodID gMidClose{nullptr};
jmethodID gMidSendLine{nullptr};
jmethodID gMidReadLine{nullptr};
jmethodID gMidLocalFp{nullptr};
jmethodID gMidPeerFp{nullptr};

struct ScopedJniEnv
{
    JNIEnv* env{nullptr};
    bool attached{false};

    ScopedJniEnv()
    {
        std::lock_guard<std::mutex> lock(gJniMutex);
        if (gJavaVm == nullptr)
        {
            return;
        }
        const jint rc = gJavaVm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
        if (rc == JNI_EDETACHED)
        {
            if (gJavaVm->AttachCurrentThread(&env, nullptr) == JNI_OK)
            {
                attached = true;
            }
            else
            {
                env = nullptr;
            }
        }
        else if (rc != JNI_OK)
        {
            env = nullptr;
        }
    }

    ~ScopedJniEnv()
    {
        if (attached && gJavaVm != nullptr)
        {
            gJavaVm->DetachCurrentThread();
        }
    }
};

bool clearIfException(JNIEnv* env) noexcept
{
    if (env != nullptr && env->ExceptionCheck())
    {
        env->ExceptionClear();
        return true;
    }
    return false;
}

std::string fromJString(JNIEnv* env, jstring value)
{
    if (env == nullptr || value == nullptr)
    {
        return {};
    }
    const char* chars = env->GetStringUTFChars(value, nullptr);
    if (chars == nullptr)
    {
        clearIfException(env);
        return {};
    }
    std::string out(chars);
    env->ReleaseStringUTFChars(value, chars);
    return out;
}

class JniTlsBridgeOps final : public AndroidTlsBridgeOps
{
public:
    bool isReady() const noexcept override
    {
        ScopedJniEnv jni;
        if (jni.env == nullptr || gHelperGlobal == nullptr || gMidIsReady == nullptr)
        {
            return false;
        }
        const jboolean ok = jni.env->CallBooleanMethod(gHelperGlobal, gMidIsReady);
        if (clearIfException(jni.env))
        {
            return false;
        }
        return ok == JNI_TRUE;
    }

    bool open(const LanBridgeOptions& options) override
    {
        ScopedJniEnv jni;
        if (jni.env == nullptr || gHelperGlobal == nullptr || gMidOpen == nullptr)
        {
            return false;
        }
        jstring hostStr = jni.env->NewStringUTF(options.host.c_str());
        jstring svcStr  = jni.env->NewStringUTF(options.serviceName.c_str());
        const jboolean ok = jni.env->CallBooleanMethod(
            gHelperGlobal,
            gMidOpen,
            static_cast<jint>(options.role),
            hostStr,
            static_cast<jint>(options.port),
            svcStr,
            static_cast<jboolean>(options.allowTrustOnFirstUse ? JNI_TRUE : JNI_FALSE));
        jni.env->DeleteLocalRef(hostStr);
        jni.env->DeleteLocalRef(svcStr);
        if (clearIfException(jni.env))
        {
            return false;
        }
        return ok == JNI_TRUE;
    }

    void close() noexcept override
    {
        ScopedJniEnv jni;
        if (jni.env == nullptr || gHelperGlobal == nullptr || gMidClose == nullptr)
        {
            return;
        }
        jni.env->CallVoidMethod(gHelperGlobal, gMidClose);
        (void)clearIfException(jni.env);
    }

    bool sendLine(const std::string& ndjsonLine) override
    {
        ScopedJniEnv jni;
        if (jni.env == nullptr || gHelperGlobal == nullptr || gMidSendLine == nullptr)
        {
            return false;
        }
        jstring payload = jni.env->NewStringUTF(ndjsonLine.c_str());
        const jboolean ok = jni.env->CallBooleanMethod(gHelperGlobal, gMidSendLine, payload);
        jni.env->DeleteLocalRef(payload);
        if (clearIfException(jni.env))
        {
            return false;
        }
        return ok == JNI_TRUE;
    }

    ReadFrameResult readLine() override
    {
        ScopedJniEnv jni;
        if (jni.env == nullptr || gHelperGlobal == nullptr || gMidReadLine == nullptr)
        {
            return {ReadFrameStatus::Error, {}};
        }
        auto* raw = static_cast<jstring>(jni.env->CallObjectMethod(gHelperGlobal, gMidReadLine));
        if (clearIfException(jni.env))
        {
            return {ReadFrameStatus::Error, {}};
        }
        if (raw == nullptr)
        {
            return {ReadFrameStatus::Closed, {}};
        }
        std::string line = fromJString(jni.env, raw);
        jni.env->DeleteLocalRef(raw);
        return {ReadFrameStatus::Ok, std::move(line)};
    }

    std::string localSha256Fingerprint() const override
    {
        ScopedJniEnv jni;
        if (jni.env == nullptr || gHelperGlobal == nullptr || gMidLocalFp == nullptr)
        {
            return {};
        }
        auto* raw = static_cast<jstring>(jni.env->CallObjectMethod(gHelperGlobal, gMidLocalFp));
        if (clearIfException(jni.env))
        {
            return {};
        }
        std::string fp = fromJString(jni.env, raw);
        if (raw != nullptr)
        {
            jni.env->DeleteLocalRef(raw);
        }
        return fp;
    }

    std::string lastPeerFingerprint() const override
    {
        ScopedJniEnv jni;
        if (jni.env == nullptr || gHelperGlobal == nullptr || gMidPeerFp == nullptr)
        {
            return {};
        }
        auto* raw = static_cast<jstring>(jni.env->CallObjectMethod(gHelperGlobal, gMidPeerFp));
        if (clearIfException(jni.env))
        {
            return {};
        }
        std::string fp = fromJString(jni.env, raw);
        if (raw != nullptr)
        {
            jni.env->DeleteLocalRef(raw);
        }
        return fp;
    }
};
#endif // defined(__ANDROID__)

} // namespace

void setAndroidTlsBridgeOpsFactory(AndroidTlsBridgeOpsFactory factory)
{
    std::lock_guard<std::mutex> lock(gFactoryMutex);
    gCustomFactory = std::move(factory);
}

std::unique_ptr<AndroidTlsBridgeOps> makeAndroidTlsBridgeOps()
{
    {
        std::lock_guard<std::mutex> lock(gFactoryMutex);
        if (gCustomFactory)
        {
            return gCustomFactory();
        }
    }
#if defined(__ANDROID__)
    return std::make_unique<JniTlsBridgeOps>();
#else
    return nullptr;
#endif
}

} // namespace android

#if defined(__ANDROID__)
bool registerAndroidTlsRuntime(JavaVM* vm, jobject helperInstance)
{
    std::lock_guard<std::mutex> lock(android::gJniMutex);
    if (vm == nullptr || helperInstance == nullptr)
    {
        return false;
    }
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK || env == nullptr)
    {
        return false;
    }
    if (android::gHelperGlobal != nullptr)
    {
        env->DeleteGlobalRef(android::gHelperGlobal);
        android::gHelperGlobal = nullptr;
    }
    if (android::gHelperClass != nullptr)
    {
        env->DeleteGlobalRef(android::gHelperClass);
        android::gHelperClass = nullptr;
    }
    jclass localClass = env->GetObjectClass(helperInstance);
    if (localClass == nullptr)
    {
        android::clearIfException(env);
        return false;
    }
    android::gJavaVm       = vm;
    android::gHelperGlobal = env->NewGlobalRef(helperInstance);
    android::gHelperClass  = static_cast<jclass>(env->NewGlobalRef(localClass));
    env->DeleteLocalRef(localClass);

    android::gMidIsReady  = env->GetMethodID(android::gHelperClass, "isReady", "()Z");
    android::gMidOpen     = env->GetMethodID(android::gHelperClass, "open", "(ILjava/lang/String;ILjava/lang/String;Z)Z");
    android::gMidClose    = env->GetMethodID(android::gHelperClass, "close", "()V");
    android::gMidSendLine = env->GetMethodID(android::gHelperClass, "sendLine", "(Ljava/lang/String;)Z");
    android::gMidReadLine = env->GetMethodID(android::gHelperClass, "readLine", "()Ljava/lang/String;");
    android::gMidLocalFp  = env->GetMethodID(android::gHelperClass, "localSha256Fingerprint", "()Ljava/lang/String;");
    android::gMidPeerFp   = env->GetMethodID(android::gHelperClass, "lastPeerFingerprint", "()Ljava/lang/String;");
    return !android::clearIfException(env);
}
#endif

struct LanBridgeTransport::Impl
{
    explicit Impl(LanBridgeOptions opts) : options(std::move(opts)), ops(android::makeAndroidTlsBridgeOps())
    {
        if (ops != nullptr)
        {
            localFp = ops->localSha256Fingerprint();
        }
    }

    ~Impl()
    {
        stop();
    }

    void transition(LinkState next)
    {
        linkState.store(next);
        BridgeLinkStateHandler handler;
        {
            std::lock_guard<std::mutex> lock(handlerMutex);
            handler = linkStateHandler;
        }
        if (handler)
        {
            handler(next);
        }
    }

    bool start()
    {
        if (ops == nullptr || !ops->isReady())
        {
            transition(LinkState::Offline);
            return false;
        }
        stop();
        stopping.store(false);
        transition(LinkState::Connecting);
        if (!ops->open(options))
        {
            transition(LinkState::Offline);
            return false;
        }
        localFp = ops->localSha256Fingerprint();
        transition(LinkState::Online);

        rxThread = std::make_unique<os::thread::Thread>(
            [this]()
            {
                while (!stopping.load())
                {
                    const auto res = ops->readLine();
                    if (res.status == android::ReadFrameStatus::Timeout)
                    {
                        continue;
                    }
                    if (res.status != android::ReadFrameStatus::Ok)
                    {
                        break;
                    }
                    if (res.line.empty())
                    {
                        continue;
                    }
                    BridgeMessage decoded{};
                    if (tryDecodeNdjsonLine(res.line, decoded))
                    {
                        BridgeMessageHandler handler;
                        {
                            std::lock_guard<std::mutex> lock(handlerMutex);
                            handler = messageHandler;
                        }
                        if (handler)
                        {
                            handler(decoded);
                        }
                    }
                }
                if (!stopping.load())
                {
                    transition(LinkState::Offline);
                }
            },
            "LanBridgeRx");
        rxThread->start();
        return true;
    }

    void stop()
    {
        stopping.store(true);
        if (ops != nullptr)
        {
            ops->close();
        }
        if (rxThread != nullptr)
        {
            rxThread->join();
            rxThread.reset();
        }
        if (linkState.load() != LinkState::Offline)
        {
            transition(LinkState::Offline);
        }
    }

    LanBridgeOptions options;
    std::unique_ptr<android::AndroidTlsBridgeOps> ops;
    std::string localFp;
    std::atomic<LinkState> linkState{LinkState::Offline};
    std::atomic<bool> stopping{false};
    std::mutex handlerMutex;
    BridgeMessageHandler messageHandler;
    BridgeLinkStateHandler linkStateHandler;
    std::unique_ptr<os::thread::Thread> rxThread;
};

LanBridgeTransport::LanBridgeTransport(LanBridgeOptions options) :
    _impl(std::make_unique<Impl>(std::move(options)))
{
}

LanBridgeTransport::~LanBridgeTransport() = default;

bool LanBridgeTransport::open()
{
    return _impl->start();
}

void LanBridgeTransport::close()
{
    _impl->stop();
}

LinkState LanBridgeTransport::state() const
{
    return _impl->linkState.load();
}

bool LanBridgeTransport::send(const BridgeMessage& message)
{
    if (_impl->ops == nullptr || _impl->linkState.load() != LinkState::Online)
    {
        return false;
    }
    return _impl->ops->sendLine(encodeNdjsonLine(message));
}

void LanBridgeTransport::setMessageHandler(BridgeMessageHandler handler)
{
    std::lock_guard<std::mutex> lock(_impl->handlerMutex);
    _impl->messageHandler = std::move(handler);
}

void LanBridgeTransport::setLinkStateHandler(BridgeLinkStateHandler handler)
{
    std::lock_guard<std::mutex> lock(_impl->handlerMutex);
    _impl->linkStateHandler = std::move(handler);
}

const std::string& LanBridgeTransport::localSha256Fingerprint() const
{
    return _impl->localFp;
}

PairingInfo LanBridgeTransport::pairingInfo() const
{
    const auto normalized = normalizeSha256Fingerprint(_impl->localFp);
    PairingInfo info{};
    info.host              = _impl->options.host;
    info.port              = _impl->options.port;
    info.serviceName       = _impl->options.serviceName;
    info.sha256Fingerprint = normalized.value_or(_impl->localFp);
    return info;
}

std::string LanBridgeTransport::lastPeerFingerprint() const
{
    if (_impl->ops == nullptr)
    {
        return {};
    }
    const std::string raw = _impl->ops->lastPeerFingerprint();
    const auto normalized = normalizeSha256Fingerprint(raw);
    return normalized.value_or(raw);
}

bool LanBridgeTransport::isOsTlsReady() const noexcept
{
    return _impl->ops != nullptr && _impl->ops->isReady();
}

} // namespace tools::design::ipc
