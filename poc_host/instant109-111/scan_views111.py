#!/usr/bin/env python3
"""Instant111 view inventory: resident view dispatch cs:0x35fa.
Offsets/angles only, no game data. Angle unit 0x4000 = circle.
Usage: scan_views111.py [EXE]"""
import sys, struct
sys.path.insert(0, '/home/hatch/workspace/proactivity/'
                'falcon-flight-instant54-20261219/tools')
import overlay_lift as ol
exe = sys.argv[1] if len(sys.argv) > 1 else (
    '/home/hatch/workspace/proactivity/'
    'falcon-flight-instant54-20261219/hidden_local/vfs/FALCON3.EXE')
secs, vecs, res, rel = ol.parse_exe(exe)
resd = res[0xf540:0xf540 + 0x10000]
table = [struct.unpack_from('<H', resd, 0x35fa + 2 * i)[0]
         for i in range(15)]
def deg(v):
    v = v - 0x10000 if v >= 0x8000 else v
    return round(v / 0x4000 * 360, 1)
for idx, h in enumerate(table):
    consts = {}
    ax = None
    pc = h
    for _ in range(30):
        ins = ol.decode(resd, pc)
        if ins is None:
            break
        # mov [0x3874/76/78], imm  /  mov ax, imm then store
        if ins.mnem == 'mov' and len(ins.ops) == 2:
            dst, src = ins.ops
            if dst == ('r16', 'ax') and src[0] == 'imm':
                ax = src[1]
            if dst[0] == 'mem' and dst[3] in (0x3874, 0x3876, 0x3878):
                if src[0] == 'imm':
                    consts[dst[3]] = src[1]
                elif src == ('r16', 'ax') and ax is not None and ax != 0x6ae3:
                    consts[dst[3]] = ax
        if ins.mnem == 'sub' and ins.ops[:1] == [('r16', 'ax')]:
            ax = 0
        pc += ins.length
        if ins.mnem in ('ret', 'retf'):
            break
    print(f'view{idx} handler={h:#06x} const_deg='
          f'{ {hex(k): deg(v) for k, v in consts.items()} }')
