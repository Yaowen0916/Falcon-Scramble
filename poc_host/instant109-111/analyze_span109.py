#!/usr/bin/env python3
"""Instant109 span analysis: parse HORIZON109 totals from harness
.out files and compare formal vs control runs.  Self-written; no
game assets.  Usage: analyze_span109.py formal.out [ctrl.out]"""
import re
import sys


def parse(path):
    rec = {}
    for line in open(path, errors='replace'):
        if line.startswith('DRIVER'):
            d = line.split()[1:]
            rec['driver'] = len(d)
            rec['slot73'] = d.count('73')
            rec['slot74'] = d.count('74')
            rec['seq'] = d
        elif line.startswith('HORIZON109 '):
            for k, v in re.findall(r'(\w+)=(-?\d+)(?=\s|$)', line):
                rec[k] = int(v)
            m = re.search(r'x=(-?\d+)\.\.(-?\d+) y=(-?\d+)\.\.(-?\d+) '
                          r'color=(-?\d+)\.\.(-?\d+)', line)
            if m:
                rec['x_range'] = (int(m.group(1)), int(m.group(2)))
                rec['y_range'] = (int(m.group(3)), int(m.group(4)))
                rec['color_range'] = (int(m.group(5)), int(m.group(6)))
        elif line.startswith('HORIZON109COLORS'):
            rec['colors'] = {int(a): int(b) for a, b in
                             re.findall(r'(\d+):(\d+)', line)}
        elif line.startswith('PAGEA'):
            rec['page'] = line.strip()
        elif line.startswith('TEXT '):
            rec['text'] = line.strip()
    return rec


def main():
    f = parse(sys.argv[1])
    print('formal driver', f.get('driver'), 'slot73', f.get('slot73'),
          'slot74', f.get('slot74'))
    print('rows', f.get('rows'), 'spans', f.get('spans'),
          'pixels', f.get('pixels'), 'abcd_spans', f.get('abcd'),
          'clipped', f.get('clipped'))
    print('x', f.get('x_range'), 'y', f.get('y_range'),
          'color', f.get('color_range'))
    if f.get('colors'):
        cols = sorted(f['colors'])
        print('gradient colours', len(cols), cols[0], '..', cols[-1],
              'pixels/colour min', min(f['colors'].values()),
              'max', max(f['colors'].values()))
    print(f.get('page'))
    if len(sys.argv) > 2:
        c = parse(sys.argv[2])
        print('ctrl driver', c.get('driver'), 'slot74', c.get('slot74'),
              'pixels', c.get('pixels'))
        stripped = [x for x in f['seq'] if x not in ('73', '74', '23')]
        ctrl = [x for x in c['seq'] if x != '23']
        print('non-horizon sequence identical to ctrl:',
              stripped == ctrl, len(stripped), len(ctrl))
        print('ctrl', c.get('page'))


if __name__ == '__main__':
    main()
