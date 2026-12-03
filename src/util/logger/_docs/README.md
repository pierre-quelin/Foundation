**:gb: English** · [:fr: Français](README.fr.md)

# Logger

The `util/logger` package provides Foundation's logging service and logger-channel
abstraction over `spdlog`.

## Contents

- `LogService` — owns the configured sinks and registers named logger channels.
- `Logger` — writes messages to a named channel.
- `LoggerSinks` — helpers for console, file, output-stream and TCP sinks.
- `ILoggerCtrl` — interface for remote logger control.
- `TcpLoggerHub` — exposes a live trace stream and control commands over TCP.

Each application owns a `LogService` instance through `ApplicationServices::logs`.
Logger channels may be configured independently and receive the same configured sinks.

## `logger_client` graphical user interface for the logger

[logger_client](https://github.com/pierre-quelin/logger_client) is a Python and
PySide6 desktop application for viewing and controlling logs from Foundation
applications. It connects to `TcpLoggerHub` over two TCP ports: the trace port
(default `8023`) and the following port for commands (default `8024`).

The client provides:

- a live trace console that follows new messages while the view is at the bottom,
  and lets users browse history without interrupting that view;
- severity highlighting and local filters by severity and module, including
  multi-module selection and module search;
- remote per-module log-level controls through the command channel.

The command channel supports `gll` (get log levels), `sll <module> <level>` (set
a module's log level), and `help`. Responses end with a line containing only
`.`. The wire contract is documented in
[`LoggerProtocol.abnf`](../_Controller/_docs/LoggerProtocol.abnf).

The TCP protocol is unencrypted and unauthenticated; expose the logger server
only on trusted networks.
