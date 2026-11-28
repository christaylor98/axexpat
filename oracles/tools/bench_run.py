#!/usr/bin/env python3
"""usage: bench_run.py CPU RUNS WORKLOADS... where each workload is NAME=arg,arg  and libs come from env BENCH_LIBS="id=path ..."
Interleaved runs (lib order rotates within each round), pinned with taskset; prints median/min/max MB/s and load average."""
import os, sys, subprocess, statistics
cpu, runs = sys.argv[1], int(sys.argv[2]); libs = [x.split('=') for x in os.environ['BENCH_LIBS'].split()]
work = [w.split('=', 1) for w in sys.argv[3:]]
print(f'load average at start: {os.getloadavg()}  (cpu pinned: {cpu}, nproc={os.cpu_count()})', flush=True)
for wname, wargs in work:
    res = {i: [] for i, _ in libs}
    for r in range(runs):
        for i, b in libs:
            o = subprocess.run(['taskset', '-c', cpu, b] + wargs.split(','), capture_output=True, text=True).stdout.split()
            res[i].append(float(o[1]))
        print(f'  [{wname}] round {r+1}/{runs} done  load={os.getloadavg()[0]:.1f}', flush=True)
    print(f'## {wname}  (MB/s, median [min-max] of {runs})')
    for i, _ in libs:
        v = res[i]; print(f'  KVB {wname.split()[0]} {i} median={statistics.median(v):.1f} min={min(v):.1f} max={max(v):.1f}')
print(f'load average at end: {os.getloadavg()}')
