[:gb: English](README.md) · **:fr: Français**

# Encapsulation série ISO/IEC 1745 (`protocol::serial::iso1745`)

- **`Iso1745Framing`** (`Iso1745Framing.hpp`) : encodeur et décodeur incrémental sans état implémentant l'encapsulation **ISO/IEC 1745** (*Basic Mode Control Procedures*) avec transparence `DLE` (*byte-stuffing*) et segmentation multi-blocs `ETX`/`ETB`.
- **`ControlByte`** : caractères de contrôle de transmission **ISO/IEC 646 / ISO/IEC 1745** fortement typés (`STX`, `ETX`, `EOT`, `ACK`, `DLE`, `DC1`, `DC2`, `NAK`, `ETB`).
- **`Iso1745Checksum`** (`Iso1745Checksum.hpp`) : **CRC-16/ARC** (polynôme `0xA001`, little-endian sur le fil) et LRC XOR **ISO 1155**.
- Tests unitaires sans matériel dans `tests/protocol/serial/iso1745/iso1745_protocol_test.cpp` (`iso1745_protocol_suite`).
