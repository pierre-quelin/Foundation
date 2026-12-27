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
  - **Android (`arm64-v8a`, API 24+)** : **Conscrypt (`SSLSocket` / `SSLServerSocket`) + `AndroidKeyStore`** via pont JNI (`_android/JniBridgeTransport.cpp`, `_android/AndroidTlsBridgeOps.hpp`, `_android/AndroidTlsBridgeHelper.kt` et `_android/proguard-rules.pro`, mis à jour via Android / Google Play System Updates). L'application enregistre l'instance compagnon au démarrage via `registerAndroidTlsRuntime(vm, helperInstance)`.
- **Point de vigilance — `TransportByMqtt` (Eclipse Paho MQTT)** :
  - `paho.mqtt.c` **ne supporte pas Windows Schannel ni Conscrypt** ; son mode `ssl://` (`PAHO_WITH_SSL=ON`) exige **OpenSSL**.
  - Sous **Linux**, le paquet système `libssl-dev` active `ssl://` automatiquement.
  - Sous **Windows** et **Android** (où aucun OpenSSL tiers n'est embarqué), `TransportByMqtt` reste en `tcp://` en clair si OpenSSL n'est pas fourni. Privilégier `LanBridgeTransport` lorsque la gestion des failles TLS doit rester entièrement confiée à l'OS.

## Tests unitaires (backend Android)

- **Hôte C++ (`foundation_android_bridge_utests`)** : `tests/tools/design/ipc/android_jni_bridge_test.cpp` teste `LanBridgeTransport` via un faux `AndroidTlsBridgeOps` (runtime non initialisé, transitions `LinkState`, cadrage NDJSON, métadonnées d'appairage SHA-256 et échec de handshake).
- **JVM desktop (JUnit)** : `tests/tools/design/ipc/AndroidTlsBridgeHelperTest.kt` valide le parsing PEM, le `X509TrustManager` combiné (système + bundle PEM + TOFU) et la boucle loopback TLS/mTLS sur `127.0.0.1` avec déblocage immédiat de `readLine()` sur `close()`.
