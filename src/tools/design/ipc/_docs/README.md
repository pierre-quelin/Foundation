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
  - **Android**: **`SSLSocket` + `AndroidKeyStore`** (patched via Android / Google Play System Updates).
- **Vigilance point — `TransportByMqtt` (Eclipse Paho MQTT)**:
  - `paho.mqtt.c` **does not support Windows Schannel**; its `ssl://` mode (`PAHO_WITH_SSL=ON`) requires **OpenSSL**.
  - On **Linux**, system `libssl-dev` enables `ssl://` automatically.
  - On **Windows**, `TransportByMqtt` falls back to cleartext `tcp://` unless a system OpenSSL installation is provided. Prefer `LanBridgeTransport` on Windows when OS-managed TLS updates are required.
