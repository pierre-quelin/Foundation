**:gb: English** · [:fr: Français](README.fr.md)

# State Machine

The `tools/design/statemachine` package provides the Foundation state-machine
design and runtime support.

## Components

- `SmdParser` — reads and validates `.smd` design files.
- `SmdPilotValidator` — checks the coherence of machine and pilot definitions.
- `StateMachineCppGenerator` — generates C++ code based on Boost.MSM.
- `StateMachinePlantUmlExporter` — exports state diagrams in PlantUML format.
- `FrontEnd` — schedules events, manages time requests and exposes the logger.
- `StateMachineBase` — base types shared by state-machine implementations.

The active design format is `foundation-smd-5`. Its canonical schema and
reference documentation are available in
[`../_schemas/README.md`](../_schemas/README.md).

## Graphical user interface: `statemachine_designer`

[statemachine_designer](https://github.com/pierre-quelin/statemachine_designer)
is a graphical interface for editing and visualizing Foundation state-machine
designs.

The application:

- edits designs stored as JSON in `.smd` files and keeps diagram layout and view
  settings in matching `.smv` files;
- validates designs against the Foundation `foundation-smd-5` schema;
- imports compatible PlantUML state diagrams (`.puml` or `.plantuml`);
- exports designs as PlantUML (`.puml`) or Mermaid (`.mmd`);
- exports the displayed diagram as PDF, SVG, or PNG, and copies diagram images
  or Mermaid/PlantUML text to the clipboard.

Foundation's [`statemachine_gen`](../../../statemachine_gen/) tool generates C++
code; code generation is not performed by the designer.
