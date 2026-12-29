**:gb: English** · [:fr: Français](README.fr.md)

# `tools/design/resilience`

This package provides transport-agnostic resilience primitives used by `os/serport`, `os/socket`, and `tools/design/ipc`:

- `ConnectionState`: lifecycle states (`Connected`, `Disconnected`, `Reconnecting`).
- `ResilienceConfig` and `loadResilienceConfig(node)`: parses the optional `"Resilience"` JSON block using Foundation `util::chrono::Delay` values.
- `ReconnectPolicy`: capped exponential backoff and maximum retry count (`0` = unlimited).
- `ResilienceMonitor`: activity tracking, heartbeat scheduling, watchdog expiration, and `stateChanged` signal.

## Optional JSON configuration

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
