/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file OpenSslBridgeTransport.cpp
 * @brief Linux system OpenSSL (libssl / libcrypto via apt) backend for @ref tools::design::ipc::LanBridgeTransport.
 */

#include "tools/design/ipc/LanBridgeTransport.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
#    include <openssl/evp.h>
#    include <openssl/sha.h>
#    include <openssl/ssl.h>
#    include <openssl/x509.h>
#endif

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

namespace tools::design::ipc
{

#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
namespace
{

std::string certSha256Hex(const X509* cert)
{
    if (cert == nullptr)
    {
        return {};
    }
    unsigned char md[EVP_MAX_MD_SIZE]{};
    unsigned int mdLen = 0;
    if (X509_digest(cert, EVP_sha256(), md, &mdLen) != 1 || mdLen != 32U)
    {
        return {};
    }
    static constexpr char Hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(64U);
    for (unsigned int i = 0; i < mdLen; ++i)
    {
        out.push_back(Hex[(md[i] >> 4U) & 0x0FU]);
        out.push_back(Hex[md[i] & 0x0FU]);
    }
    return out;
}

} // namespace
#endif

struct LanBridgeTransport::Impl
{
    explicit Impl(LanBridgeOptions opts) : options(std::move(opts))
    {
#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
        initIdentity();
#endif
    }

    ~Impl()
    {
        stop();
#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
        if (ctx != nullptr)
        {
            SSL_CTX_free(ctx);
            ctx = nullptr;
        }
        if (localCert != nullptr)
        {
            X509_free(localCert);
            localCert = nullptr;
        }
        if (localKey != nullptr)
        {
            EVP_PKEY_free(localKey);
            localKey = nullptr;
        }
#endif
    }

#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
    void initIdentity()
    {
        EVP_PKEY_CTX* pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
        if (pctx == nullptr)
        {
            return;
        }
        if (EVP_PKEY_keygen_init(pctx) <= 0 ||
            EVP_PKEY_CTX_set_ec_paramgen_curve_nid(pctx, NID_X9_62_prime256v1) <= 0 ||
            EVP_PKEY_keygen(pctx, &localKey) <= 0)
        {
            EVP_PKEY_CTX_free(pctx);
            return;
        }
        EVP_PKEY_CTX_free(pctx);

        localCert = X509_new();
        if (localCert == nullptr)
        {
            return;
        }
        X509_set_version(localCert, 2);
        ASN1_INTEGER_set(X509_get_serialNumber(localCert), 1);
        X509_gmtime_adj(X509_getm_notBefore(localCert), 0);
        X509_gmtime_adj(X509_getm_notAfter(localCert), 31536000L);
        X509_set_pubkey(localCert, localKey);

        X509_NAME* name = X509_get_subject_name(localCert);
        const char* cn  = options.serviceName.empty() ? "FoundationBridge" : options.serviceName.c_str();
        X509_NAME_add_entry_by_txt(
            name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char*>(cn), -1, -1, 0);
        X509_set_issuer_name(localCert, name);
        if (X509_sign(localCert, localKey, EVP_sha256()) == 0)
        {
            X509_free(localCert);
            localCert = nullptr;
            return;
        }

        localFingerprint = certSha256Hex(localCert);
        ctx              = SSL_CTX_new(options.role == LanBridgeRole::Server ? TLS_server_method()
                                                                             : TLS_client_method());
        if (ctx != nullptr)
        {
            SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
            SSL_CTX_use_certificate(ctx, localCert);
            SSL_CTX_use_PrivateKey(ctx, localKey);
        }
    }
#endif

    void setState(const LinkState next)
    {
        BridgeLinkStateHandler cb;
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            currentState = next;
            cb           = linkHandler;
        }
        if (cb)
        {
            cb(next);
        }
    }

    bool start()
    {
#if !defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
        return false;
#else
        if (ctx == nullptr)
        {
            return false;
        }
        stopRequested.store(false);
        setState(LinkState::Connecting);
        worker = std::thread([this]() { runWorker(); });
        return true;
#endif
    }

    void stop()
    {
        stopRequested.store(true);
#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
        {
            std::lock_guard<std::mutex> lock(ioMutex);
            if (activeSsl != nullptr)
            {
                SSL_shutdown(activeSsl);
            }
            if (activeFd >= 0)
            {
                ::shutdown(activeFd, SHUT_RDWR);
                ::close(activeFd);
                activeFd = -1;
            }
            if (listenFd >= 0)
            {
                ::shutdown(listenFd, SHUT_RDWR);
                ::close(listenFd);
                listenFd = -1;
            }
        }
#endif
        if (worker.joinable())
        {
            worker.join();
        }
        setState(LinkState::Offline);
    }

    bool sendPlain(const std::string& plain)
    {
#if !defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
        (void)plain;
        return false;
#else
        std::lock_guard<std::mutex> lock(ioMutex);
        if (activeSsl == nullptr)
        {
            return false;
        }
        std::size_t off = 0;
        while (off < plain.size())
        {
            const int n = SSL_write(
                activeSsl, plain.data() + off, static_cast<int>(plain.size() - off));
            if (n <= 0)
            {
                return false;
            }
            off += static_cast<std::size_t>(n);
        }
        return true;
#endif
    }

#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
    bool verifyPeer(SSL* ssl)
    {
        X509* peer = SSL_get_peer_certificate(ssl);
        if (peer == nullptr)
        {
            return !options.pinnedPeers;
        }
        const std::string fp = certSha256Hex(peer);
        X509_free(peer);
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            peerFingerprint = fp;
        }
        if (!options.pinnedPeers)
        {
            return true;
        }
        const std::string peerKey = options.host + ":" + std::to_string(options.port);
        if (options.pinnedPeers->isTrusted(peerKey, fp))
        {
            return true;
        }
        if (options.allowTrustOnFirstUse)
        {
            return options.pinnedPeers->trust(peerKey, fp);
        }
        return false;
    }

    void readLoop(SSL* ssl)
    {
        NdjsonFramer framer;
        char buf[4096];
        while (!stopRequested.load())
        {
            const int n = SSL_read(ssl, buf, sizeof(buf));
            if (n <= 0)
            {
                break;
            }
            const auto msgs = framer.feed(std::string_view(buf, static_cast<std::size_t>(n)));
            BridgeMessageHandler cb;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                cb = messageHandler;
            }
            if (cb)
            {
                for (const auto& m : msgs)
                {
                    cb(m);
                }
            }
        }
    }

    void runWorker()
    {
        if (options.role == LanBridgeRole::Server)
        {
            const int ls = ::socket(AF_INET, SOCK_STREAM, 0);
            if (ls < 0)
            {
                setState(LinkState::Offline);
                return;
            }
            int yes = 1;
            ::setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
            {
                std::lock_guard<std::mutex> lock(ioMutex);
                listenFd = ls;
            }
            sockaddr_in addr{};
            addr.sin_family      = AF_INET;
            addr.sin_port        = htons(options.port);
            addr.sin_addr.s_addr = INADDR_ANY;
            if (::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
                ::listen(ls, 4) != 0)
            {
                setState(LinkState::Offline);
                return;
            }
            while (!stopRequested.load())
            {
                const int cs = ::accept(ls, nullptr, nullptr);
                if (cs < 0)
                {
                    break;
                }
                SSL* ssl = SSL_new(ctx);
                SSL_set_fd(ssl, cs);
                if (SSL_accept(ssl) == 1)
                {
                    {
                        std::lock_guard<std::mutex> lock(ioMutex);
                        activeFd  = cs;
                        activeSsl = ssl;
                    }
                    setState(LinkState::Online);
                    readLoop(ssl);
                    {
                        std::lock_guard<std::mutex> lock(ioMutex);
                        activeSsl = nullptr;
                        activeFd  = -1;
                    }
                    setState(LinkState::Connecting);
                }
                SSL_free(ssl);
                ::close(cs);
            }
        }
        else
        {
            const int cs = ::socket(AF_INET, SOCK_STREAM, 0);
            if (cs < 0)
            {
                setState(LinkState::Offline);
                return;
            }
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port   = htons(options.port);
            if (::inet_pton(AF_INET, options.host.c_str(), &addr.sin_addr) != 1 ||
                ::connect(cs, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
            {
                ::close(cs);
                setState(LinkState::Offline);
                return;
            }
            SSL* ssl = SSL_new(ctx);
            SSL_set_fd(ssl, cs);
            if (SSL_connect(ssl) == 1 && verifyPeer(ssl))
            {
                {
                    std::lock_guard<std::mutex> lock(ioMutex);
                    activeFd  = cs;
                    activeSsl = ssl;
                }
                setState(LinkState::Online);
                readLoop(ssl);
                {
                    std::lock_guard<std::mutex> lock(ioMutex);
                    activeSsl = nullptr;
                    activeFd  = -1;
                }
            }
            SSL_free(ssl);
            ::close(cs);
            setState(LinkState::Offline);
        }
    }
#endif

    LanBridgeOptions options;
    std::string localFingerprint;
    std::string peerFingerprint;
    mutable std::mutex stateMutex;
    LinkState currentState{LinkState::Offline};
    BridgeMessageHandler messageHandler;
    BridgeLinkStateHandler linkHandler;
    std::mutex ioMutex;
#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
    EVP_PKEY* localKey{nullptr};
    X509* localCert{nullptr};
    SSL_CTX* ctx{nullptr};
    int listenFd{-1};
    int activeFd{-1};
    SSL* activeSsl{nullptr};
#endif
    std::atomic<bool> stopRequested{false};
    std::thread worker;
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
    std::lock_guard<std::mutex> lock(_impl->stateMutex);
    return _impl->currentState;
}

bool LanBridgeTransport::send(const BridgeMessage& message)
{
    // TODO: feed cppcheck from CMake compile_commands.json (--project) so it uses the same -D/-I flags as the normal build.
#if !defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
    // Without system OpenSSL, sendPlain() is intentionally a stub returning false.
    // cppcheck-suppress knownConditionTrueFalse
#endif
    return _impl->sendPlain(encodeNdjsonLine(message));
}

void LanBridgeTransport::setMessageHandler(BridgeMessageHandler handler)
{
    std::lock_guard<std::mutex> lock(_impl->stateMutex);
    _impl->messageHandler = std::move(handler);
}

void LanBridgeTransport::setLinkStateHandler(BridgeLinkStateHandler handler)
{
    std::lock_guard<std::mutex> lock(_impl->stateMutex);
    _impl->linkHandler = std::move(handler);
}

const std::string& LanBridgeTransport::localSha256Fingerprint() const
{
    return _impl->localFingerprint;
}

PairingInfo LanBridgeTransport::pairingInfo() const
{
    PairingInfo info;
    info.host              = _impl->options.host;
    info.port              = _impl->options.port;
    info.serviceName       = _impl->options.serviceName;
    info.sha256Fingerprint = _impl->localFingerprint;
    return info;
}

std::string LanBridgeTransport::lastPeerFingerprint() const
{
    std::lock_guard<std::mutex> lock(_impl->stateMutex);
    return _impl->peerFingerprint;
}

bool LanBridgeTransport::isOsTlsReady() const noexcept
{
#if defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
    return _impl->ctx != nullptr;
#else
    return false;
#endif
}

} // namespace tools::design::ipc
