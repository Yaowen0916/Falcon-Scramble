# poc_host — Falcon 3.05 host model (Instant108 state, 2026-12-20)

This is the host-side model that reached the current milestone:
War Room runs end to end, the horizon is drawn (slot74 0 → 10530),
and horizon → scenery → cockpit → HUD compose in the same frame
(202/202 frames, Instant108). Flight as a whole is not through yet:
the horizon is called by the host model, not yet by the original
call chain, and slot73/74 span pixels are still record-only.

## Files

- `menu_runtime.h` — runtime: DOS/BIOS HLE, overlay loading, tick
  pacing, and the horizon host model (bias subtraction, mode2 default).
- `falcon_menu_host.h` — driver-slot host (War Room / cockpit / HUD
  drawing slots, horizon span recording).
- `lift_runtime.h` — CPU/memory model the lifted code runs against.
- `falcon_driver49_iface.h` — driver entry 49 interface notes in code.
- `menu_gen.h` — declarations only for the locally generated
  lifted-code translation unit. Generated code itself is never
  distributed; it is produced locally from your own game files.
- `menu_harness.cpp` — harness that runs the lifted sections.
- `selftest_menu_host.cpp` — self-test, synthetic inputs only
  (123 checks). Build: `g++ -std=c++17 -O1 -o selftest selftest_menu_host.cpp`
- `build_harness.py` — assembles the local lifted-code TU.
- `flight_probe_instant108.py` — Instant108 frame-composition probe.

## Boundaries

No game files, no ROMs, no generated lifted code, no original text or
assets are included. You need your own legally obtained Falcon 3.05
files; the lifter generates code locally from them. This directory is
the host model (`poc_host/`), kept separate from the original call
chain (`lift_ref/`) and the bridge between them, per
`docs/runtime-and-lifter.md`.
