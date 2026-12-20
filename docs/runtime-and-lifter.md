# Runtime and lifter

## Approach

The main road is a **native overlay lifter**: the original DOS program's
logic — including its overlay sections — is statically recompiled
(lifted) into native code, and a small Windows runtime provides the
services the lifted code expects (timing, input, file access, drawing
primitives, MIDI output).

Interception plus redraw through an emulator such as DOSBox is kept only
as a capture probe and a verification oracle. That is simulation, not
recompilation, and the project names it as such.

## What the runtime must provide

- **Timing**: a deterministic tick model. Timer interrupts and `dt` are
  replayed from fixed steps during verification so frame-rate jitter
  never leaks into state comparison.
- **Input**: keyboard first (the original style), mouse, and flight
  sticks. Engines poll devices themselves; the launcher never forwards
  input per frame. Buffer depth 1, no smoothing — control latency is a
  design constraint, not an afterthought.
- **Drawing**: the original drawing calls are separated into layers
  (horizon, scenery polygons, lines, cockpit, HUD text) so the renderer
  can redraw them as flat-shaded polygons while keeping the original
  bitmap glyphs and palette behaviour.
- **Sound**: original MIDI is routed to the player's chosen device;
  nothing is hard-coded to one synth.

## Labelling during the lift

State is labelled while lifting, not retrofitted afterwards: position,
attitude, speed, flight input, spawn, and hit events, plus hooks for
text/language, configuration, cover/model linkage, and the future arena.
Hooks need explicit function names, data structures, and a test basis.

## Verification: differential testing

Progress is measured against the original, not by eyeballing output.

- **Freeze inputs and time.** The same scripted input sequence drives
  the reference (DOSBox) and the native build; keyboard, mouse, and
  stick events replay deterministically.
- **Compare boundary events first** — overlay swaps, function entry/exit,
  key state slots — and only open fine-grained traces where the two
  sides first diverge.
- **Masks have tiers and expiry dates.** Hard masks for meaningless
  padding, transform masks for known conversions (for example the
  `0xabcd` projection bias, counted on every hit), tolerance masks for
  fixed-point rounding, and phase masks for temporary PoC noise. Every
  temporary mask carries an owner, a reason, and the milestone by which
  it must be removed.
- **Failures are bucketed**, not averaged into one pass rate:
  `CFG` (indirect jumps / jump tables), `OVL` (overlay paging,
  self-modifying code, memory model), `FIX` (fixed-point arithmetic and
  physics slots), and `IO` (interrupts, ports, timing).
- **MTFD** (mean ticks to first divergence) is the headline progress
  metric: how long the native build tracks the reference before the
  first unmasked divergence.

## Golden path and definition of done (phase 1)

Phase 1 locks to a single baseline version (Falcon 3.05) and one golden
path: **Instant Action take-off → attitude/throttle changes → return or
crash → debrief**. Other aircraft and cross-version sharing wait until
that path is through.

The golden path counts as done only when all three gates pass on the
fixed input script:

1. Zero `OVL` desyncs and zero `CFG` violations for the whole run.
2. No one-directional drift in key `FIX` slots (horizon, attitude).
3. MTFD covers the entire script without interruption.

Cold-boot initialisation is excluded from scoring: overlay changes
before the first stable baseline point (main menu or Instant Action)
do not count as desyncs.

## Known open items

- Sky/ground span pixels are still record-only in the host model;
  decoding the span format is the next rendering step.
- Roll has not been triggered yet. Order of work: verify roll direction
  in the host model, then sky/ground pixels, then a small original
  call-chain segment compared snapshot by snapshot — one variable at a
  time.
- Flight input, combat state, campaign AI, and the earlier Falcon /
  Falcon A.T. generations come after the golden path.
