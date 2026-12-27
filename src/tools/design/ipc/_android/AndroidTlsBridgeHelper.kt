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

    private val extraTrustedCerts: List<X509Certificate> = extraTrustedPem
        ?.takeIf { it.isNotBlank() }
        ?.let { loadPemCertificates(it) }
        .orEmpty()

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
            if (role == ROLE_SERVER) {
                openServer(sslContext, host, port, serviceName)
            } else {
                openClient(sslContext, host, port, serviceName)
            }
        } catch (_: Exception) {
            close()
            false
        }
    }

    private fun openServer(
        sslContext: SSLContext,
        host: String,
        port: Int,
        serviceName: String,
    ): Boolean {
        val server = (sslContext.serverSocketFactory.createServerSocket() as SSLServerSocket).apply {
            reuseAddress = true
            bind(InetSocketAddress(host.ifBlank { "0.0.0.0" }, port))
            wantClientAuth = keyManagers.isNotEmpty()
        }
        activeServerSocket.set(server)
        val serverSocket = server.accept() as SSLSocket
        server.close()
        activeServerSocket.compareAndSet(server, null)

        serverSocket.tcpNoDelay = true
        serverSocket.soTimeout = handshakeTimeoutMs
        serverSocket.startHandshake()
        serverSocket.soTimeout = 0

        val serverPeerCert = serverSocket.session.peerCertificates
            .firstOrNull() as? X509Certificate
        peerFingerprintRef.set(serverPeerCert?.let(::sha256Hex).orEmpty())

        reader = BufferedReader(InputStreamReader(serverSocket.inputStream, StandardCharsets.UTF_8))
        writer = BufferedWriter(OutputStreamWriter(serverSocket.outputStream, StandardCharsets.UTF_8))
        activeSocket.set(serverSocket)
        return serviceName.length >= 0
    }

    private fun openClient(
        sslContext: SSLContext,
        host: String,
        port: Int,
        serviceName: String,
    ): Boolean {
        val rawSocket = java.net.Socket()
        rawSocket.connect(InetSocketAddress(host, port), connectTimeoutMs)
        val clientSocket = sslContext.socketFactory.createSocket(rawSocket, host, port, true) as SSLSocket
        val clientParams = clientSocket.getSSLParameters()
        clientParams.setEndpointIdentificationAlgorithm("HTTPS")
        clientSocket.setSSLParameters(clientParams)

        clientSocket.tcpNoDelay = true
        clientSocket.soTimeout = handshakeTimeoutMs
        clientSocket.startHandshake()
        clientSocket.soTimeout = 0

        val clientPeerCert = clientSocket.session.peerCertificates
            .firstOrNull() as? X509Certificate
        peerFingerprintRef.set(clientPeerCert?.let(::sha256Hex).orEmpty())

        reader = BufferedReader(InputStreamReader(clientSocket.inputStream, StandardCharsets.UTF_8))
        writer = BufferedWriter(OutputStreamWriter(clientSocket.outputStream, StandardCharsets.UTF_8))
        activeSocket.set(clientSocket)
        return serviceName.length >= 0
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
        val combinedKeyStore = KeyStore.getInstance(KeyStore.getDefaultType()).apply {
            load(null, null)
            var idx = 0
            defaultSystemTrustManager().acceptedIssuers.forEach { cert ->
                setCertificateEntry("sys-ca-${idx++}", cert)
            }
            extraTrustedCerts.forEach { cert ->
                val matchesPin = normalizedPins.isEmpty() ||
                    !allowPinnedPeer ||
                    normalizedPins.any { pin ->
                        MessageDigest.isEqual(
                            sha256Hex(cert).toByteArray(StandardCharsets.US_ASCII),
                            pin.toByteArray(StandardCharsets.US_ASCII),
                        )
                    }
                if (matchesPin) {
                    setCertificateEntry("app-ca-${idx++}", cert)
                }
            }
        }
        val tmf = TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm()).apply {
            init(combinedKeyStore)
        }
        return SSLContext.getInstance("TLS").apply {
            init(
                keyManagers.ifEmpty { null },
                tmf.trustManagers,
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

