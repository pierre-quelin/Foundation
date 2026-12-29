[:gb: English](README.md) · **:fr: Français**

# `tools/design/resilience`

Ce package fournit les primitives de résilience indépendantes du transport utilisées par `os/serport`, `os/socket` et `tools/design/ipc` :

- `ConnectionState` : cycle de vie (`Connected`, `Disconnected`, `Reconnecting`).
- `ResilienceConfig` et `loadResilienceConfig(node)` : lecture du bloc JSON optionnel `"Resilience"` avec des délais `util::chrono::Delay`.
- `ReconnectPolicy` : backoff exponentiel plafonné et limite maximale de tentatives (`0` = illimité).
- `ResilienceMonitor` : suivi d'activité, échéance de heartbeat, expiration de watchdog et signal `stateChanged`.

## Configuration JSON optionnelle

```json
{
  "Resilience": {
    "ReconnectInitial": "200ms",
    "ReconnectMax": "5s",
    "ReconnectBackoff": 2.0,
    "MaxRetries": 0,
    "IoTimeout": "500ms",
    "Heartbeat": "1s",
    "WatchdogTimeout": "3s"
  }
}
```
