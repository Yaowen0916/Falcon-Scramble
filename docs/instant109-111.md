# Instant109-111 progress (2026-12-21)

Code/text only. No game files, images, generated code, or raw traces.

## Instant109 - sky/ground drawn by the original call chain
- Root cause found: `0xabcd` is the original self-modifying code's placeholder
  immediate. The lifter froze it as a constant, corrupting clip intersections
  and edge-table x values.
- Fix: when the immediate is `0xabcd`, the lifter reads back the runtime
  operand the original code patched in memory. The earlier host horizon model
  and bias subtraction (Instant105-108) are retired.
- Span format: slot73 returns row offset; slot74 span table entries are
  x-start, x-end, colour. Sky 17 rows (colours 186-193), ground 9 rows
  (200-203); 474,240 px drawn, 0 anomalous spans.

## Instant110 - roll verified
- Heading/pitch/roll are three adjacent fields. 22.5 deg horizon slope
  -0.414 = -tan(22.5 deg), mirrored in reverse, 45 deg slope +/-1.0.
  Pitch moves both horizon corners together.

## Instant111 - input blocker located
- Keyboard bitmap injection per tick works; latch written once. The blocker
  is the IRQ8 timer chain not reaching the resident handler, so axis
  counters and attitude stay at zero. Next: wire the IRQ8 chain (or lift
  sec5 0x512f), then verify natural pitch/roll and throttle.
- View census: the original fifteen view slots already include +/-30 deg,
  +/-90 deg, rear 180 deg, up/down and dynamic padlock views. Side/rear
  cockpit art is new art to be supplied later; no original art is included.

Flight overall is not through yet; no takeoff is claimed.
