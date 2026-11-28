#!/usr/bin/env python3
"""Run the attack + benign suite through atk drivers for ours / C 2.10.0 / C 2.11.0.
usage: atk_run.py INDIR DRV_OURS DRV_C2100 DRV_C2110 [DATA_DIR] -> table; KV line; exit 1 if ours != C 2.10.0 on any row"""
import os, sys, time, json, resource, subprocess, threading, collections
indir, d_ours, d_c0, d_c1 = sys.argv[1:5]; extra = sys.argv[5] if len(sys.argv) > 5 else None
files = sorted(f for f in os.listdir(indir) if f.endswith('.xml'))
if extra: files += sorted('data:' + f for f in os.listdir(extra) if f.endswith('.xml'))
ATTACK = ('bl_', 'quad_', 'nested_attr', 'pe_laugh', 'boundary_big', 'pe_ext1', 'pe_ext2', 'pe_ext3')

def run(drv, path, pe, em):
    def pre(): resource.setrlimit(resource.RLIMIT_AS, (8 << 30, 8 << 30))
    t = time.time()
    p = subprocess.Popen([drv, path, str(pe)] + (['1'] if em else []), stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, preexec_fn=pre)
    buf = []; th = threading.Thread(target=lambda: buf.append(p.stdout.read())); th.start(); killed = False
    while True:
        pid, status, ru = os.wait4(p.pid, os.WNOHANG)
        if pid: break
        if time.time() - t > 60: p.kill(); killed = True; pid, status, ru = os.wait4(p.pid, 0); break
        time.sleep(0.01)
    th.join(); out = (buf[0].decode().strip() if buf else '')
    v = 'TIMEOUT>60s' if killed else ('SIGNAL %d' % os.WTERMSIG(status) if os.WIFSIGNALED(status) else (out or 'rc=%d' % os.WEXITSTATUS(status)))
    return v, round(time.time() - t, 2), round(ru.ru_maxrss / 1024, 1)

rows = []; K = collections.Counter(); maxrss = 0
for f in files:
    path = os.path.join(extra, f[5:]) if f.startswith('data:') else os.path.join(indir, f)
    name = f.replace('data:', '')
    em = name.startswith(('pe_ext', 'ext_'))
    kind = 'attack' if name.startswith(ATTACK) else ('ext' if em else 'benign')
    for pe in ((2,) if em else (0, 2)):
        r = [run(d, path, pe, em) for d in (d_ours, d_c0, d_c1)]
        short = lambda v: ' '.join(x for x in v.split() if not x.startswith(('line=', 'col=', 'hash=')) ) [:60]
        same0 = r[0][0] == r[1][0]; same1 = r[0][0] == r[2][0]
        K['rows'] += 1; K[kind] += 1
        if not same0: K['diffs_vs_2_10_0'] += 1
        if not same1: K['diffs_vs_2_11_0_info'] += 1
        if kind == 'attack' and 'code=43' not in r[0][0] and 'ERR' not in r[0][0]: K['attacks_not_rejected_ours'] += 1
        if kind == 'benign' and r[1][0].startswith('OK') and not r[0][0].startswith('OK'): K['benign_rejected_ours_accepted_by_c'] += 1
        maxrss = max(maxrss, r[0][2])
        print(f'  {kind:6s} {name:28s} pe={pe} ours[{short(r[0][0])} {r[0][1]}s {r[0][2]}MB] c2100[{short(r[1][0])}] {"SAME" if same0 else "DIFF"}', flush=True)
        if not same0: print(f'      ours : {r[0][0]}\n      c2100: {r[1][0]}', flush=True)
print(f"KV rows={K['rows']} attack_rows={K['attack']} benign_rows={K['benign']} ext_rows={K['ext']} diffs_vs_2_10_0={K['diffs_vs_2_10_0']} "
      f"attacks_not_rejected={K['attacks_not_rejected_ours']} benign_rejected_but_c_accepts={K['benign_rejected_ours_accepted_by_c']} "
      f"diffs_vs_2_11_0_info={K['diffs_vs_2_11_0_info']} max_rss_mb={maxrss}")
sys.exit(1 if (K['diffs_vs_2_10_0'] or K['attacks_not_rejected_ours'] or K['benign_rejected_ours_accepted_by_c']) else 0)
