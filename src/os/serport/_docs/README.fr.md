[:gb: English](README.md) · **:fr: Français**

# Port série (`os::serport`)

- **Driver direct (`os::serport::Serport`)** : implémente `ISerport` sans hériter de `factory::IObject`. Reçoit à la construction un `std::unique_ptr<util::logger::Logger>` optionnel (propriété exclusive et immuable).
- **Adaptateur fabrique (`os::serport::FactorySerport`)** : hérite de `tools::design::objkit::ObjKit` (première base) puis de `Serport`, récupère son canal via `needLogger("Serport")` et s'enregistre sous `"os::serport::FactorySerport"` (`os_serport_FactorySerport`).
- **Trace paresseuse TX/RX** : les appels `read` et `write` réussis invoquent `Logger::traceWire(...)` (dump intégral sur une ligne via `{:Xn}` par défaut, coût quasi nul sous `TRACE`).
