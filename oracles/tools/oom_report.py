#!/usr/bin/env python3
"""Aggregate oom.c sweep output.
usage: oom_report.py LABEL SWEEP.txt   -> prints totals, abort count by site, and a RESULT-able summary on stdout
Site = first (innermost) frame, inlined frames included, whose source file is under crates/ (our code, not std)."""
import re, sys, collections, subprocess, functools

label, path = sys.argv[1], sys.argv[2]
tot = collections.Counter(); sites = collections.Counter()

@functools.lru_cache(None)
def resolve(addr):
    mod, off = addr.rsplit('+', 1)
    out = subprocess.run(['addr2line', '-e', mod, '-f', '-i', '-C', off], capture_output=True, text=True).stdout.split('\n')
    pairs = list(zip(out[0::2], out[1::2]))
    for fn, loc in pairs:
        if '/crates/' in loc:
            return re.sub(r'^.*/crates/', 'crates/', loc), re.sub(r'<.*', '', fn)
    return None

for line in open(path):
    if ' SUMMARY ' in line or line.startswith('SUMMARY'):
        for k, v in re.findall(r'(\w+)=(\d+)', line.split('SUMMARY', 1)[1]):
            tot[k] += int(v)
    elif 'CRASHSITE' in line:
        frames = line.split('CRASHSITE', 1)[1].split()[1:]
        s = None
        for fr in frames:
            s = resolve(fr)
            if s: break
        sites[s or ('(no crates/ frame)', '?')] += 1

injections = tot['tested']
aborts = tot['crash']
print(f'{label}: injections={injections} clean_nomem={tot["clean_nomem"]} null_parser={tot["null_parser"]} '
      f'ok_despite_fail={tot["ok_despite_fail"]} aborts={aborts} hang={tot["hang"]} leak={tot["leak"]} badfree={tot["badfree"]}')
if sites:
    print(f'{label}: aborts by site (file:line function)')
    for (loc, fn), n in sites.most_common():
        print(f'  {n:6d}  {loc}  {fn}')
    adapter = sum(n for (loc, fn), n in sites.items() if 'axexpat-capi/' in loc)
    print(f'{label}: aborts in axexpat-capi (C-callback adapter) = {adapter}, in expat core = {sum(sites.values()) - adapter}')
print(f'KV injections={injections} aborts={aborts} sites={len(sites)} hang={tot["hang"]} leak={tot["leak"]} badfree={tot["badfree"]}')
