# Code::Blocks v4.4.1 - Arduino Serial Monitor (standalone facility)

## Status

v4.4.1: IN PROGRESS, NOT RELEASED.

M1:
IMPLEMENTED - existing dockable UI shell.

M2:
IMPLEMENTED - MACOS RUNTIME PASS.

M3:
IMPLEMENTED - MACOS RUNTIME PASS.

M4:
IMPLEMENTED - MACOS RUNTIME PASS.

M5:
IMPLEMENTED - BASIC MACOS SETTINGS PASS.

M6:
IMPLEMENTED - MACOS RECORDING RUNTIME PASS.

M7:
IMPLEMENTED - MACOS UPLOAD COORDINATION RUNTIME PASS.

M8:
MACOS PRINCIPAL ACCEPTANCE COMPLETE.
WINDOWS PIPE-BASED MONITOR IMPLEMENTATION COMPLETE (SHARED CODE + WIN I/O FIXES).
WINDOWS RUNTIME ACCEPTANCE PENDING.

Overall:
v4.4.1 is functionally implemented and principally runtime-verified on Apple Silicon macOS.

The release remains IN PROGRESS and NOT RELEASED.

Scope note:
- v4.4 ships without Serial Monitor functionality.
- v4.4.1 owns the Serial Monitor product feature.
- Step 12A’s inert dockable pane existed during v4.4 development and is now a required product artifact; in v4.4.1 it is connected to real serial behavior via M2-M6.

## Architectural decision (release strategy)

- v4.4 ships without Serial Monitor functionality.
- v4.4.1 introduces Arduino Serial Monitor functionality as a standalone IDE facility.
- v4.4.1 Serial Monitor production transport uses an independent `arduino-cli monitor` subprocess with managed stdin/stdout/stderr pipes (no ProgramConsole Run/Debug session reuse; no gRPC/Protobuf integration in initial scope; no native serial transport abstraction).
- v2.0.1 extends Program Console to Windows with ConPTY as future infrastructure.
- ConPTY infrastructure remains valuable for ordinary integrated Run/Debug on Windows, but it is not a prerequisite for Serial Monitor transport in v4.4.1.
- v4.4.1 may subsequently consume v2.0.1 infrastructure after the ConPTY extension is proven.

## Purpose

The Arduino Serial Monitor is a standalone IDE facility:
- It must work without any active Code::Blocks project.
- It owns one independent serial session at a time.
- Serial connection is not inherently bound to an active `cbProject`.
- Project association is optional assistance only.

## v4.4.1 monitoring-session invariants (transport ownership & stream semantics)

Independent session/process lifecycle:
- Arduino Serial Monitor MUST own its monitoring subprocess/session and its lifecycle (startup, connect/disconnect behavior, and teardown).
- Serial Monitoring MUST NOT reuse or take ownership of the existing Code::Blocks ProgramConsole Run/Debug session.
- Serial Monitoring MUST NOT use ProgramConsole's session coordinator.
- Serial Monitoring MUST NOT be implemented by routing through CompilerGCC Run() dispatch or ArduinoRunner Run().
- Serial Monitoring MUST NOT replace ordinary ProgramConsole output.
- Serial Monitoring MUST not depend on an active Arduino project.

Plugin ownership responsibilities:
- Plugin owns the `arduino-cli monitor` subprocess lifecycle.
- Plugin owns the subprocess stream endpoints:
  - stdin write endpoint (Send bytes to the Arduino),
  - stdout read endpoint (candidate incoming RX stream),
  - stderr read endpoint (diagnostics/connection-status).
- Plugin owns connection state, selected port, selected baud rate, send operations, receive callbacks, recording lifecycle, and deterministic shutdown.

Stream ownership contract (candidate-based, recording must preserve incoming bytes):
- `stdin` (TX path): outgoing user Send bytes only.
- `stdout` (RX candidate stream): incoming Arduino serial bytes as produced by `arduino-cli monitor` when quiet mode is enabled and timestamps are disabled.
- `stderr`: Arduino CLI diagnostics and connection errors.

Recording contract alignment:
- Recording must use the incoming byte stream before any text decoding or display trimming.
- The source investigation supports using `stdout` as the receive stream under quiet-mode constraints, but arbitrary binary transparency remains unverified at the plan level.
- Do not equate raw PTY/ConPTY master output with incoming serial bytes.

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

Transport decision (supersedes previous console routing):
- v4.4.1 does not introduce ConPTY and does not introduce gRPC/Protobuf in this initial scope.
- The production transport in v4.4.1 is the independent `arduino-cli monitor` subprocess hosted by the plugin with managed stdin/stdout/stderr pipes.
- Historical rationale (superseded): earlier drafts relied on the platform console mechanisms already used by Code::Blocks; this is no longer an active routing requirement for v4.4.1’s initial transport.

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

- Preferred evaluation for Windows (high priority):
  - Run `arduino-cli monitor` as an independent subprocess whose stdin/stdout/stderr are managed as pipes by the Arduino Serial Monitor implementation.
  - The test must establish long-lived pipe-based monitoring, incremental RX on stdout, separate stderr diagnostics, and Send behavior for None/LF/CR/CRLF.

- Historical fallback evidence to preserve:
  - Arduino CLI 0.31.0 successfully ran inside ConPTY (EchoCon proof), establishing ConPTY compatibility and continuous serial output.
  - This did not establish independent pipe-based monitoring.

- Do not implement native Win32 serial transport.
- Do not introduce gRPC or Protocol Buffers.
- The monitor uses:
  - the configured Arduino CLI executable, and
  - the selected current serial port.
- Do not persist the selected port into `.cbp` or `sketch.yaml`.
- The implementation must own and manage the monitor process lifecycle safely (startup, connect/disconnect behavior, and teardown correctness).

### macOS initial implementation approach

Preferred initial transport for macOS:
- Run `arduino-cli monitor` as an independent subprocess whose stdin/stdout/stderr are managed as pipes by the Arduino Serial Monitor implementation.

Do not require ConPTY on macOS for the demonstrated functionality.

The existing macOS ProgramConsole PTY must remain unchanged for ordinary Run/Debug.

No new macOS PTY backend and no native macOS serial backend are required for the demonstrated functionality.

Updated macOS transport feasibility (completed experiments):
- `arduino-cli monitor` can be hosted in a **non-PTY** configuration using independent stdin/stdout/stderr pipes (or a named pipe for stdin).
- For v4.4.1, this becomes the **preferred macOS transport candidate** for the initial pipe-based implementation, while keeping the settled requirement that the monitor owns an independent session (no reuse of ProgramConsole Run/Debug session).

## Incremental milestones (next implementation order)

M1. Step 12A
- Inert dockable pane exists (menu + inert pane visibility + `Not connected`).
- Status: IMPLEMENTED - UI shell (pane exists and is reachable through `View -> Arduino Serial Monitor`).

M2. Step 12B
- Standalone port selection and Connect/Disconnect.
- Target implementation details:
  - Independent monitor subprocess ownership (plugin-owned lifecycle).
  - Configured Arduino CLI executable resolution.
  - Managed stdin/stdout/stderr pipes.
  - Process startup and exit observation.
  - Connection-state transitions.
  - Deterministic Disconnect behavior.
- Status: IMPLEMENTED - PRINCIPAL MACOS RUNTIME PASS.
- Manual runtime evidence (macOS, Apple Silicon):
  - Test environment:
    - Arduino CLI: `1.6.0`
    - Physical board: Arduino Mega (Mega 2560), FQBN `arduino:avr:mega`
    - Observed serial port: `/dev/cu.usbmodem2101` (transient runtime information)
    - Baud rate: `9600`
  - Test firmware behavior (built/uploaded via Code::Blocks v4.4):
    - Emits `Hello World` periodically.
    - Accepts `PING` and responds with `PONG`.
    - Recognizes command termination using CR/LF/CRLF.
  - The user opened the actual Arduino Serial Monitor pane inside Code::Blocks.
  - The pane displayed the discovered Arduino Mega port, baud-rate selection, Connect/Disconnect controls, and connection status.
  - Connection succeeded and the pane reported: `"Monitor running."`
  - The user subsequently tested Disconnect and then Disconnect+Reconnect successfully.
  - Reception resumed after reconnecting.
  - Not claimed: unexpected-disconnect handling or long-duration stress testing.

M3. Step 12C
- Receive and display incoming serial bytes.
- Target implementation details:
  - Incremental stdout consumption.
  - Separate stderr diagnostics handling.
  - Byte-preserving receive boundary (candidate RX stream is stdout bytes; text decode only for display).
  - Do not assume complete line boundaries.
  - No use of ProgramConsolePanel as the byte-stream source.
- Status: IMPLEMENTED - PRINCIPAL MACOS RUNTIME PASS.
- Manual runtime evidence (macOS):
  - The actual Code::Blocks Serial Monitor displayed incremental Arduino output.
  - Observed: `Hello World` printed repeatedly while the monitor remained connected.
  - Status: M3 - PRINCIPAL MACOS RUNTIME PASS.
  - Not claimed: arbitrary binary transparency or malformed UTF-8 handling.

M4. Step 12D
- Send and line-ending selection.
- Target implementation details:
  - Explicit Send operation (no reliance on terminal line discipline).
  - Exact None/LF/CR/CRLF byte suffix control.
  - No implicit newline insertion.
  - Managed stdin remains open between sends.
- Status: IMPLEMENTED - PRINCIPAL MACOS RUNTIME PASS (CRLF tested through production GUI).
- Manual runtime evidence (macOS):
  - In the actual Code::Blocks Serial Monitor Send field, the user entered: `PING`.
  - The selected line ending was: `CRLF`.
  - The user clicked Send.
  - The Arduino responded: `PONG`.
  - Clarification: earlier standalone Terminal experiments established the four planned Send line-ending behaviors, but this production GUI test explicitly demonstrated `CRLF` Send and `PONG` reception.
  - Not claimed: each line-ending mode individually retested through the GUI.

M5. Step 12E
- Additional serial settings where needed by later requirements.
- Scope preserved; do not invent settings unsupported by later requirements.
- Status: IMPLEMENTED - BASIC MACOS SETTINGS PASS.
- Manual runtime evidence (macOS):
  - The production pane exposed serial port selection, baud-rate selection, and line-ending selection.
  - The user successfully used:
    - Arduino Mega port
    - `9600` baud
    - `CRLF` Send mode.
  - Not claimed: every selectable baud rate or setting has been individually tested.

M6. Step 12F
- Recording and sidecar JSON metadata.
- Target implementation details:
  - Incoming bytes only (no TX bytes, no local echo, no CLI status text, no IDE status text, no terminal-control sequences).
  - Recording initially off.
  - New file per recording-on transition.
  - Sidecar JSON metadata.
  - Display trimming independent of recording content.
  - Safe flush/close and correct file closure on disconnect/Stop.
- Status: IMPLEMENTED - PRINCIPAL MACOS RECORDING PASS.
- Manual runtime evidence (macOS):
  - The user enabled Record incoming.
  - After receiving serial data, the user disabled recording.
  - The implementation produced:
    - `serial-20261206-113322.bin`
    - `serial-20261206-113322.json`
  - The user opened and inspected both files.
  - Recording content observed in the `.bin`:
    - multiple `Hello World` messages
    - one `PONG` response
  - The recording display did not contain:
    - the transmitted `PING` command
    - Arduino CLI connection banners
    - IDE status messages
  - This supports the intended incoming-only recording behavior for the tested ASCII serial traffic.
- JSON sidecar evidence:
  - `recordingStart`: `2026-12-06 11:33:22`
  - `recordingEnd`: `2026-12-06 11:33:30`
  - `port`: `/dev/cu.usbmodem2101`
  - `baud`: `9600`
  - `lineEnding`: `crlf`
  - `recordingFile`: `serial-20261206-113322.bin`
  - The recording interval was approximately eight seconds.
  - The metadata correctly reflected the tested connection and recording interval.
  - Project identity was absent, consistent with standalone monitoring.
- Recording limitations (not verified):
  - Arbitrary binary-byte fidelity.
  - Multiple recording intervals in one session.
  - Exclusive filename collision handling.
  - Recording write-failure recovery.
  - Recording during unexpected USB disconnect.
  - Recording during application shutdown.
  - Display trimming while recording.
  - Long-duration recording stability.

M7. Step 12G
- Upload coordination / reacquire boundary.
- Target implementation details:
  - Same-port conflict detection.
  - Different-port independence.
  - Monitor release/reacquire only when required by a verified connection conflict.
  - Recording interval separation and reconnection behavior preserved when Upload uses the monitored port.
- Status: IMPLEMENTED - PRINCIPAL MACOS RUNTIME ACCEPTANCE PASS.
- Manual runtime evidence (macOS, Apple Silicon):
  - Upload and monitoring can be coordinated successfully.
  - The monitor connection is released when required for Upload (same-port conflict).
  - Upload completes successfully.
  - After successful Upload, the Serial Monitor pane reconnects automatically and serial monitoring resumes.
  - The reconnect behavior is Upload-triggered reconnection (intentional), not general automatic reconnection after unexpected USB disconnect.
- Recording interval separation (macOS):
  - Serial recording produces files during the monitor session.
  - Interrupting recording through Disconnect results in separate recording files when recording resumes.
  - Interrupting monitoring through a new Upload results in separate recording files after monitoring reconnects.
  - Pre-interruption recording is not continued in the same file.
- Recording folder confirmation (macOS):
  - After Upload-triggered reconnection, the recording destination is confirmed/selected by the user before the next recording interval is created.
  - No duplicate monitor pane is created; the existing monitor pane is used.
- Not claimed: every failure/concurrency edge case was tested (only the principal successful workflow on the tested macOS setup).

M8. Step 12H
- Acceptance and regression.
- Target implementation details:
  - Windows and macOS pipe behavior coverage (connect/disconnect, send/receive, recording).
  - Unexpected disconnect.
  - Repeated sessions.
  - Application shutdown.
  - ProgramConsole Run/Debug regression.
  - Upload coordination regression.
- Status: MACOS PRINCIPAL ACCEPTANCE COMPLETE.
- MACOS principal runtime acceptance complete (Apple Silicon macOS):
  - Connect/Disconnect.
  - Receive.
  - Send.
  - Recording.
  - Recording metadata (JSON sidecar).
  - Recording interval separation.
  - Upload coordination (M7).
  - Automatic post-upload reconnection (intentional, upload-triggered only).
  - Manual Disconnect/Reconnect after ordinary disconnects.
  - MACOS shutdown while recording:
    - Code::Blocks shut down successfully while recording.
    - The monitor process terminated and the serial port was released.
    - Status: MACOS SHUTDOWN WHILE RECORDING: RUNTIME PASS.
    - Not claimed: every shutdown race was tested; no handle-leak freedom implied.
  - MACOS unexpected USB disconnect while monitoring:
    - The monitor stopped receiving data.
    - The monitor subprocess exited.
    - The Serial Monitor pane remained responsive.
    - Pane message displayed: `"Monitor process exited (status 0)."`
    - Connect became available again; Disconnect and Send became unavailable.
    - Previously received `Hello World` output remained visible.
    - Status: MACOS UNEXPECTED USB DISCONNECT: RUNTIME PASS for the tested physical disconnect.
    - IMPORTANT: Arduino CLI reported process exit status `0` for the tested disconnect (do not interpret as intentional termination).
    - Not claimed: every USB failure mode/concurrency scenario was tested.
  - No automatic reconnection after unexpected USB disconnect:
    - Code::Blocks did not automatically reconnect.
    - The monitor remained disconnected until explicit user action.
    - This satisfies the planned policy: unexpected disconnect does not trigger automatic reconnection.
    - Distinction preserved from M7’s intentional upload-triggered reconnection.
  - MACOS manual recovery after restoring USB:
    - The user reconnected the USB cable.
    - Used the existing Connect button.
    - Monitoring restarted; serial reception resumed.
    - No Code::Blocks restart required.
    - Status: MACOS USER-INITIATED RECOVERY AFTER USB DISCONNECT: RUNTIME PASS.
    - Not claimed: automatic USB rediscovery or automatic reconnection implementation.
- WINDOWS runtime acceptance:
  - RUNTIME ACCEPTANCE PENDING.
- Not claimed: exhaustive testing or complete cross-platform acceptance; only the principal successful macOS workflow is documented here.

## Accepted macOS limitations (residual verification limitations)

The following remain unverified:
- Arbitrary binary-byte fidelity.
- Long-duration recording stability.
- Recording write-failure injection.
- Filename collision behavior.
- Display trimming during recording.
- Every baud-rate and line-ending combination.
- Upload to another port while monitoring.
- Upload failure and launch-failure recovery.
- Rapid repeated Upload/Disconnect races.
- Every possible USB failure mode.
- Resource leak freedom under extended stress.

These are residual verification limitations.
Do not mark them as passed.

## Windows status (principal cross-platform acceptance gap)

Windows remains the principal **runtime acceptance** gap; **source implementation** uses the same pipe-based architecture as macOS.

Cross-platform components (shared):
- `ArduinoSerialMonitorPane` / `ArduinoSerialMonitorSession` (M2–M7 UI + session logic).
- `ArduinoMonitorProcess` (`wxProcess` + stdin/stdout/stderr pipes, not ConPTY).

Windows-specific integration (presentation/transport hosting only):
- `ArduinoMonitorProcess::PollStreams()` uses `wxProcess::IsInputAvailable()` / `IsErrorAvailable()` (same pattern as `PipedProcess` on Windows).
- `wxEXEC_HIDE` for the monitor child (no extra console window).
- `arduino-cli` resolution tries `*.exe` under the configured master path.
- COM port sort rank in `board list` JSON parsing.

- WINDOWS PIPE-BASED MONITOR:
  - IMPLEMENTED (shared); NOT RUNTIME-VERIFIED on Windows hardware.
- WINDOWS SERIAL MONITOR GUI:
  - IMPLEMENTED (shared); NOT RUNTIME-VERIFIED.
- WINDOWS UPLOAD COORDINATION:
  - IMPLEMENTED (shared); NOT RUNTIME-VERIFIED.

Preserve the historical Windows EchoCon/ConPTY Arduino CLI compatibility proof.
Preserve the separate **local-echo suppression** feasibility proof under
`src/tools/ConPtyProof/noecho/` (see **Windows ConPTY local-echo suppression feasibility** below).
Do not confuse either proof with production Serial Monitor acceptance.
Do not integrate the no-echo launcher into `ArduinoMonitorProcess`, Program Console, or SDK `TerminalSession`.
Do not introduce ConPTY as a mandatory dependency.

## Windows cross-platform acceptance gate

Before selecting the final cross-platform transport architecture for v4.4.1, verify Windows independent pipe-based monitoring.

Verification must establish:
- Monitor starts with redirected stdout/stderr.
- Stdin remains open through a managed pipe.
- Received Arduino data reaches stdout.
- Send works with None/LF/CR/CRLF.
- No unwanted local TX echo contaminates stdout.
- Clean termination.

If Windows pipes pass:
- Adopt independent stdin/stdout/stderr pipes as the common initial cross-platform transport architecture.

If Windows pipes fail:
- Investigate the specific failure mode.
- Evaluate ConPTY fallback only as a targeted mitigation for the failing requirement.

Do not automatically implement a fallback without a concrete failure-mode rationale.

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
- ConPTY-based Serial Monitor integration is not part of the preferred initial implementation. It remains a conditional fallback if Windows pipe-based monitoring fails a specific requirement.

## Dependencies

- Arduino plugin runtime facility remains in `src/plugins/arduino/`.
- Standalone recording destination policy was exercised in the tested v4.4.1 standalone recording session; the JSON sidecar metadata matched the tested connection interval and showed no project identity, consistent with standalone monitoring.

Future dependency:
- v2.0.1 Program Console Windows ConPTY backend may be consumed later to improve console integration on Windows.

## macOS Arduino CLI pipe monitoring feasibility (completed, plan-only evidence)

This section records completed macOS feasibility experiments for hosting `arduino-cli monitor` with **independent stdin/stdout/stderr pipes** on Apple Silicon. This is feasibility evidence only and does not constitute a final acceptance of the cross-platform transport architecture.

This section records feasibility experiments only; it does not by itself validate full production lifecycle behavior in v4.4.1. The documented v4.4.1 manual GUI acceptance for M2–M6 is covered in the milestone set above, while shutdown/lifecycle recovery and broader error-path behavior remain outside the scope of the documented evidence.

### 1. MACOS EXPERIMENTAL ENVIRONMENT

Platform:
- Apple Silicon macOS

Arduino CLI:
- Version `1.6.0`

Physical board:
- Arduino Mega (or Mega 2560)

FQBN:
- `arduino:avr:mega`

Serial baud rate:
- `9600`

Observed port during experiment:
- `/dev/cu.usbmodem2101`

IMPORTANT:
- The port address is **transient experimental evidence**.
- It must not become a required or persisted port.

The Arduino firmware was built and uploaded successfully through the production Code::Blocks v4.4 Arduino Build-and-Run workflow.

### 2. TEST FIRMWARE

The Arduino sketch used for the experiments:
- Initializes Serial at 9600 baud.
- Emits `Hello World` approximately once per second.
- Accepts serial commands.
- Accumulates incoming bytes until CR or LF.
- Recognizes the complete command `PING`.
- Responds using `Serial.println("PONG")`.
- Accepts CR, LF, or CRLF as command termination.
- Does not respond to an unterminated `PING`.

IMPORTANT:
- The sketch was manually uploaded through Code::Blocks.
- Do not add the test sketch to the repository.
- Do not modify production Arduino plugin code.
This same firmware/sketch was used for the v4.4.1 macOS manual GUI runtime acceptance of M2–M6.

### 3. ORDINARY ARDUINO CLI MONITOR (interactive)

The user manually executed:
```bash
arduino-cli monitor \
  -p /dev/cu.usbmodem2101 \
  -c baudrate=9600
```

Observed:
- Connection succeeded.
- Periodic `Hello World` output appeared.
- Arduino CLI displayed connection/status banners.
- Ctrl+C terminated the interactive monitor.

Status:
- PASS - macOS interactive monitor compatibility.

### 4. QUIET MODE

The user manually executed:
```bash
arduino-cli monitor \
  -p /dev/cu.usbmodem2101 \
  -c baudrate=9600 \
  -q
```

Observed:
- Periodic `Hello World` output continued.
- Connection/status banners disappeared.
- No visible terminal-control sequences appeared.

Status:
- PASS - quiet-mode status suppression for the tested physical Arduino session.

IMPORTANT LIMITATION:
- This does not prove that every possible diagnostic or error message is suppressed.

### 5. REDIRECTED STDOUT

The user manually executed:
```bash
arduino-cli monitor \
  -p /dev/cu.usbmodem2101 \
  -c baudrate=9600 \
  -q \
  > /tmp/arduino-rx.bin \
  2> /tmp/arduino-errors.txt
```

The monitor received data while stdout was redirected.

The user inspected the captured file.

Observed:
- Repeated `Hello World` messages.
- No visible Arduino CLI connection banners.
- No visible ANSI escape sequences.
- Occasional partial or malformed messages.

The user noted that partial serial messages and occasional communication errors are normal, particularly when monitoring begins.

These are not automatically transport defects.

Status:
- PASS - received serial text captured through independently redirected stdout.

LIMITATION:
- This experiment did not establish complete binary transparency for arbitrary byte values.

### 6. BIDIRECTIONAL PIPE EXPERIMENT

The user created a named pipe:
```bash
mkfifo /tmp/arduino-tx
```

The monitor was started using:
```bash
tail -f /tmp/arduino-tx | arduino-cli monitor \
  -p /dev/cu.usbmodem2101 \
  -c baudrate=9600 \
  -q \
  > /tmp/arduino-rx.bin \
  2> /tmp/arduino-errors.txt
```

This arrangement provided:
- Long-lived stdin through a pipe.
- Independent stdout capture.
- Separate stderr capture.
- No PTY/ConPTY hosting.
- No changes to Code::Blocks.

The monitor remained active while multiple commands were transmitted.

IMPORTANT clarification (feasibility fixture, not production design):
The named-pipe (`mkfifo`) + `tail -f` setup was a disposable manual test harness for demonstrating feasibility.
It is NOT a required production implementation mechanism.
In the final product, the Arduino Serial Monitor implementation should own the `arduino-cli monitor` subprocess lifecycle and its stdin/stdout/stderr pipes directly.

### 7. SEND TESTS (line ending categories)

The user manually sent:

CR:
```bash
printf 'PING\r' > /tmp/arduino-tx
```
Result:
- `PONG` received.

LF:
```bash
printf 'PING\n' > /tmp/arduino-tx
```
Result:
- `PONG` received.

CRLF:
```bash
printf 'PING\r\n' > /tmp/arduino-tx
```
Result:
- One `PONG` received.

NONE:
```bash
printf 'PING' > /tmp/arduino-tx
```
Result:
- No immediate `PONG` observed.

Then:
```bash
printf '\r' > /tmp/arduino-tx
```
Result:
- One `PONG` received.

Status:
- PASS - all four planned Send line-ending modes in the tested macOS configuration.

### 8. CONTINUOUS RECEIVE DURING SEND

During the Send experiments:
- `Hello World` output continued.
- `PONG` responses appeared in the redirected stdout.
- No host-side `PING` echo was observed in the capture.
- The monitor remained operational between sends.

Status:
- PASS - bidirectional monitoring through independent stdin/stdout pipes on macOS.

### 9. ARDUINO CLI SOURCE INVESTIGATION (relevant earlier findings)

Recorded earlier Cursor findings (source-level summary):

Arduino CLI 1.6.0 monitor implementation (high-level):
- RX: received serial data is copied to stdout through `io.Copy(ttyOut, portProxy)`.
- TX: stdin data is copied to the serial port through `io.Copy(portProxy, ttyIn)`.
- Arduino CLI does not explicitly mirror transmitted bytes to stdout.
- Quiet mode suppresses normal CLI status banners.
- The `--timestamp` option must remain disabled for byte-preserving recording.
- The CLI's gRPC Monitor interface exposes separate `RxData` and `TxData` messages, but using that API would require a different integration architecture than `arduino-cli monitor` subprocess output.

IMPORTANT DISTINCTION:
- Raw PTY/ConPTY master output is not automatically equivalent to incoming serial bytes.
- It may contain local echo, status messages, or terminal-control output.
- Do not use undifferentiated PTY/ConPTY output as the recording source.

### 10. MACOS ARCHITECTURAL CONSEQUENCE (plan-level)

Conclusion:
- An independent `arduino-cli monitor` process with managed stdin/stdout/stderr pipes is now the **PREFERRED macOS TRANSPORT CANDIDATE for v4.4.1**.

The experiments demonstrate that:
- A PTY is not required for the tested monitoring and Send operations.
- The existing macOS ProgramConsole PTY does not need to be reused.
- A new macOS TerminalSession PTY backend is not required for the demonstrated functionality.
- Native macOS serial APIs are not required for the demonstrated functionality.

IMPORTANT:
- These are feasibility conclusions, not proof of complete production lifecycle behavior.

### 11. PROGRAM CONSOLE INDEPENDENCE (preserved requirement)

Preserve the settled requirement:
- Arduino Serial Monitor MUST own an independent monitoring session.
- It MUST NOT reuse or take ownership of the existing ProgramConsole Run/Debug session.

On macOS, ordinary ProgramConsole functionality must remain unchanged:
- Run.
- Debug.
- Input forwarding.
- Output display.
- Stop.
- Normal completion.
- Repeated sessions.
- Application shutdown.

The Serial Monitor pane remains separate from `ProgramConsolePanel`.

A pipe-based `arduino-cli monitor` process naturally supports this separation.

Do not modify ProgramConsole architecture.

### 12. WINDOWS STATUS (historical evidence preserved; pending)

Preserve the historical Windows evidence:
- Arduino CLI 0.31.0 successfully ran inside ConPTY using the adapted EchoCon proof.

Preserve the preserved proof tree:
- `src/tools/ConPtyProof/noecho/` — modified Microsoft EchoCon (Arduino monitor host, raw capture).
- `src/tools/ArduinoMonitorNoEchoProbe/` — disposable `ENABLE_ECHO_INPUT` launcher.

That experiment established:
- ConPTY compatibility.
- Physical Arduino connection.
- Continuous serial output.
- Ctrl+C termination.

**Local-echo suppression (separate user experiment):**

**WINDOWS CONPTY LOCAL-ECHO SUPPRESSION: FEASIBILITY PASS — USER**

Details: `src/tools/ConPtyProof/noecho/RUNTIME_EVIDENCE.md`. This demonstrates child-side
`ENABLE_ECHO_INPUT` clearance before `arduino-cli monitor` inside ConPTY; it is **not** production
integration, **not** RX-only recording acceptance, and **not** a substitute for independent pipe testing.

It did NOT establish independent pipe-based monitoring.

WINDOWS PIPE-BASED MONITORING:
- NOT YET TESTED.

The Windows machine was unavailable during the macOS experiments.

Do not mark Windows pipe compatibility complete.

Do not remove the existing ConPTY compatibility evidence.

ConPTY remains a possible Windows fallback if independent pipes prove unsuitable.

Do not select the final Windows backend yet.

### 13. CROSS-PLATFORM ARCHITECTURE STATUS (strategy assessment update)

Update the strategy assessment:

Strategy A:
- Arduino CLI monitor with independent stdin/stdout/stderr pipes.

Status:
- Preferred candidate based on successful macOS hardware experiments.

Strategy B:
- Arduino CLI monitor hosted in independent PTY/ConPTY terminal sessions.

Status:
- Existing Windows ConPTY compatibility established, but combined terminal output is not suitable as an unclassified recording stream.
- User feasibility pass recorded for **ConPTY local-echo suppression** via disposable launcher (`RUNTIME_EVIDENCE.md`); integration blockers (job object / grandchild teardown, VT noise, `--raw` absence) remain.

Strategy C:
- Native serial transport.

Status:
- Alternative if Arduino CLI cannot satisfy the full cross-platform requirements.

Do not implement native serial infrastructure now.
Do not implement a macOS PTY backend now.

FINAL ARCHITECTURAL DECISION:
- Strategy A (independent stdin/stdout/stderr pipes) adopted in source for **both** macOS and Windows.
- PENDING WINDOWS **RUNTIME** PIPE COMPATIBILITY VERIFICATION (hardware acceptance).

### 14. RECORDING REQUIREMENTS (preserved contract; updated feasibility notes)

Preserve the existing v4.4.1 recording contract:
- Incoming serial bytes only.
- No transmitted commands.
- No local echo.
- No CLI status text.
- No terminal-control sequences.
- Recording independent of display trimming.
- New file on each recording-on transition.
- Correct file closure on disconnect or Stop.
- Sidecar JSON metadata.

Preferred approach implication:
- The preferred pipe-based approach would use the monitor process stdout as the receive stream.
- Stderr would be handled separately as diagnostic or connection-status output.

However:
- Arbitrary binary-byte fidelity remains untested.
- Unexpected disconnect behavior remains untested.
- Long-running process shutdown remains untested.
- Production recording behavior was implemented and manually verified for the documented macOS scenario (M6); broader edge cases remain unverified.

Do not mark recording functionality complete.

### 15. NEXT FEASIBILITY STEP

The next relevant experiment is:
- Windows independent pipe-based Arduino CLI monitor compatibility.

Required observations:
- Monitor starts with redirected stdout/stderr.
- Stdin remains open through a managed pipe.
- Received Arduino data reaches stdout.
- Send works with None/LF/CR/CRLF.
- No unwanted TX echo contaminates stdout.
- Process terminates cleanly.

Use the existing Arduino Mega firmware if practical.

Do not require a new firmware upload merely to repeat the macOS test.

Do not require new infrastructure before this test.

The Windows experiment remains pending until the machine is available.

### 16. UPDATE PLAN STATUS (feasibility milestones; no implementation claimed)

Add or update a feasibility milestone equivalent to:
- MACOS ARDUINO CLI PIPE MONITOR FEASIBILITY:
  - COMPLETE - MANUALLY RUNTIME-VERIFIED (macOS only).
- WINDOWS CONPTY LOCAL-ECHO SUPPRESSION:
  - FEASIBILITY PASS — USER (disposable proof only; not production).
- CROSS-PLATFORM TRANSPORT SELECTION:
  - IN PROGRESS - WINDOWS PIPE TEST PENDING.
- SERIAL MONITOR IMPLEMENTATION:
  - INTEGRATED AND MANUALLY RUNTIME-VERIFIED (macOS):
    - M2–M7 principal outcomes completed.
    - M8 macOS principal acceptance complete.
    - WINDOWS acceptance pending.

Do not mark v4.4.1 complete.
Do not alter v4.4 release status.
Do not create circular dependencies with v2.0.1 Windows ProgramConsole development.

### 17. CONSISTENCY PASS (avoid stale categorical rejections)

Correct outdated statements that categorically reject `arduino-cli monitor` as a possible transport.

Preserve the historical rationale, but distinguish it from the current preferred candidate.

Do not silently remove existing requirements.
Do not weaken recording purity.
Do not claim Windows compatibility from macOS results.
Do not claim that ConPTY is required for Serial Monitor.
Do not claim that ConPTY is unusable.
Do not claim that native serial transport is mandatory.
Do not claim that the final architecture is settled.

### 18. REPORT (plan-only bookkeeping)

- Exact plan file modified:
  - `plans/versioning_plan_v4_4_1.md`
- Sections updated:
  - `### macOS initial implementation approach` (refined macOS transport candidate language)
  - Added `## macOS Arduino CLI pipe monitoring feasibility (completed, plan-only evidence)` (sections 1–18)
  - Added `## Windows ConPTY local-echo suppression feasibility (completed, plan-only evidence)`
  - Updated cross-platform strategy assessment to reflect completed macOS pipe feasibility
  - Preserved ProgramConsole independence requirement and Windows pending status

- macOS experimental evidence recorded:
  - Interactive monitor compatibility: PASS
  - Quiet mode status suppression: PASS
  - Redirected stdout receive capture: PASS (text-only observability; binary fidelity unproven)
  - Bidirectional named-pipe stdin with repeated commands: PASS
  - Four planned Send line-ending modes: PASS
  - Continuous receive during send: PASS

- Independent pipe architecture assessment recorded:
  - Strategy A preferred for macOS
  - Strategy B remains viable fallback on Windows but not recording-pure
  - Strategy C deferred

- ProgramConsole independence requirement preserved.

- Windows status remains pending until independent pipe-based monitoring is tested.

- Windows ConPTY local-echo suppression feasibility recorded (disposable proof; not production).

- Remaining limitations:
  - Arbitrary binary-byte fidelity.
  - Long-duration recording stability.
  - Recording write-failure injection.
  - Filename collision behavior.
  - Display trimming during recording.
  - Every baud-rate and line-ending combination.
  - Upload to another port while monitoring.
  - Upload failure and launch-failure recovery.
  - Rapid repeated Upload/Disconnect races.
  - Every possible USB failure mode.
  - Resource leak freedom under extended stress.

## Windows ConPTY local-echo suppression feasibility (completed, plan-only evidence)

This section records a **disposable** Windows experiment: hosting `arduino-cli monitor` inside ConPTY
while a child launcher clears `ENABLE_ECHO_INPUT` before starting the CLI. It is feasibility evidence
only. It does **not** integrate the launcher into Code::Blocks, does **not** accept ConPTY as the
preferred Serial Monitor transport, and does **not** satisfy the recording-purity contract by itself.

### 1. PRESERVED PROOF LOCATIONS

| Artifact | Repository path |
|----------|-----------------|
| Modified EchoCon ConPTY host | `src/tools/ConPtyProof/noecho/EchoCon/` |
| Build entry | `src/tools/ConPtyProof/noecho/EchoCon.sln` |
| No-echo launcher | `src/tools/ArduinoMonitorNoEchoProbe/main.cpp` |
| Upstream attribution | `src/tools/ConPtyProof/noecho/PROVENANCE.md`, `src/tools/ConPtyProof/LICENSE` (MIT) |
| User runtime write-up | `src/tools/ConPtyProof/noecho/RUNTIME_EVIDENCE.md` |
| Manual steps | `src/tools/ArduinoMonitorNoEchoProbe/MANUAL_TEST.md` |

External working reference (not part of this repository):

`D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon`

Preserved copy has **no** nested Git metadata. Microsoft authored upstream EchoCon; Code::Blocks-local
Arduino probe integration, keyboard→ConPTY input forwarding, and raw output capture are documented in
`src/tools/ConPtyProof/noecho/README.md`.

### 2. STATUS LABEL

**WINDOWS CONPTY LOCAL-ECHO SUPPRESSION: FEASIBILITY PASS — USER**

### 3. MECHANISM UNDER TEST

1. Parent CMD runs modified EchoCon (ConPTY host).
2. ConPTY child: `arduino_monitor_noecho_probe.exe` → `arduino-cli monitor -p … -c baudrate=… -q`.
3. Launcher clears only `ENABLE_ECHO_INPUT` on the attached console, logs modes to
   `%TEMP%\arduino_monitor_noecho_probe_diag.log`, then spawns CLI.

### 4. USER RUNTIME EVIDENCE (SUMMARY)

Launcher log:

| Field | Value |
|-------|--------|
| Original console mode | `0x000001f7` |
| Modified console mode | `0x000001f3` |
| Readback console mode | `0x000001f3` |
| `SetConsoleMode` | success |
| Cleared bit | `0x00000004` (`ENABLE_ECHO_INPUT`) |

Arduino CLI ran inside ConPTY; Arduino Mega produced repeated `Hello World - LED ON` / `OFF` lines.

Raw ConPTY capture (`%TEMP%\echocon_conpty_output.bin`):

- Genuine serial output and terminal control sequences present.
- User’s transmitted test marker **not** visible in the raw capture.
- Parent CMD still showed typed characters (parent-console echo separate from ConPTY output stream).

Full narrative and interpretation limits: `RUNTIME_EVIDENCE.md`.

### 5. PRODUCTION INTEGRATION — EXPLICITLY OUT OF SCOPE

Do **not** wire `arduino_monitor_noecho_probe` into `ArduinoMonitorProcess`, `ArduinoSerialMonitorSession`,
Program Console, or `TerminalSession` based on this experiment alone.

Known integration risks if pursued later:

- `TerminalSession::Close()` terminates only the direct child; probe → `arduino-cli` grandchild needs job
  object or chain-wait policy.
- ConPTY presents a **single combined** output stream; quiet mode and display cleaners do not replace
  RX-only recording semantics.
- Arduino CLI 0.31.0 has no `monitor --raw`; child-side echo suppression was the tested mitigation.

### 6. RELATIONSHIP TO WINDOWS PIPE GATE

Independent stdin/stdout/stderr pipe acceptance on Windows hardware remains **pending** (see
**Windows cross-platform acceptance gate**). This ConPTY experiment addresses **local echo on the ConPTY
output capture** for one user session, not cross-platform transport selection.

### 7. PLAN BOOKKEEPING

- Feasibility milestone: **WINDOWS CONPTY LOCAL-ECHO SUPPRESSION: FEASIBILITY PASS — USER**
- Does not change v4.4.1 completion status.
- Does not mark Windows Serial Monitor acceptance complete.

