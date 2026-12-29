**:gb: English** · [:fr: Français](README.fr.md)

# Object kit

`tools/design/objkit` provides `ObjKit`, a base class for components created
through Foundation's factory. It bundles access to the component's
`ApplicationServices`, configuration node, logger, event scheduler and generated
state machine frontend.

## Component setup

Derive a factory-created component from `ObjKit` and pass the application
services and its configuration node to the base constructor:

```cpp
class MyComponent : public tools::design::objkit::ObjKit
{
public:
    MyComponent(const tools::design::ApplicationServices& app,
                tools::design::config::Node node)
        : ObjKit(app, node)
    {
        needLogger();
        needScheduler();
    }
};
```

`services()` returns the shared application services, `config()` returns the
component's configuration node, and `shortName()` returns the final component
name from its configuration path.

## Logger

Call `needLogger()` to bind a logger to the component's short name. The optional
`LogLevel` configuration value is applied to that channel. If names collide,
`ObjKit` allocates a unique channel name. Access it with `logger()` after
`needLogger()`; calling `logger()` before setup is an error.

## Event scheduler

Call `needScheduler()` before using `scheduler()`. By default, `ObjKit` acquires
a shared scheduler from `SchedulerService`. A component can instead request an
exclusive scheduler with an explicit priority, scheduling policy and CPU
affinity. If its configuration contains an `EventScheduler` factory entry,
`ObjKit` uses that configured scheduler. An optional root `SchedulerPool`
configures shared scheduler capacity.

Both `needScheduler` overloads accept a minimum pending-event capacity. The
component setup fails if the acquired scheduler does not meet that requirement.

Before derived members used by queued callbacks are destroyed, cancel timers and
disconnect signals, then call `drainScheduler()`. It waits for queued work to
finish (5 seconds by default); on timeout it logs a warning and returns `false`.
The base destructor releases the scheduler handle, but derived destructors must
drain at the appropriate point in their own teardown.

## Generated state machines

`needStateMachine(machine)` ensures the component has a scheduler, creates a
`FrontEnd` and constructs the machine if the supplied `unique_ptr` is empty.
After assigning the pilot's owner pointer, call `startStateMachine(machine)` to
schedule its start on the event-scheduler thread. `frontEnd()` exposes the
frontend used for event scheduling and timeout management.
