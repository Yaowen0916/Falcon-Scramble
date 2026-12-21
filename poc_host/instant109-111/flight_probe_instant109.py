#!/usr/bin/env python3
"""Instant109 probe: slot73/74 span drawing + SMC operand fix.
Scenario Campaign Falcons/Kuwait -> Instant, flag fix + sibling
tail on (Instant6 route). Extra env from argv pairs KEY=VAL.
Self-written; no game assets."""
import os, subprocess, sys, time
ROOT = '/home/hatch/workspace/proactivity/falcon-flight-instant54-20261219'
GEN = os.path.join(ROOT, 'hidden_local', 'gen26')
SCRIPT = ('1000:mouse:284,164,0;1060:mouse:284,164,1;'
          '1140:mouse:284,164,0;3000:mouse:295,25,0;'
          '3060:mouse:295,25,1;3140:mouse:295,25,0;'
          '6500:mouse:160,100,0;6560:mouse:160,100,1;'
          '6640:mouse:160,100,0;12000:key:28;16000:key:28;'
          '20000:key:28;24000:mouse:160,100,1;24140:mouse:160,100,0')
def main():
    tag = sys.argv[1]
    extra = dict(kv.split('=', 1) for kv in sys.argv[2:])
    env = dict(os.environ, FALCON_AUTOKEY='1',
               FALCON_AUTOKEY_UNTIL_TICK='950',
               FALCON_STOP_TICKS='80000', FALCON_SEC2_STACK_GUARD='1', FALCON_SEC2_SNAP_BYTES='128', FALCON_SEC2_RESTORE_SEQ='32,28', FALCON_CS37_WATCH='1',
               FALCON_VFS_DIR=os.path.join(ROOT, 'hidden_local', 'vfs'),
               FALCON_FILE_WATCH='1', FALCON_TRACE_TAIL='1',
               FALCON_TRACE_NOPORT='1', FALCON_FLIP_IRQ8='1',
               FALCON_FLIP_IRQ8_AFTER_TICK='3000', FALCON_SOUND_HLE='1',
               FALCON_MTV_FLAG_INIT='1', FALCON_BIOS_TICK='1', FALCON_SIBLING_TAIL='1',
               FALCON_SCRIPT=os.environ.get('SCRIPT_OVERRIDE', SCRIPT), FALCON_STEP_LIMIT='2000000000')
    for k, v in extra.items():
        if v == '-':
            env.pop(k, None)
        else:
            env[k] = v
    t0 = time.time()
    try:
        out = subprocess.run([os.path.join(ROOT,'hidden_local','menu_harness109'),
                              os.path.join(GEN, 'blob.bin'),
                              os.path.join(GEN, 'startup_cases.txt')],
                             capture_output=True, text=True, errors='replace',
                             timeout=int(os.environ.get('PROBE_TIMEOUT','900')), env=env)
        stdout, stderr = out.stdout, out.stderr
    except subprocess.TimeoutExpired as e:
        stdout = (e.stdout or b'').decode(errors='replace') \
            if isinstance(e.stdout, bytes) else (e.stdout or '')
        stderr = (e.stderr or b'').decode(errors='replace') \
            if isinstance(e.stderr, bytes) else (e.stderr or '')
        print('HOST TIMEOUT')
    open(os.path.join(ROOT, 'hidden_local', f'i109_{tag}.out'), 'w').write(stdout)
    open(os.path.join(ROOT, 'hidden_local', f'i109_{tag}.err'), 'w').write(stderr)
    print('elapsed %.1fs' % (time.time() - t0))
    for line in stdout.splitlines():
        if line.startswith(('CASE ', 'TEXT ', 'SECTIONLOADS',
                            'INPUTSTATE ', 'FARHIST', 'INTHIST')):
            print(line[:400])
        elif line.startswith('DRIVER'):
            d = line.split()[1:]
            print('driver', len(d), 'slot73', d.count('73'), 'slot74', d.count('74'))
    hz=[l for l in stderr.splitlines() if l.startswith(('FRAME108','SPAN109','HORIZON109'))]
    print('horizon lines', len(hz))
    for l in hz[:25]: print(l)
    opens = [l for l in stderr.splitlines() if l.startswith('FILEOPEN')]
    print('fileopens', len(opens), opens[-3:])
if __name__ == '__main__':
    main()
