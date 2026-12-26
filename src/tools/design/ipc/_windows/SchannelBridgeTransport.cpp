/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SchannelBridgeTransport.cpp
 * @brief Windows Schannel + CNG/Crypt32 OS-managed TLS backend for @ref LanBridgeTransport.
 */

#include "tools/design/ipc/LanBridgeTransport.hpp"
#include "os/socket/Runtime.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#ifndef SECURITY_WIN32
#    define SECURITY_WIN32
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <schannel.h>
#include <security.h>
#include <wincrypt.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace tools::design::ipc
{

namespace
{

std::string sha256HexFromBytes(const BYTE* data, const DWORD len)
{
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
    {
        return {};
    }
    std::vector<BYTE> hash(32U, 0U);
    BCRYPT_HASH_HANDLE hHash = nullptr;
    bool ok                  = false;
    if (BCryptCreateHash(alg, &hHash, nullptr, 0, nullptr, 0, 0) == 0)
    {
        if (BCryptHashData(hHash, const_cast<PUCHAR>(data), len, 0) == 0 &&
            BCryptFinishHash(hHash, hash.data(), static_cast<ULONG>(hash.size()), 0) == 0)
        {
            ok = true;
        }
        BCryptDestroyHash(hHash);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok)
    {
        return {};
    }

    static constexpr char Hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(64U);
    for (const BYTE b : hash)
    {
        out.push_back(Hex[(b >> 4U) & 0x0FU]);
        out.push_back(Hex[b & 0x0FU]);
    }
    return out;
}

PCCERT_CONTEXT createEphemeralSelfSignedCert(const std::string& subjectCn,
                                             HCERTSTORE& memStoreOut)
{
    memStoreOut = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, nullptr);
    if (memStoreOut == nullptr)
    {
        return nullptr;
    }

    const std::string x500 = "CN=" + (subjectCn.empty() ? std::string("FoundationBridge") : subjectCn);
    DWORD cbName           = 0;
    if (!CertStrToNameA(X509_ASN_ENCODING,
                        x500.c_str(),
                        CERT_X500_NAME_STR,
                        nullptr,
                        nullptr,
                        &cbName,
                        nullptr))
    {
        return nullptr;
    }
    std::vector<BYTE> encodedName(cbName);
    if (!CertStrToNameA(X509_ASN_ENCODING,
                        x500.c_str(),
                        CERT_X500_NAME_STR,
                        nullptr,
                        encodedName.data(),
                        &cbName,
                        nullptr))
    {
        return nullptr;
    }

    CERT_NAME_BLOB subjectBlob{};
    subjectBlob.cbData = cbName;
    subjectBlob.pbData = encodedName.data();

    CRYPT_KEY_PROV_INFO keyProv{};
    std::wstring container = L"FoundationBridgeEphemeral";
    std::wstring provider  = MS_ENH_RSA_AES_PROV_W;
    keyProv.pwszContainerName = container.data();
    keyProv.pwszProvName      = provider.data();
    keyProv.dwProvType        = PROV_RSA_AES;
    keyProv.dwFlags           = CRYPT_SILENT;
    keyProv.dwKeySpec         = AT_KEYEXCHANGE;

    HCRYPTPROV hProv = 0;
    if (!CryptAcquireContextW(&hProv,
                              container.c_str(),
                              MS_ENH_RSA_AES_PROV_W,
                              PROV_RSA_AES,
                              CRYPT_SILENT))
    {
        if (!CryptAcquireContextW(&hProv,
                                  container.c_str(),
                                  MS_ENH_RSA_AES_PROV_W,
                                  PROV_RSA_AES,
                                  CRYPT_NEWKEYSET | CRYPT_SILENT))
        {
            return nullptr;
        }
    }

    HCRYPTKEY hKey = 0;
    if (!CryptGetUserKey(hProv, AT_KEYEXCHANGE, &hKey))
    {
        if (!CryptGenKey(hProv, AT_KEYEXCHANGE, (2048U << 16U) | CRYPT_EXPORTABLE, &hKey))
        {
            CryptReleaseContext(hProv, 0);
            return nullptr;
        }
    }
    if (hKey != 0)
    {
        CryptDestroyKey(hKey);
    }

    SYSTEMTIME stStart{};
    SYSTEMTIME stEnd{};
    GetSystemTime(&stStart);
    stEnd = stStart;
    stEnd.wYear += 1;

    CRYPT_ALGORITHM_IDENTIFIER sigAlg{};
    sigAlg.pszObjId = const_cast<LPSTR>(szOID_RSA_SHA256RSA);

    PCCERT_CONTEXT cert = CertCreateSelfSignCertificate(
        hProv, &subjectBlob, 0, &keyProv, &sigAlg, &stStart, &stEnd, nullptr);
    CryptReleaseContext(hProv, 0);
    if (cert != nullptr)
    {
        PCCERT_CONTEXT added = nullptr;
        if (CertAddCertificateContextToStore(
                memStoreOut, cert, CERT_STORE_ADD_REPLACE_EXISTING, &added))
        {
            CertFreeCertificateContext(cert);
            return added;
        }
        CertFreeCertificateContext(cert);
    }
    return nullptr;
}

bool sendAllRaw(const SOCKET sock, const char* data, const int len)
{
    int sentTotal = 0;
    while (sentTotal < len)
    {
        const int n = ::send(sock, data + sentTotal, len - sentTotal, 0);
        if (n <= 0)
        {
            return false;
        }
        sentTotal += n;
    }
    return true;
}

} // namespace

struct LanBridgeTransport::Impl
{
    explicit Impl(LanBridgeOptions opts) : options(std::move(opts))
    {
        localCert = createEphemeralSelfSignedCert(options.serviceName, memStore);
        if (localCert != nullptr)
        {
            localFingerprint = sha256HexFromBytes(localCert->pbCertEncoded, localCert->cbCertEncoded);
        }
    }

    ~Impl()
    {
        stop();
        if (localCert != nullptr)
        {
            CertFreeCertificateContext(localCert);
            localCert = nullptr;
        }
        if (memStore != nullptr)
        {
            CertCloseStore(memStore, 0);
            memStore = nullptr;
        }
    }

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

    bool verifyPeerCertificate(CtxtHandle& ctx)
    {
        PCCERT_CONTEXT peerCert = nullptr;
        if (QueryContextAttributesA(&ctx, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &peerCert) != SEC_E_OK ||
            peerCert == nullptr)
        {
            // Server-only TLS (no client cert) is allowed only if no pinnedPeers store is enforced.
            return !options.pinnedPeers;
        }
        const std::string fp =
            sha256HexFromBytes(peerCert->pbCertEncoded, peerCert->cbCertEncoded);
        CertFreeCertificateContext(peerCert);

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

    bool handshakeServer(const SOCKET clientSock, CredHandle& cred, CtxtHandle& ctx, bool& hasCtx)
    {
        SCHANNEL_CRED scCred{};
        scCred.dwVersion               = SCHANNEL_CRED_VERSION;
        scCred.cCreds                  = (localCert != nullptr) ? 1U : 0U;
        scCred.paCred                  = (localCert != nullptr) ? &localCert : nullptr;
        scCred.dwFlags                 = SCH_CRED_NO_DEFAULT_CREDS | SCH_CRED_MANUAL_CRED_VALIDATION;
        scCred.grbitEnabledProtocols   = SP_PROT_TLS1_2_SERVER | SP_PROT_TLS1_3_SERVER;

        TimeStamp expiry{};
        if (AcquireCredentialsHandleA(nullptr,
                                      const_cast<LPSTR>(UNISP_NAME_A),
                                      SECPKG_CRED_INBOUND,
                                      nullptr,
                                      &scCred,
                                      nullptr,
                                      nullptr,
                                      &cred,
                                      &expiry) != SEC_E_OK)
        {
            return false;
        }

        std::vector<char> inBuf;
        inBuf.reserve(16384U);
        bool first = true;
        SECURITY_STATUS st = SEC_I_CONTINUE_NEEDED;

        while (st == SEC_I_CONTINUE_NEEDED || st == SEC_E_INCOMPLETE_MESSAGE)
        {
            char tmp[4096];
            const int n = ::recv(clientSock, tmp, sizeof(tmp), 0);
            if (n <= 0)
            {
                return false;
            }
            inBuf.insert(inBuf.end(), tmp, tmp + n);

            SecBuffer inSec[2]{};
            inSec[0].BufferType = SECBUFFER_TOKEN;
            inSec[0].pvBuffer   = inBuf.data();
            inSec[0].cbBuffer   = static_cast<unsigned long>(inBuf.size());
            inSec[1].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc inDesc{SECBUFFER_VERSION, 2, inSec};

            SecBuffer outSec[1]{};
            outSec[0].BufferType = SECBUFFER_TOKEN;
            SecBufferDesc outDesc{SECBUFFER_VERSION, 1, outSec};

            DWORD ctxAttr = 0;
            st = AcceptSecurityContext(&cred,
                                       first ? nullptr : &ctx,
                                       &inDesc,
                                       ASC_REQ_SEQUENCE_DETECT | ASC_REQ_REPLAY_DETECT |
                                           ASC_REQ_CONFIDENTIALITY | ASC_REQ_EXTENDED_ERROR |
                                           ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_STREAM,
                                       0,
                                       &ctx,
                                       &outDesc,
                                       &ctxAttr,
                                       &expiry);
            first  = false;
            hasCtx = (st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED);

            if (outSec[0].cbBuffer > 0 && outSec[0].pvBuffer != nullptr)
            {
                const bool sent = sendAllRaw(
                    clientSock, static_cast<const char*>(outSec[0].pvBuffer), static_cast<int>(outSec[0].cbBuffer));
                FreeContextBuffer(outSec[0].pvBuffer);
                if (!sent)
                {
                    return false;
                }
            }
            if (st == SEC_E_INCOMPLETE_MESSAGE)
            {
                continue;
            }
            if (inSec[1].BufferType == SECBUFFER_EXTRA && inSec[1].cbBuffer > 0)
            {
                const std::size_t extra = inSec[1].cbBuffer;
                const std::size_t used  = inBuf.size() - extra;
                inBuf.erase(inBuf.begin(), inBuf.begin() + static_cast<std::ptrdiff_t>(used));
            }
            else if (st != SEC_E_OK && st != SEC_I_CONTINUE_NEEDED)
            {
                return false;
            }
            else
            {
                inBuf.clear();
            }
        }
        return st == SEC_E_OK;
    }

    bool handshakeClient(const SOCKET sock, CredHandle& cred, CtxtHandle& ctx, bool& hasCtx)
    {
        SCHANNEL_CRED scCred{};
        scCred.dwVersion             = SCHANNEL_CRED_VERSION;
        scCred.cCreds                = (localCert != nullptr) ? 1U : 0U;
        scCred.paCred                = (localCert != nullptr) ? &localCert : nullptr;
        scCred.dwFlags               = SCH_CRED_NO_DEFAULT_CREDS | SCH_CRED_MANUAL_CRED_VALIDATION;
        scCred.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT | SP_PROT_TLS1_3_CLIENT;

        TimeStamp expiry{};
        if (AcquireCredentialsHandleA(nullptr,
                                      const_cast<LPSTR>(UNISP_NAME_A),
                                      SECPKG_CRED_OUTBOUND,
                                      nullptr,
                                      &scCred,
                                      nullptr,
                                      nullptr,
                                      &cred,
                                      &expiry) != SEC_E_OK)
        {
            return false;
        }

        SecBuffer outSec[1]{};
        outSec[0].BufferType = SECBUFFER_TOKEN;
        SecBufferDesc outDesc{SECBUFFER_VERSION, 1, outSec};
        DWORD ctxAttr = 0;

        SECURITY_STATUS st = InitializeSecurityContextA(
            &cred,
            nullptr,
            const_cast<SEC_CHAR*>(options.host.c_str()),
            ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY |
                ISC_REQ_EXTENDED_ERROR | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM |
                ISC_REQ_MANUAL_CRED_VALIDATION,
            0,
            0,
            nullptr,
            0,
            &ctx,
            &outDesc,
            &ctxAttr,
            &expiry);

        hasCtx = (st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED);
        if (outSec[0].cbBuffer > 0 && outSec[0].pvBuffer != nullptr)
        {
            const bool sent = sendAllRaw(
                sock, static_cast<const char*>(outSec[0].pvBuffer), static_cast<int>(outSec[0].cbBuffer));
            FreeContextBuffer(outSec[0].pvBuffer);
            if (!sent)
            {
                return false;
            }
        }

        std::vector<char> inBuf;
        inBuf.reserve(16384U);

        while (st == SEC_I_CONTINUE_NEEDED || st == SEC_E_INCOMPLETE_MESSAGE)
        {
            char tmp[4096];
            const int n = ::recv(sock, tmp, sizeof(tmp), 0);
            if (n <= 0)
            {
                return false;
            }
            inBuf.insert(inBuf.end(), tmp, tmp + n);

            SecBuffer inSec[2]{};
            inSec[0].BufferType = SECBUFFER_TOKEN;
            inSec[0].pvBuffer   = inBuf.data();
            inSec[0].cbBuffer   = static_cast<unsigned long>(inBuf.size());
            inSec[1].BufferType = SECBUFFER_EMPTY;
            SecBufferDesc inDesc{SECBUFFER_VERSION, 2, inSec};

            SecBuffer nextOut[1]{};
            nextOut[0].BufferType = SECBUFFER_TOKEN;
            SecBufferDesc nextOutDesc{SECBUFFER_VERSION, 1, nextOut};

            st = InitializeSecurityContextA(
                &cred,
                &ctx,
                const_cast<SEC_CHAR*>(options.host.c_str()),
                ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY |
                    ISC_REQ_EXTENDED_ERROR | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM |
                    ISC_REQ_MANUAL_CRED_VALIDATION,
                0,
                0,
                &inDesc,
                0,
                nullptr,
                &nextOutDesc,
                &ctxAttr,
                &expiry);

            if (nextOut[0].cbBuffer > 0 && nextOut[0].pvBuffer != nullptr)
            {
                const bool sent = sendAllRaw(
                    sock,
                    static_cast<const char*>(nextOut[0].pvBuffer),
                    static_cast<int>(nextOut[0].cbBuffer));
                FreeContextBuffer(nextOut[0].pvBuffer);
                if (!sent)
                {
                    return false;
                }
            }
            if (st == SEC_E_INCOMPLETE_MESSAGE)
            {
                continue;
            }
            if (inSec[1].BufferType == SECBUFFER_EXTRA && inSec[1].cbBuffer > 0)
            {
                const std::size_t extra = inSec[1].cbBuffer;
                const std::size_t used  = inBuf.size() - extra;
                inBuf.erase(inBuf.begin(), inBuf.begin() + static_cast<std::ptrdiff_t>(used));
            }
            else if (st != SEC_E_OK && st != SEC_I_CONTINUE_NEEDED)
            {
                return false;
            }
            else
            {
                inBuf.clear();
            }
        }

        return st == SEC_E_OK && verifyPeerCertificate(ctx);
    }

    bool sendEncrypted(const std::string& plain)
    {
        std::lock_guard<std::mutex> ioLock(ioMutex);
        if (activeSock == INVALID_SOCKET || !hasActiveCtx)
        {
            return false;
        }
        SecPkgContext_StreamSizes sizes{};
        if (QueryContextAttributesA(&activeCtx, SECPKG_ATTR_STREAM_SIZES, &sizes) != SEC_E_OK)
        {
            return false;
        }

        std::size_t offset = 0;
        while (offset < plain.size())
        {
            const std::size_t chunk =
                std::min<std::size_t>(plain.size() - offset, sizes.cbMaximumMessage);
            std::vector<char> msgBuf(sizes.cbHeader + chunk + sizes.cbTrailer);
            std::memcpy(msgBuf.data() + sizes.cbHeader, plain.data() + offset, chunk);

            SecBuffer secBuf[4]{};
            secBuf[0].BufferType = SECBUFFER_STREAM_HEADER;
            secBuf[0].pvBuffer   = msgBuf.data();
            secBuf[0].cbBuffer   = sizes.cbHeader;

            secBuf[1].BufferType = SECBUFFER_DATA;
            secBuf[1].pvBuffer   = msgBuf.data() + sizes.cbHeader;
            secBuf[1].cbBuffer   = static_cast<unsigned long>(chunk);

            secBuf[2].BufferType = SECBUFFER_STREAM_TRAILER;
            secBuf[2].pvBuffer   = msgBuf.data() + sizes.cbHeader + chunk;
            secBuf[2].cbBuffer   = sizes.cbTrailer;

            secBuf[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{SECBUFFER_VERSION, 4, secBuf};
            if (EncryptMessage(&activeCtx, 0, &desc, 0) != SEC_E_OK)
            {
                return false;
            }

            const int totalBytes =
                static_cast<int>(secBuf[0].cbBuffer + secBuf[1].cbBuffer + secBuf[2].cbBuffer);
            if (!sendAllRaw(activeSock, msgBuf.data(), totalBytes))
            {
                return false;
            }
            offset += chunk;
        }
        return true;
    }

    void readLoop(const SOCKET sock, CtxtHandle& ctx)
    {
        NdjsonFramer framer;
        std::vector<char> encBuf;
        encBuf.reserve(16384U);

        while (!stopRequested.load())
        {
            char tmp[4096];
            const int n = ::recv(sock, tmp, sizeof(tmp), 0);
            if (n <= 0)
            {
                break;
            }
            encBuf.insert(encBuf.end(), tmp, tmp + n);

            while (!encBuf.empty())
            {
                SecBuffer secBuf[4]{};
                secBuf[0].BufferType = SECBUFFER_DATA;
                secBuf[0].pvBuffer   = encBuf.data();
                secBuf[0].cbBuffer   = static_cast<unsigned long>(encBuf.size());
                secBuf[1].BufferType = SECBUFFER_EMPTY;
                secBuf[2].BufferType = SECBUFFER_EMPTY;
                secBuf[3].BufferType = SECBUFFER_EMPTY;

                SecBufferDesc desc{SECBUFFER_VERSION, 4, secBuf};
                const SECURITY_STATUS st = DecryptMessage(&ctx, &desc, 0, nullptr);
                if (st == SEC_E_INCOMPLETE_MESSAGE)
                {
                    break;
                }
                if (st == SEC_I_CONTEXT_EXPIRED)
                {
                    encBuf.clear();
                    return;
                }
                if (st != SEC_E_OK && st != SEC_I_RENEGOTIATE)
                {
                    return;
                }

                for (int i = 0; i < 4; ++i)
                {
                    if (secBuf[i].BufferType == SECBUFFER_DATA && secBuf[i].cbBuffer > 0)
                    {
                        const std::string_view plain(
                            static_cast<const char*>(secBuf[i].pvBuffer), secBuf[i].cbBuffer);
                        const auto msgs = framer.feed(plain);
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

                std::size_t extraLen = 0;
                for (int i = 0; i < 4; ++i)
                {
                    if (secBuf[i].BufferType == SECBUFFER_EXTRA)
                    {
                        extraLen = secBuf[i].cbBuffer;
                        break;
                    }
                }
                if (extraLen > 0)
                {
                    const std::size_t used = encBuf.size() - extraLen;
                    encBuf.erase(encBuf.begin(), encBuf.begin() + static_cast<std::ptrdiff_t>(used));
                }
                else
                {
                    encBuf.clear();
                }
            }
        }
    }

    bool start()
    {
        if (!socketRuntime.isInitialized() || localCert == nullptr)
        {
            return false;
        }
        stopRequested.store(false);
        setState(LinkState::Connecting);
        worker = std::thread([this]() { runWorker(); });
        return true;
    }

    void stop()
    {
        stopRequested.store(true);
        {
            std::lock_guard<std::mutex> lock(ioMutex);
            if (activeSock != INVALID_SOCKET)
            {
                ::closesocket(activeSock);
                activeSock = INVALID_SOCKET;
            }
            if (listenSock != INVALID_SOCKET)
            {
                ::closesocket(listenSock);
                listenSock = INVALID_SOCKET;
            }
        }
        if (worker.joinable())
        {
            worker.join();
        }
        setState(LinkState::Offline);
    }

    void runWorker()
    {
        if (options.role == LanBridgeRole::Server)
        {
            const SOCKET ls = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (ls == INVALID_SOCKET)
            {
                setState(LinkState::Offline);
                return;
            }
            // Ownership tracked in listenSock under ioMutex; closed in stop() or at runWorker() exit.
            // cppcheck-suppress resourceLeak
            {
                std::lock_guard<std::mutex> lock(ioMutex);
                listenSock = ls;
            }
            sockaddr_in addr{};
            addr.sin_family      = AF_INET;
            addr.sin_port        = htons(options.port);
            addr.sin_addr.s_addr = INADDR_ANY;
            if (::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
                ::listen(ls, 4) != 0)
            {
                {
                    std::lock_guard<std::mutex> lock(ioMutex);
                    if (listenSock == ls)
                    {
                        listenSock = INVALID_SOCKET;
                    }
                }
                ::closesocket(ls);
                setState(LinkState::Offline);
                return;
            }

            while (!stopRequested.load())
            {
                const SOCKET cs = ::accept(ls, nullptr, nullptr);
                if (cs == INVALID_SOCKET)
                {
                    break;
                }
                CredHandle cred{};
                CtxtHandle ctx{};
                bool hasCtx = false;
                if (handshakeServer(cs, cred, ctx, hasCtx))
                {
                    {
                        std::lock_guard<std::mutex> lock(ioMutex);
                        activeSock   = cs;
                        activeCtx    = ctx;
                        hasActiveCtx = true;
                    }
                    setState(LinkState::Online);
                    readLoop(cs, ctx);
                    {
                        std::lock_guard<std::mutex> lock(ioMutex);
                        hasActiveCtx = false;
                        activeSock   = INVALID_SOCKET;
                    }
                    setState(LinkState::Connecting);
                }
                if (hasCtx)
                {
                    DeleteSecurityContext(&ctx);
                }
                FreeCredentialsHandle(&cred);
                ::closesocket(cs);
            }
            {
                std::lock_guard<std::mutex> lock(ioMutex);
                if (listenSock == ls)
                {
                    listenSock = INVALID_SOCKET;
                    ::closesocket(ls);
                }
            }
        }
        else
        {
            const SOCKET cs = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (cs == INVALID_SOCKET)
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
                ::closesocket(cs);
                setState(LinkState::Offline);
                return;
            }
            CredHandle cred{};
            CtxtHandle ctx{};
            bool hasCtx = false;
            if (handshakeClient(cs, cred, ctx, hasCtx))
            {
                {
                    std::lock_guard<std::mutex> lock(ioMutex);
                    activeSock   = cs;
                    activeCtx    = ctx;
                    hasActiveCtx = true;
                }
                setState(LinkState::Online);
                readLoop(cs, ctx);
                {
                    std::lock_guard<std::mutex> lock(ioMutex);
                    hasActiveCtx = false;
                    activeSock   = INVALID_SOCKET;
                }
            }
            if (hasCtx)
            {
                DeleteSecurityContext(&ctx);
            }
            FreeCredentialsHandle(&cred);
            ::closesocket(cs);
            setState(LinkState::Offline);
        }
    }

    LanBridgeOptions options;
    os::socket::Runtime socketRuntime;
    HCERTSTORE memStore{nullptr};
    PCCERT_CONTEXT localCert{nullptr};
    std::string localFingerprint;
    std::string peerFingerprint;

    mutable std::mutex stateMutex;
    LinkState currentState{LinkState::Offline};
    BridgeMessageHandler messageHandler;
    BridgeLinkStateHandler linkHandler;

    std::mutex ioMutex;
    SOCKET listenSock{INVALID_SOCKET};
    SOCKET activeSock{INVALID_SOCKET};
    CtxtHandle activeCtx{};
    bool hasActiveCtx{false};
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
    return _impl->sendEncrypted(encodeNdjsonLine(message));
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
    return _impl->localCert != nullptr;
}

} // namespace tools::design::ipc
