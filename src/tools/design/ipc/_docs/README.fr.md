[:gb: English](README.md) · **:fr: Français**

# IPC Foundation & Bridge unifié (`tools::design::ipc`)

## Vue d'ensemble

- **`BridgeProtocol`** (`BridgeProtocol.hpp`) : enveloppe NDJSON v1 unifiée (`domain`, `type`, `id`, `op`, `status`, `payload`) partagée entre les bridges `serport`, `io`, `hal`, `sam`, `ticketing` et `sys`.
- **`IBridgeTransport` / `BridgeSession`** (`IBridgeTransport.hpp`, `BridgeSession.hpp`) : interface bidirectionnelle agnostique du transport + corrélateur synchrone `request()`/`reply()` et `LoopbackBridgeTransport` pour les tests unitaires.
- **`TlsPairing`** (`TlsPairing.hpp`) : normalisation d'empreinte SHA-256 façon LocalSend, code visuel à 6 chiffres, payload JSON QR et `PinnedPeerStore` (TOFU).
- **`LanBridgeTransport`** (`LanBridgeTransport.hpp`) : transport TCP + TLS/mTLS natif OS.

## Sécurité & TLS géré par l'OS (Point de vigilance)

- **`LanBridgeTransport` délègue TLS/mTLS au système d'exploitation** afin que les correctifs de sécurité soient gérés automatiquement sans embarquer de librairie cryptographique tierce :
  - **Windows** : **Schannel / CryptoAPI / CNG** (`_windows/SchannelBridgeTransport.cpp`, mis à jour via Windows Update).
  - **Linux (Debian)** : **`libssl` / `libcrypto` système** (`_linux/OpenSslBridgeTransport.cpp`, mis à jour via `apt`).
  - **Android** : **`SSLSocket` + `AndroidKeyStore`** (mis à jour via Android / Google Play System Updates).
- **Point de vigilance — `TransportByMqtt` (Eclipse Paho MQTT)** :
  - `paho.mqtt.c` **ne supporte pas Windows Schannel** ; son mode `ssl://` (`PAHO_WITH_SSL=ON`) exige **OpenSSL**.
  - Sous **Linux**, le paquet système `libssl-dev` active `ssl://` automatiquement.
  - Sous **Windows**, `TransportByMqtt` reste en `tcp://` en clair si OpenSSL n'est pas installé sur la machine. Privilégier `LanBridgeTransport` sous Windows lorsque la gestion des failles TLS doit rester entièrement confiée à l'OS.
