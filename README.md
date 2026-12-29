**:gb: English** · [:fr: Français](README.fr.md)

# Foundation

Foundation provides a configuration-oriented C++ framework for building applications.

_"Rendez à César ce qui est à César, et à Jess ce qui est à Dieu"_<br>
_Encore merci aux "Rois du désert" (1999) et à leur Dieu sans qui tout ceci n'existerait pas._

## Benefits

- **Clear separation:** framework orchestration stays separate from specialized behavior.
- **Standardization and reuse:** the framework provides a common foundation designed to meet the needs common across products. Projects configure it rather than modify it, reducing product-specific variants and simplifying evolution and maintenance.
- **Extensible architecture:** shared code can accommodate new components while preserving, as far as possible, the configuration of existing projects.

### Points to consider

- Configuration directly influences application behavior: validate it, and explicitly authorize the components that may be instantiated.
- Configuration errors, missing dependencies or incompatibilities can cause runtime failures.
- Component interactions, lifecycles and compatibility should be documented and tested.

## Package documentation

Foundation is organized as a tree of configuration-oriented packages. Links marked
**Documentation** point to package-specific documentation.

- [`src/`](src/)
  - **Utilities**
    - [`util/chrono`](src/util/chrono/) — delays, dates and clock abstractions
    - [`util/json`](src/util/json/) — JSON support
    - [`util/logger`](src/util/logger/) — logging infrastructure
      - [Documentation](src/util/logger/_docs/README.md)
      - [Desktop client: `logger_client`](https://github.com/pierre-quelin/logger_client)
  - **Design services**
    - [`tools/design/config`](src/tools/design/config/) — local JSON configuration, nodes and platform overlays
      - [Documentation](src/tools/design/config/_docs/README.md)
    - [`tools/design/factory`](src/tools/design/factory/) — configuration-driven factory and object lifecycle
      - [Documentation](src/tools/design/factory/_docs/README.md)
    - [`tools/design/db`](src/tools/design/db/) — database and migration abstractions
      - [Documentation](src/tools/design/db/_docs/README.md)
    - [`tools/design/ipc`](src/tools/design/ipc/) — event bus, communication transports, and TLS LAN bridges
    - [`tools/design/objkit`](src/tools/design/objkit/) — shared object services
      - [Documentation](src/tools/design/objkit/_docs/README.md)
    - [`tools/design/resilience`](src/tools/design/resilience/) — exponential backoff reconnection, timeouts, heartbeats, and watchdog
      - [Documentation](src/tools/design/resilience/_docs/README.md)
    - [`tools/design/scheduler`](src/tools/design/scheduler/) — scheduling and delayed events
    - [`tools/design/signal`](src/tools/design/signal/) — signal and slot support
    - [`tools/design/statemachine`](src/tools/design/statemachine/) — state-machine parsing and C++ generation
      - [Documentation](src/tools/design/statemachine/_docs/README.md)
      - [Schema documentation](src/tools/design/statemachine/_schemas/README.md)
      - [Desktop designer: `statemachine_designer`](https://github.com/pierre-quelin/statemachine_designer)
    - [`tools/design/time`](src/tools/design/time/) — time requests and time managers
  - **Operating-system services**
    - [`os/env`](src/os/env/) — portable environment variable lookup
    - [`os/startup`](src/os/startup/) — startup and logger configuration
    - [`os/sync`](src/os/sync/) — mutexes and semaphores
    - [`os/thread`](src/os/thread/) — threads and CPU affinity
    - [`os/timer`](src/os/timer/) — timers and driven timing
    - [`os/serport`](src/os/serport/) — serial-port abstraction and EventBus bridge
      - [Documentation](src/os/serport/_docs/README.md)
    - [`os/smartcard`](src/os/smartcard/) — smart-card reader abstraction (PC/SC) and CCID protocol
      - [Documentation](src/os/smartcard/_docs/README.md)
    - [`os/socket`](src/os/socket/) — TCP and UDP sockets
      - [Documentation](src/os/socket/_docs/README.md)
  - **Protocols**
    - [`protocol/i2c`](src/protocol/i2c/) — I2C protocol support
      - [Documentation](src/protocol/i2c/_docs/README.md)
    - [`protocol/serial`](src/protocol/serial/) — serial protocol support
      - [`iso1745`](src/protocol/serial/iso1745/) — ISO 1745 serial framing protocol
        - [Documentation](src/protocol/serial/iso1745/_docs/README.md)
    - [`protocol/usb`](src/protocol/usb/) — USB protocol and AOA transport support
  - **Hardware abstraction**
    - [`io/adc`](src/io/adc/) — analog inputs
    - [`io/board`](src/io/board/) — board interfaces
    - [`io/in`](src/io/in/) — digital inputs
    - [`io/led`](src/io/led/) — LED interfaces
    - [`io/out`](src/io/out/) — digital outputs
    - [`io/pwm`](src/io/pwm/) — PWM outputs
  - **Actuators and sensors**
    - [`actsens/solenoid`](src/actsens/solenoid/) — solenoid actuators
  - **Drivers**
    - [`driver/board`](src/driver/board/) — board implementations
      - [`EsploraBoard`](src/driver/board/_EsploraBoard/)
        - [Documentation](src/driver/board/_EsploraBoard/_docs/README.md)
    - [`driver/chip`](src/driver/chip/) — chip implementations
      - [`MCP2221`](src/driver/chip/_MCP2221/)
        - [Documentation](src/driver/chip/_MCP2221/_docs/README.md)
      - [`PCA9539`](src/driver/chip/_PCA9539/)
        - [Documentation](src/driver/chip/_PCA9539/_docs/README.md)
      - [`PCA9633`](src/driver/chip/_PCA9633/)
        - [Documentation](src/driver/chip/_PCA9633/_docs/README.md)
      - [`PCA9635`](src/driver/chip/_PCA9635/)
        - [Documentation](src/driver/chip/_PCA9635/_docs/README.md)
  - **Development tools**
    - [`tools/statemachine_gen`](src/tools/statemachine_gen/) — state-machine source generator
    - [`sample/statemachine`](src/sample/statemachine/) — state-machine example

Package documentation follows `_docs/README.md` and `_docs/README.fr.md` when package
documentation is available. The state-machine schemas are an exception: they are documented
beside their JSON schema files.

## License

This project is licensed under the **GNU Lesser General Public License v3.0** (LGPL-3.0).

For the full license text, see: https://www.gnu.org/licenses/lgpl-3.0.txt

Exception: src/tools/design/statemachine/_schemas/foundation-smd-X.schema.json is licensed under the MIT License. See _schemas/LICENSE-MIT. All other files remain under LGPL-3.0.

Alternative commercial licensing (e.g., static linking without LGPL-3.0 relinking obligations) is available upon request from the copyright holder. Contributions are accepted under the [Contributor License Agreement (CLA)](CLA.md).
