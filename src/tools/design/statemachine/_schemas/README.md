# Foundation State Machine Design Schemas

**:gb: English** · [:fr: Français](README.fr.md)

| File | Purpose |
|------|---------|
| [`foundation-smd-5.schema.json`](foundation-smd-5.schema.json) | Active schema for design files using `$schema: "foundation-smd-5"` |
| [`archive/foundation-smd-4.schema.json`](archive/foundation-smd-4.schema.json) | Archived SMD4 schema, retained for historical reference and no longer supported |

## Source and license

The canonical SMD5 schema is maintained in this directory of the Foundation
repository. Statemachine Designer keeps a copy to validate designs while
editing; that copy must remain synchronized with the Foundation schema.

The active and archived schema files are licensed under the MIT License, as
indicated by their `SPDX-License-Identifier`. See [`LICENSE-MIT`](LICENSE-MIT)
for the full license text. This exception applies only to the schema files;
the rest of Foundation remains under the GNU Lesser General Public License
v3.0 (LGPL-3.0).

## Notes

- `.smd` files use `"$schema": "foundation-smd-5"` as the format-version identifier.
- The schema file's `$schema` field identifies the JSON Schema Draft 2020-12 meta-schema.
- The document root is a synthetic state group, not a UML state. It defines `initial` and `states`; each composite state selects its initial state from its direct children. A leaf state has no `initial` field.
- Parallel regions are not part of this format.
- The schema validates structure and keywords. `SmdParser` also checks semantic rules, including the existence of initial states and targets, the order of the `^check` phase, and timers. SMD4 is no longer supported.

## Evaluation order

For each state, event transitions retain their order in `events`, followed by
completion transitions in `guards`. Nested-state transitions precede their
composite-state transitions, so the most specific active state has priority.
The first matching transition wins. Guard expressions support `!`, `&&`, `||`,
and parentheses; predicate methods are invoked left-to-right in source order
with C++ short-circuit semantics. An `else` branch reuses the guard evaluation,
and an action attached to a guarded completion transition runs only for its
`to` branch.

## Validation

From the Foundation repository root, with the Python `jsonschema` package
installed:

```bash
python -c "import json,jsonschema; jsonschema.validate(json.load(open('src/sample/statemachine/MyDevice.smd')), json.load(open('src/tools/design/statemachine/_schemas/foundation-smd-5.schema.json')))"
```

Statemachine Designer also uses the SMD5 schema to validate designs while
editing.
