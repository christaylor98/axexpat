#!/usr/bin/env python3
"""Analyse fuzz logs from fz.c (libs in order: ours, C 2.10.0, C 2.11.0; two modes each: whole buffer, chunked).
usage: fz_analyze.py LOGPREFIX  -> prints counters; KV line has the gate metrics.
BUG  = ours differs from C 2.10.0 and C 2.11.0 agrees with C 2.10.0 (so not upstream drift)
DRIFT = ours differs from C 2.10.0 and C 2.11.0 also differs from C 2.10.0 (informational, R1 target)"""
import sys, glob, collections
pre = sys.argv[1]; C = collections.Counter(); ex = collections.defaultdict(list)
def v(t):
    if t.startswith('K'): return t
    ok, code, line, col, h = t.split(':'); return f'{"OK" if ok == "1" else "ERR"}{code}'
for fn in sorted(glob.glob(pre + '*.log')):
    for ln in open(fn):
        p = ln.split(' |')
        if len(p) != 7: continue
        ci = int(p[0].split()[0]); r = [x.strip() for x in p[1:]]
        C['cases'] += 1
        for i, n in enumerate(('ours', 'c2100', 'c2110')):
            for m in (0, 1):
                t = r[i * 2 + m]
                if t.startswith('K1'): C[f'crash_{n}'] += 1; ex[f'crash_{n}'].append((fn, ci))
                if t.startswith('K2'): C[f'timeout_{n}'] += 1; ex[f'timeout_{n}'].append((fn, ci))
        for m in (0, 1):
            a, b, c = r[m], r[2 + m], r[4 + m]
            if a.startswith('K') or b.startswith('K'): continue
            if not c.startswith('K') and v(a) != v(c): C['verdict_diff_vs_2_11_0'] += 1
            if v(a) != v(b):
                drift = (not c.startswith('K')) and v(c) != v(b)
                C['verdict_diff_drift' if drift else 'verdict_diff_bug'] += 1
                if not drift: ex['bug'].append((fn, ci, m, v(a), v(b)))
            elif a.split(':')[-1] != b.split(':')[-1]:
                C['event_hash_diff'] += 1; ex['evdiff'].append((fn, ci, m))
for k in sorted(C): print(f'{k}={C[k]}', end='  ')
print()
for k, l in ex.items(): print(' ', k, len(l), l[:5])
bug = C['verdict_diff_bug'] + C['event_hash_diff']
print(f"KV cases={C['cases']} crashes_ours={C['crash_ours']} timeouts_ours={C['timeout_ours']} diffs_vs_2_10_0={bug} diffs_vs_2_11_0_info={C['verdict_diff_vs_2_11_0']} crashes_c={C['crash_c2100']+C['crash_c2110']}")
sys.exit(1 if (C['crash_ours'] or C['timeout_ours'] or bug) else 0)
