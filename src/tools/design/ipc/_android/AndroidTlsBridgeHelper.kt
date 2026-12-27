package com.pierrequelin.foundation

import java.io.BufferedReader
import java.io.BufferedWriter
import java.io.ByteArrayInputStream
import java.io.IOException
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import java.net.InetSocketAddress
import java.nio.charset.StandardCharsets
import java.security.KeyStore
import java.security.MessageDigest
import java.security.SecureRandom
import java.security.cert.CertificateException
import java.security.cert.CertificateFactory
import java.security.cert.X509Certificate
import java.util.concurrent.atomic.AtomicReference
import javax.net.ssl.KeyManager
import javax.net.ssl.KeyManagerFactory
import javax.net.ssl.SSLContext
import javax.net.ssl.SSLServerSocket
import javax.net.ssl.SSLSocket
import javax.net.ssl.TrustManager
import javax.net.ssl.TrustManagerFactory
import javax.net.ssl.X509TrustManager

/**
 * OS-managed TLS/mTLS helper invoked via JNI from LanBridgeTransport (_android/JniBridgeTransport.cpp).
 *
 * Uses standard javax.net.ssl / java.security APIs (Conscrypt + AndroidKeyStore on Android,
 * standard JSSE provider on desktop JVM unit tests).
 */
class AndroidTlsBridgeHelper(
    private val keyManagers: Array<KeyManager> = emptyArray(),
    private val localCertificate: X509Certificate? = null,
    extraTrustedPem: String? = null,
    pinnedPeerSha256: Set<String> = emptySet(),
    private val connectTimeoutMs: Int = 5_000,
    private val handshakeTimeoutMs: Int = 5_000,
) {
    private val normalizedPins: Set<String> = pinnedPeerSha256
        .map { it.replace(":", "").trim().uppercase() }
        .filter { it.length == 64 }
        .toSet()

    private val activeServerSocket = AtomicReference<SSLServerSocket?>(null)
    private val activeSocket = AtomicReference<SSLSocket?>(null)
    private val peerFingerprintRef = AtomicReference("")
    private val writeLock = Any()

    @Volatile
    private var reader: BufferedReader? = null

    @Volatile
    private var writer: BufferedWriter? = null

    private val extraTrustManager: X509TrustManager? = extraTrustedPem
        ?.takeIf { it.isNotBlank() }
        ?.let { buildTrustManagerFromPem(it) }

    fun isReady(): Boolean = true

    fun open(
        role: Int,
        host: String,
        port: Int,
        serviceName: String,
        allowTrustOnFirstUse: Boolean,
    ): Boolean {
        close()
        return try {
            val sslContext = buildSslContext(allowTrustOnFirstUse)
            val socket = if (role == ROLE_SERVER) {
                val server = (sslContext.serverSocketFactory.createServerSocket() as SSLServerSocket).apply {
                    reuseAddress = true
                    bind(InetSocketAddress(host.ifBlank { "0.0.0.0" }, port))
                    wantClientAuth = keyManagers.isNotEmpty()
                }
                activeServerSocket.set(server)
                (server.accept() as SSLSocket).also {
                    server.close()
                    activeServerSocket.compareAndSet(server, null)
                }
            } else {
                (sslContext.socketFactory.createSocket() as SSLSocket).apply {
                    connect(InetSocketAddress(host, port), connectTimeoutMs)
                }
            }

            socket.tcpNoDelay = true
            socket.soTimeout = handshakeTimeoutMs
            socket.startHandshake()
            socket.soTimeout = 0

            val peerCert = socket.session.peerCertificates
                .firstOrNull() as? X509Certificate
            peerFingerprintRef.set(peerCert?.let(::sha256Hex).orEmpty())

            reader = BufferedReader(InputStreamReader(socket.inputStream, StandardCharsets.UTF_8))
            writer = BufferedWriter(OutputStreamWriter(socket.outputStream, StandardCharsets.UTF_8))
            activeSocket.set(socket)
            serviceName.length >= 0
        } catch (_: Exception) {
            close()
            false
        }
    }

    fun close() {
        val srv = activeServerSocket.getAndSet(null)
        if (srv != null) {
            try {
                srv.close()
            } catch (_: IOException) {
            }
        }
        val sock = activeSocket.getAndSet(null)
        if (sock != null) {
            try {
                sock.close()
            } catch (_: IOException) {
            }
        }
        reader = null
        writer = null
    }

    fun sendLine(ndjsonLine: String): Boolean {
        val out = writer ?: return false
        return try {
            synchronized(writeLock) {
                out.write(ndjsonLine)
                if (!ndjsonLine.endsWith('\n')) {
                    out.newLine()
                }
                out.flush()
            }
            true
        } catch (_: IOException) {
            false
        }
    }

    fun readLine(): String? {
        val currentReader = reader ?: return null
        return try {
            currentReader.readLine()
        } catch (_: IOException) {
            null
        }
    }

    fun localSha256Fingerprint(): String = localCertificate?.let(::sha256Hex).orEmpty()

    fun lastPeerFingerprint(): String = peerFingerprintRef.get()

    private fun buildSslContext(allowPinnedPeer: Boolean): SSLContext {
        val systemTm = defaultSystemTrustManager()
        val combinedTm = CombinedX509TrustManager(
            systemTrustManager = systemTm,
            extraTrustManager = extraTrustManager,
            pinnedSha256 = if (allowPinnedPeer) normalizedPins else emptySet(),
        )
        return SSLContext.getInstance("TLS").apply {
            init(
                keyManagers.ifEmpty { null },
                arrayOf<TrustManager>(combinedTm),
                SecureRandom(),
            )
        }
    }

    companion object {
        const val ROLE_SERVER: Int = 0
        const val ROLE_CLIENT: Int = 1

        fun sha256Hex(cert: X509Certificate): String {
            val digest = MessageDigest.getInstance("SHA-256").digest(cert.encoded)
            val sb = StringBuilder(digest.size * 2)
            for (b in digest) {
                sb.append(String.format("%02X", b.toInt() and 0xFF))
            }
            return sb.toString()
        }

        fun loadPemCertificates(pem: String): List<X509Certificate> {
            val trimmed = pem.trim()
            if (!trimmed.contains("-----BEGIN CERTIFICATE-----") ||
                !trimmed.contains("-----END CERTIFICATE-----")
            ) {
                throw CertificateException("Malformed or truncated PEM certificate bundle")
            }
            val factory = CertificateFactory.getInstance("X.509")
            val parsed = factory
                .generateCertificates(ByteArrayInputStream(trimmed.toByteArray(StandardCharsets.UTF_8)))
                .filterIsInstance<X509Certificate>()
            if (parsed.isEmpty()) {
                throw CertificateException("No X.509 certificates found in PEM bundle")
            }
            return parsed
        }

        fun buildTrustManagerFromPem(pem: String): X509TrustManager {
            val certs = loadPemCertificates(pem)
            val ks = KeyStore.getInstance(KeyStore.getDefaultType()).apply {
                load(null, null)
                certs.forEachIndexed { idx, cert ->
                    setCertificateEntry("app-ca-$idx", cert)
                }
            }
            val tmf = TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm()).apply {
                init(ks)
            }
            return tmf.trustManagers.filterIsInstance<X509TrustManager>().first()
        }

        fun keyManagersFromKeyStore(keyStore: KeyStore, password: CharArray): Array<KeyManager> {
            val kmf = KeyManagerFactory.getInstance(KeyManagerFactory.getDefaultAlgorithm()).apply {
                init(keyStore, password)
            }
            return kmf.keyManagers
        }

        private fun defaultSystemTrustManager(): X509TrustManager {
            val tmf = TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm()).apply {
                init(null as KeyStore?)
            }
            return tmf.trustManagers.filterIsInstance<X509TrustManager>().first()
        }
    }
}

internal class CombinedX509TrustManager(
    private val systemTrustManager: X509TrustManager,
    private val extraTrustManager: X509TrustManager?,
    private val pinnedSha256: Set<String>,
) : X509TrustManager {
    override fun checkClientTrusted(chain: Array<X509Certificate>, authType: String) {
        verifyChain(chain, authType, isServer = false)
    }

    override fun checkServerTrusted(chain: Array<X509Certificate>, authType: String) {
        verifyChain(chain, authType, isServer = true)
    }

    override fun getAcceptedIssuers(): Array<X509Certificate> {
        val sys = systemTrustManager.acceptedIssuers
        val extra = extraTrustManager?.acceptedIssuers ?: emptyArray()
        return sys + extra
    }

    private fun verifyChain(chain: Array<X509Certificate>, authType: String, isServer: Boolean) {
        var lastError: CertificateException? = null
        if (extraTrustManager != null) {
            try {
                if (isServer) {
                    extraTrustManager.checkServerTrusted(chain, authType)
                } else {
                    extraTrustManager.checkClientTrusted(chain, authType)
                }
                return
            } catch (e: CertificateException) {
                lastError = e
            }
        }
        try {
            if (isServer) {
                systemTrustManager.checkServerTrusted(chain, authType)
            } else {
                systemTrustManager.checkClientTrusted(chain, authType)
            }
            return
        } catch (e: CertificateException) {
            lastError = e
        }
        if (pinnedSha256.isNotEmpty() && chain.isNotEmpty()) {
            val leaf = chain[0]
            leaf.checkValidity()
            val actual = AndroidTlsBridgeHelper.sha256Hex(leaf).toByteArray(StandardCharsets.US_ASCII)
            val matched = pinnedSha256.any { pin ->
                MessageDigest.isEqual(actual, pin.toByteArray(StandardCharsets.US_ASCII))
            }
            if (matched) {
                return
            }
        }
        throw lastError ?: CertificateException("Untrusted certificate chain")
    }
}
