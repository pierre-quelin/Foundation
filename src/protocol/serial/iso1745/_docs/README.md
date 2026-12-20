**:gb: English** · [:fr: Français](README.fr.md)

# ISO/IEC 1745 Serial Framing (`protocol::serial::iso1745`)

- **`Iso1745Framing`** (`Iso1745Framing.hpp`): stateless encoder and incremental block decoder implementing **ISO/IEC 1745** (*Basic Mode Control Procedures*) framing with `DLE` byte-stuffing transparency and `ETX`/`ETB` multi-block segmentation.
- **`ControlByte`**: strongly typed **ISO/IEC 646 / ISO/IEC 1745** transmission control characters (`STX`, `ETX`, `EOT`, `ACK`, `DLE`, `DC1`, `DC2`, `NAK`, `ETB`).
- **`Iso1745Checksum`** (`Iso1745Checksum.hpp`): **CRC-16/ARC** (polynomial `0xA001`, little-endian on the wire) and **ISO 1155** XOR LRC.
- Hardware-free unit tests are in `tests/protocol/serial/iso1745/iso1745_protocol_test.cpp` (`iso1745_protocol_suite`).
