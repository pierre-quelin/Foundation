# USB Protocol & Android Open Accessory (`protocol::usb`)

- **`UsbAoaTransport`** (`UsbAoaTransport.hpp`): implements `tools::design::ipc::IBridgeTransport` over **Android Open Accessory (AOA 2.0)** USB Bulk IN/OUT using NDJSON v1 framing.
- Works with **standard non-rooted Android devices** (no ADB / USB debugging required; Android switches to `VID=0x18D1`, `PID=0x2D00/0x2D01` after control requests `51/52/53` and opens `UsbManager.openAccessory()`).
- Hardware-free unit testing is supported via `IUsbAoaEndpoint`.
