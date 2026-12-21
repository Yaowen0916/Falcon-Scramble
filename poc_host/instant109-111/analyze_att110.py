#!/usr/bin/env python3
"""Instant110: summarise ATT110 sweep lines by phase (median corner
y left/right, slope).  Usage: analyze_att110.py <err>"""
import re, statistics, sys, collections
rows = []
for line in open(sys.argv[1], errors='replace'):
    if not line.startswith('ATT110'):
        continue
    d = dict(re.findall(r'(\w+)=(-?\d+)', line))
    m = re.search(r'ee4=(-?\d+),(-?\d+) ee8=(-?\d+),(-?\d+)', line)
    if m:
        d['lx'], d['ly'], d['rx'], d['ry'] = map(int, m.groups())
    rows.append({k: int(v) for k, v in d.items()})
by = collections.defaultdict(list)
for r in rows:
    by[r['phase']].append(r)
names = {0:'base',1:'roll+400',2:'roll-400',3:'roll+800',
         4:'roll-800',5:'pitch+400',6:'pitch-400',
         7:'pitch+400 roll+400',8:'base2/keyboard'}
for ph in sorted(by):
    rs = by[ph]
    # use second half of phase (settled), except keyboard phase
    use = rs if ph == 8 else rs[len(rs)//2:]
    med = lambda k: statistics.median(r[k] for r in use)
    print(f"phase {ph} {names.get(ph,'')} n={len(rs)} "
          f"pitch={med('pitch')} roll={med('roll')} "
          f"nat76={med('nat76')} nat78={med('nat78')} "
          f"L=({med('lx')},{med('ly')}) R=({med('rx')},{med('ry')}) "
          f"dy_R-L={med('ry')-med('ly')} midy={(med('ly')+med('ry'))/2}")
if rows:
    r8 = by.get(8, [])
    if r8:
        print('phase8 nat76 range', min(r['nat76'] for r in r8),
              max(r['nat76'] for r in r8),
              'nat78 range', min(r['nat78'] for r in r8),
              max(r['nat78'] for r in r8),
              'yaw range', min(r['yaw'] for r in r8),
              max(r['yaw'] for r in r8))
