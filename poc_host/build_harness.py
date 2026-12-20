#!/usr/bin/env python3
"""Build menu harness: lifted code one TU per section, host separate.

Generated *_lifted.h headers must already exist in --work (produced
by generate_lifted.py from the player's own executable; never
shipped).  One TU per section keeps compiler memory bounded (a
single TU for ~100k lifted instructions OOMs) and lets host edits
relink without recompiling lifted code.
"""
import argparse, concurrent.futures, os, subprocess, sys

GEN = ['sec1', 'sec2', 'sec3', 'sec4', 'sec11', 'sec12', 'sec13', 'sec14', 'sec15', 'sec5slice', 'sec6', 'sec7', 'sec8', 'sec9', 'sec10', 'sec16', 'sec17', 'sec18', 'sec19', 'sec20', 'sec21', 'sec22', 'sec23', 'sec24', 'sec25', 'sec26', 'sec27', 'sec28', 'sec29', 'sec30', 'sec31', 'sec32', 'sec33', 'sec34', 'sec35', 'sec36', 'sec43', 'sec44', 'sec45', 'sec48', 'sec49', 'sec50', 'sec51', 'sec52', 'sec53', 'sec54', 'sec55', 'sec56', 'sec63', 'sec64', 'sec65', 'resident', 'res_0', 'res_21', 'res_84', 'res_101', 'res_13f', 'res_1a3', 'res_676', 'res_7dd', 'res_7f7', 'res_b95', 'res_be7', 'res_16e', 'res_1a80']

def compile_one(args):
    name, tools, work = args
    cpp = os.path.join(work, f'{name}_tu.cpp')
    with open(cpp, 'w') as f:
        f.write('#include "lift_runtime.h"\n#define static\n')
        f.write(f'#include "{name}_lifted.h"\n#undef static\n')
    obj = os.path.join(work, f'{name}_tu.o')
    hdr = os.path.join(work, f'{name}_lifted.h')
    runtime = os.path.join(tools, 'lift_runtime.h')
    if (os.path.exists(obj) and os.path.getmtime(obj) > os.path.getmtime(hdr)
            and os.path.getmtime(obj) > os.path.getmtime(runtime)):
        return obj
    subprocess.run(['g++', '-w', '-O0', '-std=c++17', '-I', tools,
                    '-I', work, '-c', cpp, '-o', obj], check=True)
    return obj

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--work', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--gen-only', action='store_true',
                    help='force recompiling lifted TUs')
    ap.add_argument('--jobs', type=int, default=2)
    a = ap.parse_args()
    tools = os.path.dirname(os.path.abspath(__file__))
    if a.gen_only:
        for name in GEN:
            obj = os.path.join(a.work, f'{name}_tu.o')
            if os.path.exists(obj):
                os.remove(obj)
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        objs = list(ex.map(compile_one,
                           [(n, tools, a.work) for n in GEN]))
    subprocess.run(['g++', '-w', '-O0', '-std=c++17', '-I', tools,
                    '-I', a.work, '-o', a.out,
                    os.path.join(tools, 'menu_harness.cpp')] + objs,
                   check=True)
    print('built', a.out)
    return 0

if __name__ == '__main__':
    sys.exit(main())
