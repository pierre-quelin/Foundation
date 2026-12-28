**:gb: English** · [:fr: Français](README.fr.md)

# Serial Port (`os::serport`)

- **Direct driver (`os::serport::Serport`)**: Implements `ISerport` without inheriting from `factory::IObject`. Accepts an optional `std::unique_ptr<util::logger::Logger>` at construction (immutable exclusive ownership).
- **Factory wrapper (`os::serport::FactorySerport`)**: Inherits from `tools::design::objkit::ObjKit` (first base) and `Serport`, acquires its channel via `needLogger("Serport")`, and registers as `"os::serport::FactorySerport"` (`os_serport_FactorySerport`).
- **Lazy TX/RX wire tracing**: Completed `read` and `write` calls invoke `Logger::traceWire(...)` (`{:Xn}` single-line full dump by default, near-zero cost below `TRACE`).
