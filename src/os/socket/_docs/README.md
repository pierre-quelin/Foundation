**:gb: English** · [:fr: Français](README.fr.md)

# Sockets (`os::socket`)

- **Construction-time wire logger**: `Socket`, `TcpSocket::listen`, `TcpSocket::accept`, `UdpSocket::bind`, and `UdpSocket::open` accept an optional `std::unique_ptr<util::logger::Logger> wireLogger = nullptr` with no runtime setter, avoiding concurrent reassignment Races.
- **Lazy TX/RX wire tracing**: Completed `sendAll`, `recv`, `sendTo`, and `recvFrom` transfers invoke `Logger::traceWire(...)` only when the channel is at `TRACE` level.
