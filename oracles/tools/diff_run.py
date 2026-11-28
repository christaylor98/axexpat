#!/usr/bin/env python3
"""Differential corpus runner: run driver A (ours) and driver B (C reference) on every file; compare full event
stream incl. positions (sha256) and the final RESULT verdict (OK/ERR + code).
usage: diff_run.py CORPUS.txt DRV_A DRV_B OUTFILE [jobs]    exit 1 on any difference"""
import sys, subprocess, hashlib, re, os, time
from concurrent.futures import ThreadPoolExecutor

corpus, da, db, outf = sys.argv[1:5]
jobs = int(sys.argv[5]) if len(sys.argv) > 5 else 8
files = [l.rstrip('\n') for l in open(corpus) if l.strip()]
pos = re.compile(rb' @\d+:\d+:-?\d+$'); rpos = re.compile(rb' line=\d+ col=\d+ byte=-?\d+$')

def run(drv, f):
    p = subprocess.Popen(['bash', '-c', 'ulimit -v 6000000; exec timeout 120 "$0" "$1"', drv, f],
                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    h = hashlib.sha256(); hnp = hashlib.sha256(); last = b''
    for line in p.stdout:
        line = line.rstrip(b'\n'); h.update(line + b'\n')
        hnp.update((rpos.sub(b'', line) if line.startswith(b'RESULT') else pos.sub(b'', line)) + b'\n'); last = line
    rc = p.wait()
    m = re.match(rb'RESULT (OK|ERR) code=(\d+)', last)
    return rc, h.hexdigest(), hnp.hexdigest(), (m.group(1).decode(), int(m.group(2))) if m else ('NORESULT', -1)

def one(f):
    a = run(da, f); b = run(db, f)
    return f, a, b

n = vd = od = crash = 0; t0 = time.time(); lines = []
with ThreadPoolExecutor(jobs) as ex:
    for i, (f, a, b) in enumerate(ex.map(one, files), 1):
        n += 1
        kind = None
        if a[0] != b[0]: kind = 'RC'; crash += 1
        elif a[3] != b[3]: kind = 'VERDICT'; vd += 1
        elif a[1] != b[1]:
            kind = 'POSITION' if a[2] == b[2] else 'OUTPUT'; od += 1
        if kind: lines.append(f'{kind}\t{f}\tours={a[3]} ref={b[3]} rc={a[0]}/{b[0]}')
        if i % 250 == 0 or i == len(files):
            print(f'  [{time.strftime("%H:%M:%S")}] {i}/{len(files)} files, verdict_diffs={vd} output_diffs={od} rc_diffs={crash} ({time.time()-t0:.0f}s)', flush=True)
open(outf, 'w').write('\n'.join(lines) + ('\n' if lines else ''))
print(f'KV files={n} verdict_diffs={vd} output_diffs={od} rc_diffs={crash}')
sys.exit(1 if (vd or od or crash) else 0)
