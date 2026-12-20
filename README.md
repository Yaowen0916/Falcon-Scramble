# Falcon Scramble!

An unofficial, fan-made preservation project exploring a native Windows
runtime for the classic DOS *Falcon* flight-simulator family, built by
static recompilation (lifting) of the original program logic rather than
by emulation.

> **Status: early proof of concept. Not playable yet.**
> This repository currently documents the runtime, the lifter approach,
> and the planned in-game shell. It contains no game files, no ROMs, and
> no original assets. Players will always supply their own legally
> obtained copy of the game (for example from Steam or GOG).

## Idea

- One launcher menu, **Scramble!** first, followed by the five aircraft:
  F-16A '87, F-16A A.T., F-16A Block 15, F/A-18 Hornet, and
  MiG-29 Fulcrum.
- Single-player first. The LAN free-for-all arena ("Scramble!") is a
  second-phase addition and is **not** a condition for the first release.
- Visual direction: flat-shaded polygons in the spirit of *Wing War* —
  pure colour faces, no textures. Original 2D cockpit art and bitmap
  glyphs are kept; 16:9 means a widened field of view, and the original
  4:3 presentation remains available.
- Positioned as a player-side enhancement for copies players already
  own. Unofficial and not affiliated with the original publishers.

## Current state (2026-12-20)

- The native path runs the DOS entry flow through to the War Room, with
  mouse and keyboard, and the Campaign flow end to end.
- Instant Action flight is **not** through yet. Two recent milestones:
  - **Horizon drawn** (Instant107): the sky/ground horizon function was
    found, but a projection return value carrying a `+0xabcd` bias was
    not subtracted before clamping, so the whole sky/ground quad was
    clipped above the viewport. With the bias subtracted, the horizon
    slot went from 0 to 10530 events; a control run without the
    subtraction reproduces the original zero.
  - **Same-frame composition** (Instant108): horizon, scenery, cockpit,
    HUD, and flip compose in the correct order for 202/202 frames, with
    the bias subtraction fixed as the default host model. Pitch moves
    the horizon corner in the correct direction; roll has not been
    triggered yet.
- Still open: sky/ground span pixels are record-only in the host model,
  roll verification, flight input, and connecting the original call
  chain. Host-model results are never presented as the original call
  chain being connected.

## Repository layout (planned)

| Directory    | Purpose                                                        |
|--------------|----------------------------------------------------------------|
| `poc_host/`  | Host-model experiments and verification harnesses.             |
| `lift_ref/`  | Lifted reference code and differential-test baselines.         |
| `bridge/`    | Glue between lifted code, runtime, renderer, and shell.        |
| `docs/`      | Design notes: runtime/lifter and the planned shell.            |

Host-model work and original-call-chain work are kept in separate
directories and names on purpose, so a passing experiment can never be
mistaken for the real thing.

## Documentation

- [Runtime and lifter](docs/runtime-and-lifter.md) — how the native
  runtime and the static lifter are meant to work, and how progress is
  verified with differential testing.
- [Planned shell](docs/shell.md) — the in-game shell (IMAGE / SOUND /
  CONTROL / LANGUAGE) and the launcher-side helper.

## Ground rules

- No game files, ROMs, extracted assets, or generated code derived from
  the original binaries are committed here. Tools and documentation
  only; players run them against their own files.
- Interception plus redraw (for example through DOSBox) is treated as
  simulation and used only as a capture probe and verification oracle —
  never labelled recompilation.
- When anything is missing, the original presentation wins. The formal
  version plays safe.
