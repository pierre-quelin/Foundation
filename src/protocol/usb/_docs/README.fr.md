# Protocole USB & Android Open Accessory (`protocol::usb`)

- **`UsbAoaTransport`** (`UsbAoaTransport.hpp`) : implémente `tools::design::ipc::IBridgeTransport` sur **Android Open Accessory (AOA 2.0)** en USB Bulk IN/OUT avec trames NDJSON v1.
- Fonctionne sur **téléphone Android standard non rooté** (sans ADB / débogage USB ; Android bascule en `VID=0x18D1`, `PID=0x2D00/0x2D01` après les requêtes de contrôle `51/52/53` et ouvre `UsbManager.openAccessory()`).
- Testable sans matériel grâce à l'interface `IUsbAoaEndpoint`.
