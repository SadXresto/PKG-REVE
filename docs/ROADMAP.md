# Roadmap and honest status

Status of the phases from the project brief. "Done" means implemented, built and exercised by
the automated tests, the self-test or a captured screenshot. Everything else is explicitly not
claimed.

## Phase 1 — Desktop shell: **done**

Sidebar, explorer, tabs, command palette, status bar, output panel, theme manager with four
themes and a theme editor, settings dialog with shortcut customization, logging, session
restore, recent files. Panels are resizable split views (not dockable floating windows).

## Product experience upgrade (2026-11-17)

- Priority 1 — Visual binary structure builder: **done for declarative templates** (JSON schema
  with a form-based field editor and advanced JSON view, nested structs, arrays, endianness,
  tree, hex sync, validation, built-ins, docs). Not implemented: drag-and-drop field reordering,
  dynamic lengths/offsets, unions.
- Priority 8 — Smart command center: **done** (commands with shortcuts/descriptions, open files,
  analysis, settings-related commands, offline documentation, recent actions, ranked search).
- Priorities 2–7 and 9–10: **not started** in this session.

## Demo readiness (2026-11-18)

- First-launch Welcome tab with a development-build identity, synthetic sample actions, demo
  tips and an honest feature-status page: **done**. Sample buttons disable themselves with an
  explanation when the samples are not installed.
- About screen with version, build type, Qt, platform, data directory and sample location:
  **done**. Feature status separates implemented, partial/experimental and planned work.
- Sample workspace: `samples/README.md` tour plus File/Help entries for the sample files and
  project. Samples remain synthetic and legally safe.
- Linux portable packaging with bundled Qt/fonts/samples and an isolated `--selftest`:
  **verified**. Windows Inno Setup pipeline: **provided but untested** (no Windows toolchain or
  host in this environment).

## Phase 2 — Design system / Void Black: **done**

Void Black default palette, Neon Hex, shared role tokens and component sheet, preferred
monospace font resolution, design documentation and contrast/default tests. Sidebar collapse,
free docking, workspace layouts and a configurable status bar are **not** implemented.

## Phase 2 (original brief) — Binary analysis core: **done for documented headers**

`Result`/`Status`, overflow-safe math, mmap file source, streaming search, parser registry with
probe scoring and raw fallback, ELF/PE/ZIP/APK/PSP-Vita-PKG/PS4-PKG header parsers, SQLite
analysis cache. Not done: ZIP64 directories, section/symbol tables, imports/exports.

## Phase 3 — Hex editor upgrades: **partial**

Implemented: live byte inspector (offset/hex/dec/bin/ASCII, signed/unsigned integers in both
endiannesses, floats), bounded signature scanner with confidence and analysis/cache integration,
hex overlay for signature ranges, same-length replace with undo, and cancellable background
saving with progress.

Not implemented: insert/delete (requires a variable-length document model), multi-range
selection, bookmarks/annotations, binary comparison and patch history.

## Phase 4 — Platform adapters: **partial**

PS Vita/PSP and PS4 container headers are implemented. PS5 is not implemented and not claimed.
APK is ZIP-level only. No extraction or install validation. Platform adapter abstraction beyond
`IFormatParser` (device workflows, package building) is not started.

## Phase 5 — Disassembly and debugging: **partial — byte listings only**

The Code tab disassembles *bytes* into editable text and assembles them back (see
[CODE-LISTING.md](CODE-LISTING.md)). This is not instruction decoding. There is no Capstone,
no LLDB, no registers/memory/breakpoints UI; those are absent rather than stubbed.

## Phase 6 — Modding studio: **partial — safe byte editing is in**

Implemented: opt-in same-size byte editing in the hex workspace, per-file undo/redo, modified
state tracking, Save / Save As with overwrite confirmation, timestamped backups, atomic
whole-file writes, and unsaved-change prompts on tab close and quit.

Not implemented: inserting/deleting bytes, multi-range editing or paste, asset/config-aware
editing, diff view, modification history beyond the in-memory undo journal, export validation,
package rebuilding, and any write path for encrypted or protected content.

## Phase 7 — Plugin SDK, AI assistant, license manager: **partial — AI assistant in**

A design sketch for plugins exists in [PLUGIN_SDK.md](PLUGIN_SDK.md); there is no loader, no
manifest parser and no sample plugin. The AI assistant is implemented as a local-endpoint
OpenAI-compatible client that proposes validated, undoable byte edits (no hosted account, no
relay). There is no license manager; licensing is a static `LICENSE` file.

## Phase 8 — Optimization, testing, hardening: **in progress**

Done: 182 automated tests in 54 suites (unit, malformed-input, fuzz-style, performance bounds,
widget-level key events, signatures, inspector, replace, editors, parsers, saving),
AddressSanitizer + UBSan run, bounded memory behaviour on an 8 GiB sparse file, no-animation
lightweight mode, thread caps, atomic writes, redacted rotating logs, crash handler, and
cancellable background saving with progress.

Remaining: libFuzzer harnesses, broader UI automation tests, long-running soak tests,
real-hardware low-end benchmarks, and testing against real (authorized) packages.

## Ranked improvements (2026-12-14)

Ordered by value for the next releases. Each entry states why it ranks where it does, and the
only work claimed as done is the work that is in this repository today.

### Tier 1 — release process

| # | Item | Why it ranks here |
| --- | --- | --- |
| 1 | Linux CI that builds, tests, runs ASan/UBSan and packages the tarball | **Done** (`.github/workflows/linux.yml`). 182 tests pass in the normal and the sanitizer job, and the packaged tarball passes its isolated `--selftest`. Before this, every Linux release claim came from one developer machine. |
| 2 | One release script: version from `CMakeLists.txt`, tag must equal `HEAD`, regenerate and verify `releases/SHA256SUMS.txt` | **Done** for the checks: `scripts/release.sh` and `tools/publish-release.ps1` read the version, and both refuse a tag that is not `HEAD`. Still open: the tag `v0.12.0` points several commits behind `main`, and the scripts do not push or move tags themselves. Numbers and tags drift because a human retypes them. |
| 3 | Stop committing build outputs; publish assets from CI and add SBOM + build provenance | Around 80 MB of binaries sit in `releases/`, which bloats clones and gives two sources of truth. Provenance says which commit and runner made an asset. |
| 4 | Sign the checksums (minisign or GPG) and publish the public key | Unsigned sums only prove the file did not corrupt in transit, not who built it. Signing is cheap and makes the existing hashes meaningful. |
| 5 | Commit the Windows release report as release evidence | Windows binaries are cross-built here and never run on Windows. The report already lists passed, failed and not tested; keeping it next to the tag keeps that honest. |

### Tier 2 — features users would notice

| # | Item | Why it ranks here |
| --- | --- | --- |
| 6 | Headless analysis mode (`pkgstudio-cli --json`) | The parsers, signature scanner and cache already work without a window. A JSON mode enables scripting, CI checks and diffing, and reuses code that exists. |
| 7 | Insert and delete bytes in the hex editor | Same-size replace is the main limit of the editing story and blocks most real edits. It needs a variable-length document model, so it is the largest edit to the core. |
| 8 | Verified patch files (create, inspect, apply with checks) | Turns manual byte editing into a shareable artifact, and the undo journal gives the basis for review and rollback. |
| 9 | Crash-safe edit journal on disk | Undo lives in memory today, so a crash loses the edit session. A small journal file makes long editing sessions safe. |
| 10 | PE/ELF imports, exports and section tables, and ZIP64 directories | The parsers stop at headers. Import and export lists are what people open a package to read. |
| 11 | Project asset inventory (sizes, types, duplicates, largest files) | One cheap view over data the project scanner already collects, and it answers the first question asked of any package. |
| 12 | Diagnostics bundle (redacted logs, settings, environment in one archive) | Support and bug reports need this, and the logging layer already redacts. |
| 13 | Finish accessibility: full keyboard paths, focus order, accessible names | Partial today. Keyboard users hit dead ends, and this is correctness, not polish. |

### Tier 3 — larger bets

| # | Item | Why it ranks here |
| --- | --- | --- |
| 14 | Sandboxed plugin runtime | Plugin code is never executed now, only declarative JSON templates. Useful, but it needs a process boundary, a manifest and a permission model first. |
| 15 | Qt translations for the UI | Wide reach, low risk, but no user has asked and the strings keep changing. |
| 16 | macOS packaging | `.github/workflows/macos.yml` can build and test on `macos-14`, but the account cannot start macOS runners, so it is manual and has never run. A `.app` bundle and code signing still have no host here to verify anything, so the result would be an untested claim. |
| 17 | Dockable panels and saved workspace layouts | Phase 2 leftovers. Valuable for power users, disruptive to the current layout code. |

### Deliberately not planned

Auto-updater, licence manager, PS5 package support, telemetry, and more stylesheet rules. Each
one either adds a server or legal surface we cannot support, or adds cost without a user-visible
gain over the items above.

### Suggested 0.13.0 scope

Linux CI gate (in), plus `scripts/release.sh` with the tag and checksum checks, the headless
`pkgstudio-cli` JSON mode, and the crash-safe edit journal.
