[:gb: English](README.md) · **:fr: Français**

# Lecteurs de cartes à puce PC/SC et protocole CCID (`tools::os::smartcard`)

- **`ISmartCardReader` & `SmartCardReaderFactory`** (`SmartCardReaderFactory.hpp`) : abstraction multiplateforme des lecteurs de cartes à puce et fabrique d'accès aux lecteurs connectés.
- **`WinSCardReader`** (`_windows/WinSCardReader.h`) : implémentation Windows reposant sur l'API **WinSCard** (PC/SC) pour la détection de cartes, l'ouverture de sessions et l'échange d'APDU.
- **`CcidProtocol`** (`CcidProtocol.hpp`) : encodage et décodage des trames USB **CCID** (*Integrated Circuit(s) Cards Interface Devices*) et gestion des commandes APDU.
- Tests unitaires sans matériel dans `tests/tools/os/smartcard/ccid_protocol_test.cpp`.
