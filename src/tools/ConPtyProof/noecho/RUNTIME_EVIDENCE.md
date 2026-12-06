# Windows ConPTY local-echo suppression — user runtime evidence

Status label (plan calibration):

**WINDOWS CONPTY LOCAL-ECHO SUPPRESSION: FEASIBILITY PASS — USER**

This documents a disposable feasibility experiment only. It does **not** constitute
production Serial Monitor acceptance, guaranteed RX-only recording, or integration into
Code::Blocks.

## Environment

- Host: modified EchoCon (`EchoCon.sln`, Release \| x64)
- ConPTY child: `arduino_monitor_noecho_probe.exe` → `arduino-cli monitor` (no `--raw`)
- Arduino CLI: version without `monitor --raw` (e.g. 0.31.0)
- Hardware: Arduino Mega (user-observed Hello World LED ON/OFF lines)

## Launcher console mode (`%TEMP%\arduino_monitor_noecho_probe_diag.log`)

| Field | Value |
|-------|--------|
| Original console mode | `0x000001f7` |
| Modified console mode | `0x000001f3` |
| Readback console mode | `0x000001f3` |
| `SetConsoleMode` | success |
| Cleared bit | `0x00000004` (`ENABLE_ECHO_INPUT`) |

Arduino CLI launched successfully inside ConPTY. Genuine periodic serial output observed.

## Raw ConPTY capture (`%TEMP%\echocon_conpty_output.bin`)

Capture implementation: modified EchoCon `PipeListener` writes exact `ReadFile` bytes
before forwarding to the parent CMD console.

User inspection reported:

- Repeated genuine Arduino serial output (`Hello World - LED ON` / `OFF` pattern)
- Terminal initialization / control sequences
- Terminal-title control sequences
- **No visible transmitted test marker** in the raw capture

## Parent CMD vs ConPTY stream

The parent CMD window **displayed** typed characters while the monitor ran. The raw
ConPTY capture did **not** visibly contain the user’s transmitted test marker. That
supports successful suppression of **ConPTY-output** local echo for the tested marker
in this session.

Interpretation limits:

- Does not prove full RX-only recording purity (CLI/VT noise may remain).
- Does not prove behavior for all line endings, Ctrl+C, or all CLI versions.
- Parent-console echo may still be visible independently of ConPTY output.

## Related plan section

`plans/versioning_plan_v4_4_1.md` — **Windows ConPTY local-echo suppression feasibility**