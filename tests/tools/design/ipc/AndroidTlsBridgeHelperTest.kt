package com.pierrequelin.foundation

import java.io.ByteArrayInputStream
import java.net.ServerSocket
import java.security.KeyStore
import java.security.cert.CertificateException
import java.security.cert.X509Certificate
import java.util.Base64
import java.util.concurrent.CountDownLatch
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicReference
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test

class AndroidTlsBridgeHelperTest {

    private data class SelfSignedIdentity(
        val keyStore: KeyStore,
        val password: CharArray,
        val cert: X509Certificate,
        val pem: String,
    )

    private fun generateSelfSigned(alias: String, cn: String): SelfSignedIdentity {
        val tmpFile = kotlin.io.path.createTempFile(prefix = alias, suffix = ".p12").toFile()
        tmpFile.delete()
        val password = "changeit".toCharArray()
        val javaHome = System.getProperty("java.home")
        val exeName = if (System.getProperty("os.name").lowercase().contains("win")) "keytool.exe" else "keytool"
        val keytoolPath = java.io.File(javaHome, "bin/$exeName").absolutePath
        val proc = ProcessBuilder(
            keytoolPath,
            "-genkeypair",
            "-alias", alias,
            "-keyalg", "EC",
            "-groupname", "secp256r1",
            "-sigalg", "SHA256withECDSA",
            "-dname", "CN=$cn",
            "-ext", "SAN=IP:127.0.0.1",
            "-validity", "7",
            "-storetype", "PKCS12",
            "-keystore", tmpFile.absolutePath,
            "-storepass", String(password),
            "-keypass", String(password),
        ).redirectErrorStream(true).start()
        val output = proc.inputStream.bufferedReader().readText()
        check(proc.waitFor() == 0) { "keytool failed: $output" }

        val ks = KeyStore.getInstance("PKCS12").apply {
            load(ByteArrayInputStream(tmpFile.readBytes()), password)
        }
        tmpFile.delete()

        val cert = ks.getCertificate(alias) as X509Certificate
        val b64 = Base64.getMimeEncoder(64, "\n".toByteArray()).encodeToString(cert.encoded)
        val pem = "-----BEGIN CERTIFICATE-----\n$b64\n-----END CERTIFICATE-----\n"
        return SelfSignedIdentity(ks, password, cert, pem)
    }

    @Test
    fun rejectsMalformedOrTruncatedPemBundle() {
        try {
            AndroidTlsBridgeHelper.loadPemCertificates("-----BEGIN CERTIFICATE-----\nMIIB")
            fail("Expected CertificateException for truncated PEM")
        } catch (_: CertificateException) {
            // Expected
        }
    }

    @Test
    fun acceptsValidPemAndRejectsUnknownPeerWhenTofuDisabled() {
        val trusted = generateSelfSigned("srv-trusted", "127.0.0.1")
        val untrusted = generateSelfSigned("srv-unknown", "127.0.0.1")
        val tm = AndroidTlsBridgeHelper.buildTrustManagerFromPem(trusted.pem)

        tm.checkServerTrusted(arrayOf(trusted.cert), "ECDHE_ECDSA")
        try {
            tm.checkServerTrusted(arrayOf(untrusted.cert), "ECDHE_ECDSA")
            fail("Expected CertificateException for unknown certificate")
        } catch (_: CertificateException) {
            // Expected
        }
    }

    @Test
    fun loopbackTlsExchangesFramesExposesFingerprintAndUnblocksOnClose() {
        val serverId = generateSelfSigned("srv", "127.0.0.1")
        val clientId = generateSelfSigned("cli", "android-client")
        val freePort = ServerSocket(0).use { it.localPort }

        val server = AndroidTlsBridgeHelper(
            keyManagers = AndroidTlsBridgeHelper.keyManagersFromKeyStore(serverId.keyStore, serverId.password),
            localCertificate = serverId.cert,
            extraTrustedPem = clientId.pem,
        )
        val client = AndroidTlsBridgeHelper(
            keyManagers = AndroidTlsBridgeHelper.keyManagersFromKeyStore(clientId.keyStore, clientId.password),
            localCertificate = clientId.cert,
            extraTrustedPem = serverId.pem,
        )

        val executor = Executors.newCachedThreadPool()
        try {
            val serverReady = executor.submit<Boolean> {
                server.open(
                    role = AndroidTlsBridgeHelper.ROLE_SERVER,
                    host = "127.0.0.1",
                    port = freePort,
                    serviceName = "FoundationLoopback",
                    allowTrustOnFirstUse = false,
                )
            }
            val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(5)
            var connected = false
            while (!connected && System.nanoTime() < deadline) {
                connected = client.open(
                    role = AndroidTlsBridgeHelper.ROLE_CLIENT,
                    host = "127.0.0.1",
                    port = freePort,
                    serviceName = "FoundationLoopback",
                    allowTrustOnFirstUse = false,
                )
                if (!connected) Thread.sleep(25)
            }
            assertTrue(connected)
            assertTrue(serverReady.get(5, TimeUnit.SECONDS))

            assertEquals(server.localSha256Fingerprint(), client.lastPeerFingerprint())
            assertEquals(client.localSha256Fingerprint(), server.lastPeerFingerprint())

            assertTrue(client.sendLine("""{"id":"1","op":"ping"}"""))
            assertEquals("""{"id":"1","op":"ping"}""", server.readLine())

            assertTrue(server.sendLine("""{"id":"1","op":"pong"}"""))
            assertEquals("""{"id":"1","op":"pong"}""", client.readLine())

            val readFinished = CountDownLatch(1)
            val blockedResult = AtomicReference<String?>("sentinel")
            executor.submit {
                blockedResult.set(client.readLine())
                readFinished.countDown()
            }
            Thread.sleep(100)
            client.close()
            assertTrue(readFinished.await(2, TimeUnit.SECONDS))
            assertNull(blockedResult.get())
            assertFalse(client.sendLine("""{"id":"2"}"""))
        } finally {
            client.close()
            server.close()
            executor.shutdownNow()
        }
    }
}
