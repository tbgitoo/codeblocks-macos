# Code::Blocks v4.4.1 - Arduino Serial Monitor (standalone facility)

## Status

Implementation is pending (remainder of Arduino Serial Monitor ownership moved out of v4.4 into v4.4.1).

Scope note:
- v4.4 ships without Serial Monitor functionality.
- v4.4.1 owns the Serial Monitor product feature.
- Step 12A’s inert dockable pane existed during v4.4 development and is now a required product artifact, but it remains “inert” only until later steps connect it to real serial behavior.

## Architectural decision (release strategy)

- v4.4 ships without Serial Monitor functionality.
- v4.4.1 introduces Arduino Serial Monitor functionality as a standalone IDE facility.
- v4.4.1 initially relies on existing platform console behavior (no ConPTY requirement, no gRPC/Protobuf introduction, no native serial transport abstraction).
- v2.0.1 extends Program Console to Windows with ConPTY as future infrastructure.
- v4.4.1 may subsequently consume v2.0.1 infrastructure after the ConPTY extension is proven.

## Purpose

The Arduino Serial Monitor is a standalone IDE facility:
- It must work without any active Code::Blocks project.
- It owns one independent serial session at a time.
- Serial connection is not inherently bound to an active `cbProject`.
- Project association is optional assistance only.

## Preserve v4.4 Serial Monitor requirements (Steps 12A–12H)

Serial Monitor session behavior (standalone vs project-associated):
- One monitor session at a time.
- Serial port selection is user-controlled and independent of an Arduino project.
- Baud-rate selection is user-controlled.
- Incoming bytes are displayed; Send is a separate operation.
- Line endings: None, LF, CR, CRLF.
- Disconnect handling is safe and does not implicitly auto-reconnect.
- Recording captures incoming bytes only.
- Project-associated recording uses `<project>/serial-logs/` (future steps).
- Standalone recording destination policy is an explicit design decision to resolve before recording implementation (metadata policy: project identity optional rather than mandatory).
- Sidecar JSON metadata is produced per recording interval (and includes timing + resolved port + baud + line ending + filename).
- Display is bounded; display trimming must not truncate recording.

Upload coordination (future step integration boundary):
- Upload and monitor may both target different ports.
- If Upload targets the same monitored port, a real connection conflict must require releasing and reacquiring monitor ownership.
- Do not disconnect the monitor by assumption; only a verified connection conflict requires coordination.
- Preserve planned recording interval separation and reconnection behavior when Upload uses the monitored port.

Platform console decision:
- v4.4.1 does not introduce ConPTY and does not introduce gRPC/Protobuf.
- v4.4.1 uses the platform console mechanism already used by Code::Blocks for that current platform.

## Step 12A baseline (UI artifact and invariants)

Step 12A provides an inert dockable pane that must become the product’s monitor page shell:
- One dockable `wxPanel` instance is created once during Arduino plugin attachment.
- The pane is registered once through the established docking event mechanism.
- The View menu item is always available while the Arduino plugin is loaded.
- The pane is initially hidden and displays `Not connected`.
- Show/hide/reopen must reuse the same pane instance (no duplicates).
- Menu checked state reflects actual pane visibility using the existing `IsWindowReallyShown()` mechanism.
- No project requirement is used to gate availability.
- Plugin release and normal Code::Blocks shutdown are safe.

## Initial platform behavior (required for v4.4.1)

### Windows initial implementation approach

- Follow the existing external Windows console behavior already used elsewhere in the IDE.
- The Serial Monitor initially launches `arduino-cli monitor` in a normal Windows console window (no ConPTY required).
- Do not implement native Win32 serial transport.
- Do not introduce gRPC or Protocol Buffers.
- The monitor uses:
  - the configured Arduino CLI executable, and
  - the selected current serial port.
- Do not persist the selected port into `.cbp` or `sketch.yaml`.
- The implementation must own and manage the monitor process lifecycle safely (startup, connect/disconnect behavior, and teardown correctness).

### macOS initial implementation approach

Use the existing Code::Blocks console-output preference:
- Program Console mode:
  - use the existing integrated Program Console facility.
- Terminal.app mode:
  - use the existing external Terminal.app mechanism.

Do not require ConPTY on macOS.

## Incremental milestones (next implementation order)

M1. Step 12A shell is product-ready (menu + inert pane visibility + `Not connected`).
M2. Step 12B - Standalone port selection and Connect/Disconnect.
M3. Step 12C - Receive and display incoming serial bytes.
M4. Step 12D - Send text and line-ending selection.
M5. Step 12E - Additional serial settings where needed by later requirements.
M6. Step 12F - Recording and sidecar JSON metadata (including bounded display + correct flush/close).
M7. Step 12G - Upload coordination/reacquire boundary (connection-conflict only).
M8. Step 12H - Acceptance and regression testing on supported targets.

## Acceptance criteria (moved from v4.4 into v4.4.1)

UI + lifecycle:
- Dockable pane exists and is accessible through `View -> Arduino Serial Monitor`.
- Menu checked state tracks real pane visibility.
- Pane is initially hidden and shows `Not connected`.
- Close/hide/reopen works without duplicating panes or breaking shutdown.

Standalone operation:
- View menu is available with no project open.
- Monitor connects and disconnects without requiring an Arduino project.
- Port and baud selection work independently of active project state.

Disconnect and recording:
- Unexpected disconnect closes the recording file and stops the session without auto-reconnect.
- Recording starts off; each interval creates a new file; metadata sidecar is written per interval.
- Bounded display does not truncate recording.
- Shutdown flushes, closes, and joins correctly.

Upload coordination boundary:
- Upload coordination is correct only when a verified connection conflict exists.

## Scope freeze (v4.4.1)

Included:
- Step 12A inert pane product shell.
- Steps 12B through 12H: standalone serial monitor features as specified above.

Deferred:
- Anything requiring gRPC/Protobuf monitor client integration (not in v4.4.1 initial scope).
- Anything requiring ConPTY on Windows until v2.0.1 infrastructure is proven.

## Dependencies

- Arduino plugin runtime facility remains in `src/plugins/arduino/`.
- Standalone recording destination policy remains an explicit design decision to resolve before Step 12F implementation.

Future dependency:
- v2.0.1 Program Console Windows ConPTY backend may be consumed later to improve console integration on Windows.

