**:gb: English** · [:fr: Français](README.fr.md)

# Foundation IPC & Unified Bridge (`tools::design::ipc`)

## Overview

- **`BridgeProtocol`** (`BridgeProtocol.hpp`): unified NDJSON v1 envelope (`domain`, `type`, `id`, `op`, `status`, `payload`) shared across `serport`, `io`, `hal`, `sam`, `ticketing`, and `sys` bridges.
- **`IBridgeTransport` / `BridgeSession`** (`IBridgeTransport.hpp`, `BridgeSession.hpp`): transport-agnostic bidirectional interface + synchronous `request()`/`reply()` correlator and `LoopbackBridgeTransport` for unit tests.
- **`TlsPairing`** (`TlsPairing.hpp`): LocalSend-style SHA-256 fingerprint normalization, deterministic 6-digit visual pairing code, QR JSON payload, and `PinnedPeerStore` (TOFU).
- **`LanBridgeTransport`** (`LanBridgeTransport.hpp`): TCP + OS-native TLS/mTLS transport.

## Security & OS-Managed TLS (Important)

- **`LanBridgeTransport` delegates TLS/mTLS to the host OS** so security patches are handled automatically without vendoring any cryptographic library:
  - **Windows**: **Schannel / CryptoAPI / CNG** (`_windows/SchannelBridgeTransport.cpp`, patched via Windows Update).
  - **Linux (Debian)**: **system `libssl` / `libcrypto`** (`_linux/OpenSslBridgeTransport.cpp`, patched via `apt`).
  - **Android (`arm64-v8a`, API 24+)**: **Conscrypt (`SSLSocket` / `SSLServerSocket`) + `AndroidKeyStore`** over JNI (`_android/JniBridgeTransport.cpp`, `_android/AndroidTlsBridgeOps.hpp`, `_android/AndroidTlsBridgeHelper.kt`, and `_android/proguard-rules.pro`, patched via Android / Google Play System Updates). The host app registers the companion instance at startup via `registerAndroidTlsRuntime(vm, helperInstance)`.
- **Vigilance point — `TransportByMqtt` (Eclipse Paho MQTT)**:
  - `paho.mqtt.c` **does not support Windows Schannel or Conscrypt**; its `ssl://` mode (`PAHO_WITH_SSL=ON`) requires **OpenSSL**.
  - On **Linux**, system `libssl-dev` enables `ssl://` automatically.
  - On **Windows** and **Android** (where no third-party OpenSSL is bundled), `TransportByMqtt` falls back to cleartext `tcp://` unless an OpenSSL installation is provided. Prefer `LanBridgeTransport` when OS-managed TLS updates are required.

## Unit Tests (Android Backend)

- **Host C++ (`foundation_android_bridge_utests`)**: `tests/tools/design/ipc/android_jni_bridge_test.cpp` exercises `LanBridgeTransport` against a fake `AndroidTlsBridgeOps` (uninitialized runtime, `LinkState` transitions, NDJSON framing, normalized SHA-256 pairing metadata, and handshake failure).
- **Desktop JVM (JUnit)**: `tests/tools/design/ipc/AndroidTlsBridgeHelperTest.kt` covers PEM bundle parsing, the combined `X509TrustManager` (system + PEM bundle + TOFU), and TLS/mTLS loopback over `127.0.0.1` including immediate `readLine()` unblock on `close()`.
