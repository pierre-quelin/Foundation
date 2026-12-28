[:gb: English](README.md) · **:fr: Français**

# Sockets (`os::socket`)

- **Logger injecté à la construction** : `Socket`, `TcpSocket::listen`, `TcpSocket::accept`, `UdpSocket::bind` et `UdpSocket::open` acceptent un `std::unique_ptr<util::logger::Logger> wireLogger = nullptr` sans setter à chaud, évitant tout accès concurrent sur le pointeur de logger.
- **Trace paresseuse TX/RX** : les transferts `sendAll`, `recv`, `sendTo` et `recvFrom` réussis n'appellent `Logger::traceWire(...)` que lorsque le canal est au niveau `TRACE`.
