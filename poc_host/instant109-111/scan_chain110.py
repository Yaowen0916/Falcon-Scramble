#!/usr/bin/env python3
"""Instant110 static scan: horizon call chain + attitude/input fields.
Offsets only, no game data.  Usage: scan_chain110.py [EXE]
Checks: far/near callers of horizon 0x069b / corners 0x1057 /
attitude 0x3ac0 / painter 0x1c5c (control); view dispatch table
cs:0x35fa; object-draw dispatch cs:0x8214; axis/key field refs."""
import sys, struct
sys.path.insert(0, '/home/hatch/workspace/proactivity/'
                'falcon-flight-instant54-20261219/tools')
import overlay_lift as ol
exe = sys.argv[1] if len(sys.argv) > 1 else (
    '/home/hatch/workspace/proactivity/'
    'falcon-startup-dispatcher-20261218/hidden_local/FALCON3.EXE')
secs, vecs, res, rel = ol.parse_exe(exe)
resd = res[0xf540:0xf540 + 0x10000]
targets = {0x69b: 'horizon', 0x1057: 'corners_entry',
           0x3ac0: 'attitude', 0x1c5c: 'painter',
           0x3abb: 'viewmode_set', 0x111d: 'entry111d'}
for s in secs:
    d = s['data']
    for i in range(len(d) - 4):
        if d[i] in (0x9a, 0xea):
            off, seg = struct.unpack_from('<HH', d, i + 1)
            if seg == 0xf54 and off in targets:
                print(f"far sec{s['index']} {i:#x} -> "
                      f"{off:#x} {targets[off]}")
for i in range(len(resd) - 2):
    if resd[i] in (0xe8, 0xe9):
        t = i + 3 + struct.unpack_from('<h', resd, i + 1)[0]
        if t in targets:
            print(f"near resident {i:#x} -> {t:#x} {targets[t]}")
def words(base, n, label):
    print(label, [hex(struct.unpack_from('<H', resd, base + 2*i)[0])
                  for i in range(n)])
words(0x35fa, 15, 'view dispatch cs:35fa')
words(0x8214, 3, 'obj draw dispatch cs:8214')
for t in (0x3874, 0x3876, 0x3878, 0x3886, 0x2b7e, 0x2b80,
          0x2b82, 0x2b84, 0x5bfe, 0x5bf3):
    n = sum(1 for i in range(len(resd) - 1)
            if struct.unpack_from('<H', resd, i)[0] == t)
    print(f"resident word refs {t:#x}: {n}")
