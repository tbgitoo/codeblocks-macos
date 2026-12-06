# EchoCon no-echo experiment — provenance

## Upstream

| Field | Value |
|-------|--------|
| Sample name | **EchoCon** |
| Origin | Microsoft Windows Terminal ConPTY sample |
| Upstream repository | [microsoft/terminal](https://github.com/microsoft/terminal) (`samples/ConPTY/EchoCon` in that tree) |
| Local working reference (not part of this repo) | `D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon` |
| Copyright | See `EchoCon/EchoCon.cpp` header: Copyright © 2018, Microsoft |

Microsoft authored the original EchoCon ConPTY host (pipes, `CreatePseudoConsole`,
`PipeListener` output path, Visual Studio project layout).

Microsoft did **not** author the Code::Blocks-local Arduino monitor, no-echo probe
integration, keyboard forwarding, or raw ConPTY capture changes documented in
`README.md` and `RUNTIME_EVIDENCE.md`.

Licensing for the upstream Terminal repository is **MIT**; verbatim copy (with scope note):
`../LICENSE` (from [microsoft/terminal](https://github.com/microsoft/terminal) root `LICENSE`).

This preserved copy retains Microsoft’s copyright notices in source headers. Code::Blocks-local
modifications in `EchoCon/EchoCon.cpp` are experiment/documentation material, not Microsoft-authored.
The companion launcher under `ArduinoMonitorNoEchoProbe/` is Code::Blocks-local and not covered by
this MIT file unless separately stated.

## Code::Blocks preserved copy

Path in this repository:

`src/tools/ConPtyProof/noecho/`

Companion launcher (unchanged mechanism):

`src/tools/ArduinoMonitorNoEchoProbe/`

No nested `.git` directory is included. The Code::Blocks repository is the sole Git
owner of these files.