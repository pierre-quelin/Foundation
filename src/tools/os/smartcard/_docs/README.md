**:gb: English** · [:fr: Français](README.fr.md)

# PC/SC Smart Card Readers and CCID Protocol (`tools::os::smartcard`)

- **`ISmartCardReader` & `SmartCardReaderFactory`** (`SmartCardReaderFactory.hpp`): cross-platform smart card reader abstraction and factory for accessing connected readers.
- **`WinSCardReader`** (`_windows/WinSCardReader.h`): Windows backend built on the **WinSCard** (PC/SC) API for card detection, session management, and APDU exchange.
- **`CcidProtocol`** (`CcidProtocol.hpp`): USB **CCID** (*Integrated Circuit(s) Cards Interface Devices*) frame encoding/decoding and APDU command handling.
- Hardware-free unit tests are in `tests/tools/os/smartcard/ccid_protocol_test.cpp`.
