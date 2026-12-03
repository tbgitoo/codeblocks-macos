# Code::Blocks v2.0.1 - Windows Program Console (ConPTY backend)

## Status

Planning / in progress.

## Architectural decision

v2.0 ships the Program Console (PTY-based) on macOS as the integrated console mechanism for console-style Run/Debug.

v2.0.1 extends the same Program Console architecture to Windows by adding a Windows ConPTY-backed transport so console-style Run/Debug can use the integrated console instead of relying on external terminal windows.

v4.4.1 may subsequently consume this Windows Program Console infrastructure to support the Arduino Serial Monitor’s eventual “receive in IDE” behavior on Windows, after the ConPTY backend is proven.

## Purpose

Enable the Program Console on Windows with ConPTY:
- Maintain the existing Program Console lifecycle contract (session create, activate, input routing, resizing, close, generation safety).
- Preserve Run/Debug integration behavior, including deterministic teardown.

## Scope

Included:
- Windows ConPTY transport implementation for the Program Console (Run/Debug console sessions).
- Integration of the ConPTY transport into the existing Program Console session coordinator so it can drive:
  - output display,
  - keyboard input forwarding,
  - resizing,
  - deterministic session teardown.

Explicit non-goals:
- No changes to Arduino plugin behavior in this release.
- No changes to debugger integration semantics beyond what is required to route stdio through Program Console transport.
- No redesign of the public Program Console lifecycle API.
- No native serial transport abstraction work for Arduino (future v4.4.1 uses this only if/when adopted).

## Ordering (incremental)

1. ConPTY transport works end-to-end for a simple console child.
2. Resize and input forwarding are correct (no GUI thread blocking).
3. Program Console teardown is deterministic and safe under shutdown and session stop.
4. Run/Debug flows on Windows using Program Console mode are accepted.

## Acceptance criteria (high-level)

On Windows:
- Program Console sessions can be created and destroyed repeatedly without stale events.
- Output is delivered incrementally to the Program Console pane.
- Keyboard input reaches the child process.
- Resize triggers correct console resize.
- Close/shutdown does not hang and does not leak resources.

## Dependencies

- Windows platform SDK with ConPTY API availability in the actual build environment.

