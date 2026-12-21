#!/usr/bin/env python3
"""Splice newly reachable resident instructions into the local
generated resident header (local only; generated code never ships).
Usage: splice_resident.py EXE HEADER ENTRY_HEX [ENTRY...]"""
import re
import sys

sys.path.insert(0, '/home/hatch/workspace/proactivity/'
                'falcon-flight-instant54-20261219/tools')
import overlay_lift as ol

exe, header = sys.argv[1], sys.argv[2]
entries = [int(x, 0) for x in sys.argv[3:]]
secs, vecs, res, rel = ol.parse_exe(exe)
data = res[0xF54 * 16:]
ins, far, uns = ol.reachable(data, entries, 0xF54, len(data) // 16)
hdr = open(header).read()
have = {int(x, 16) for x in re.findall(r'case 0x([0-9A-F]+): return', hdr)}
new = {p: i for p, i in ins.items() if p not in have}
print('reachable', len(ins), 'new', len(new), 'unsupported', len(uns))
if not new:
    sys.exit(0)
frag = ol.emit(ins, entries, 0xF54, len(data) // 16,
               'resident_run', 'resident',
               {(sg - 0xF54) * 16 + off for off, sg in rel})
# dispatch-return cases
cases = [c for c in re.findall(r'      case 0x[0-9A-F]+: return 0x[0-9A-F]+;\n', frag)
         if int(c.split('0x')[1].split(':')[0], 16) in new]
hdr = hdr.replace('      default: return -1;\n',
                  ''.join(cases) + '      default: return -1;\n', 1)
# instruction blocks: from first L_ label to L_dispatch
start = frag.index('  L_')
end = frag.index('  L_dispatch:')
allblocks = frag[start:end]
parts = re.split(r'(?=  L_[0-9A-F]+: \{)', allblocks)
blocks = ''.join(b for b in parts
                 if b.startswith('  L_') and
                 int(b[4:b.index(':')], 16) in new)
# goto cases
gcases = [c for c in re.findall(r'      case 0x[0-9A-F]+: goto L_[0-9A-F]+;\n', frag)
          if int(c.split('0x')[1].split(':')[0], 16) in new]
hdr = hdr.replace('      default:\n        if (getenv("FALCON_DISPATCH_WATCH")',
                  ''.join(gcases) +
                  '      default:\n        if (getenv("FALCON_DISPATCH_WATCH")', 1)
# insert blocks before L_dispatch label of the real header
idx = hdr.index('  L_dispatch:')
hdr = hdr[:idx] + blocks + hdr[idx:]
open(header, 'w').write(hdr)
print('spliced', len(cases), 'cases', len(gcases), 'goto cases')
