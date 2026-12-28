**:gb: English** · [:fr: Français](README.fr.md)

# Configuration

The `tools/design/config` package loads and manages Foundation's JSON
configuration. Its main components are `IConfigCenter`, which owns a document,
and `Node`, a view on a node within that document.

## Load and save a configuration

`createLocal(path)` loads JSON from a file, while `createLocalFromString(json)`
parses a JSON string. The resulting local configuration center keeps the
document in memory; changes can be persisted with `save(path)`.

```cpp
using namespace tools::design::config;

auto center = createLocal("config.json");
Node root = center->root();
Node device = root.at("Device");
```

`root()` returns a view into the center's document, not an independent copy.
Keep the `ConfigCenterPtr` alive while using its nodes. `toJsonString()` returns
the current document as JSON text. Invalid JSON and file-open errors are
reported as exceptions.

The optional process-wide registry provides `install(center)`, `current()` and
`reset()`. `ApplicationServices::install` registers its configuration center
automatically; see the [factory guide](../../factory/_docs/README.md) for
application service setup.

## Navigate and inspect nodes

`Node` is a mutable view of a JSON subtree. `at("A/B")` navigates a slash- or
dot-separated path and throws if a path segment is missing. `contains(key)`
checks for an existing object member. `items()` enumerates an object as
key/node pairs; `size()` reports the size of an object or array.

Use `contains` before `operator[]` when a key may be absent:

```cpp
if (device.contains("Enabled"))
{
    const bool enabled = device["Enabled"].value<bool>();
}
```

For an object, `operator[]` creates a missing key with a null value. Thus, it is
not a non-mutating existence check. `toJson()` returns a deep copy of the
selected subtree.

`value<T>()`, `value_or(...)`, and `set_value(...)` provide typed access and
updates. JSON-native values not covered by Foundation's `ValueTraits` can be
read with `as<T>()`. For supported parameter types, optional-value behavior and
duration strings, see the [factory guide](../../factory/_docs/README.md).

## Platform-specific configuration

An object may provide common fields and a `Platform` map with per-platform
overrides:

```json
"Device": {
  "Name": "sensor",
  "Platform": {
    "Local": { "InstanceOf": "driver::LocalDevice" },
    "Remote": { "InstanceOf": "driver::RemoteDevice" }
  }
}
```

`PlatformResolvedNode` selects the branch matching the active platform name.
When the branch is an object, its fields shallowly override the common fields;
the `Platform` member is removed from the resolved result. A non-object branch
replaces the node. If no `Platform` member exists, the original node is used.
An empty platform name or a missing selected branch is an error.

Factory and EventBus boot helpers apply this resolution using
`ApplicationServices::platformName`. Object-reference syntax and factory
dependency wiring are documented separately in the
[factory guide](../../factory/_docs/README.md).

## JSON Schema validation

`SchemaValidator.{hpp,cpp}` validates object-rooted JSON configurations prior to factory instantiation against the Draft 2020-12 schema [`foundation-config.schema.json`](../_schemas/foundation-config.schema.json).

- `createLocal` / `load` and `createLocalFromString` / `parse` in `Config.hpp` validate object roots automatically and provide overloads accepting a custom schema and an `allowedInstanceOf` allowlist.
- `SchemaIssue::format()` reports `<file>:<json-pointer>: <message>` (missing required properties, type mismatches, invalid `LogLevel` enums, malformed or unauthorized `InstanceOf` / `Bridged` types).
- `Platform` overlay objects and recursive `Objects` subtrees are validated alongside top-level entries.

## Current scope

`LocalConfigCenter` is the implemented configuration center. The
`RemoteConfigCenter` header is only a placeholder; remote configuration is not
implemented.
