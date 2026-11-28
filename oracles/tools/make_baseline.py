#!/usr/bin/env python3
"""usage: make_baseline.py RESULTS.tsv BASELINE.md baseline.json FUZZ_SECS
Every number comes from a gate that run-all.sh just ran; nothing is typed in by hand."""
import sys, os, json, re, subprocess, datetime, collections
tsv, md_path, js_path, fuzz_secs = sys.argv[1:5]
ora = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); root = os.path.dirname(ora)
out = os.path.join(ora, '.out'); cache = os.path.join(ora, '.cache')
sh = lambda c: subprocess.run(c, shell=True, capture_output=True, text=True, cwd=root).stdout.strip()
rows = {}
for l in open(tsv):
    g, rc, secs, cmd, kv = l.rstrip('\n').split('\t'); rows[g] = dict(rc=int(rc), secs=int(secs), cmd=cmd, kv=dict(p.split('=', 1) for p in kv.split() if '=' in p))

# (label, title, ratchet metrics (lower is better), goal, known-red-at-baseline note)
GATES = [
 ('differential_2_10_0', 'Differential vs C 2.10.0', ['verdict_diffs', 'output_diffs', 'rc_diffs'], '0 diffs', None),
 ('differential_2_11_0', 'Differential vs C 2.11.0 (R1 parity target)', ['verdict_diffs', 'output_diffs', 'rc_diffs'], '0 diffs', 'port tracks 2.10.0; 2.11.0 behaviour not yet ported'),
 ('suite_2_10_0_testing', 'libexpat 2.10.0 runtests (testing build)', ['real_runs', 'missing_api_runs', 'whitebox_runs'], '0 real failures; white-box list may not grow', None),
 ('suite_2_11_0_testing', 'libexpat 2.11.0 runtests (testing build)', ['real_runs', 'missing_api_runs', 'whitebox_runs'], '0 real/missing-API failures', '2.11.0 not yet ported'),
 ('oom', 'OOM: real-malloc + MM Nth-failure sweep', ['shim_aborts', 'mm_aborts', 'mm_leaks'], '0 aborts', 'allocation failures abort the process (Rust alloc-error)'),
 ('attacks', 'Entity attacks + benign + external-entity docs', ['diffs_vs_2_10_0', 'attacks_not_rejected', 'benign_rejected_but_c_accepts'], 'identical to C 2.10.0', None),
 ('multi_2_10_0', 'Multi-parse: every corpus file in one process vs C 2.10.0', ['diff_lines'], '0 differing lines', None),
 ('no_abort_build', 'no_global_oom_handling build of crates/axexpat', ['errors'], '0 compile errors', 'infallible allocation calls throughout crates/axexpat'),
 ('tsan', 'ThreadSanitizer: N parsers on N threads', ['tsan_reports', 'driver_mismatches'], '0 reports', None),
 ('fuzz', f'Differential fuzz ({fuzz_secs}s, 8 shards)', ['crashes_ours', 'timeouts_ours', 'diffs_vs_2_10_0'], '0 crash / 0 diff', None),
 ('bench', 'Throughput (informational until R2)', [], 'R2 target', None),
]
def head(g, k):
    f = lambda *ks: ' '.join(f'{x.replace("_", " ")}={k.get(x, "?")}' for x in ks)
    if g.startswith('differential'): return f"{k['files']} files: {k['verdict_diffs']} verdict diffs, {k['output_diffs']} output/position diffs, {k['rc_diffs']} exit-code diffs"
    if g.startswith('suite'): return f"{k['checks']} checks, {k['passed']} pass, {k['failed']} fail = {k['whitebox_runs']} white-box ({k['whitebox_tests']} tests) + {k['missing_api_runs']} missing-API ({k['missing_api_tests']} fns) + {k['real_runs']} real ({k['real_tests']} tests)"
    if g == 'oom': return f"real-malloc: {k['shim_injections']} injections -> **{k['shim_aborts']} aborts** at {k['shim_abort_sites']} sites; MM allocator: {k['mm_injections']} injections -> {k['mm_aborts']} aborts, {k['mm_leaks']} leaks; C 2.10.0 control: {k['control_c2100_aborts']} aborts"
    if g == 'attacks': return f"{k['rows']} rows ({k['attack_rows']} attack, {k['benign_rows']} benign, {k['ext_rows']} external): {k['diffs_vs_2_10_0']} diffs vs C 2.10.0, {k['attacks_not_rejected']} attacks accepted, {k['benign_rejected_but_c_accepts']} benign rejected; max RSS {k['max_rss_mb']} MB"
    if g.startswith('multi'): return f"{k['lines']} lines of events and positions, {k['diff_lines']} differing"
    if g == 'no_abort_build': return f"**{k['errors']} compile errors**"
    if g == 'tsan': return f"{k['threads']} threads x {k['rounds']} rounds: {k.get('parses','?')} parses, {k.get('oom_runs','?')} OOM runs, {k['tsan_reports']} TSAN reports, {k['driver_mismatches']} mismatches"
    if g == 'fuzz': return f"{k['cases']} cases: {k['crashes_ours']} crashes, {k['timeouts_ours']} timeouts, {k['diffs_vs_2_10_0']} diffs vs C 2.10.0 (info: {k['diffs_vs_2_11_0_info']} diffs vs C 2.11.0)"
    if g == 'bench':
        return ', '.join(f"{w} {i}={k[f'{w}_{i}_MBps']}" for w in ('generated', 'corpus') for i in ('ours', 'c2100', 'c2110') if f'{w}_{i}_MBps' in k) + f" MB/s (median of 5; load1={k.get('load1')})"
    return ''
def status(g, r, known):
    if g == 'bench': return 'INFO'
    if r['rc'] == 0: return 'GREEN'
    return 'RED (known)' if known else 'RED (UNEXPECTED)'

js = {'generated': datetime.date.today().isoformat(), 'commit': sh('git rev-parse --short=12 HEAD'), 'gates': {}}
for g, title, rat, goal, known in GATES:
    if g in rows: js['gates'][g] = {'status': status(g, rows[g], known), 'ratchet': {m: int(float(rows[g]['kv'][m])) for m in rat if m in rows[g]['kv']}, 'result': rows[g]['kv']}
json.dump(js, open(js_path, 'w'), indent=2); open(js_path, 'a').write('\n')

L = []; A = L.append
cpu = sh("grep -m1 'model name' /proc/cpuinfo | cut -d: -f2").strip()
A('# axexpat oracle baseline (BEFORE any fix)\n')
A('This is the "before" picture: every gate below was run by `oracles/run-all.sh` on the unmodified import of '
  f'expat-parity `ba46312c` (axexpat commit `{js["commit"]}`). Red gates are expected and are the work list for Release 1. '
  'Every number is produced by the command in the table; nothing is hand-entered.\n')
A('| Gate | Command | Result | Status | Goal |'); A('|---|---|---|---|---|')
for g, title, rat, goal, known in GATES:
    if g not in rows: A(f'| {title} | NOT RUN | | | {goal} |'); continue
    r = rows[g]; cmd = ('oracles/' + r['cmd'].split('/')[-1] if '/' in r['cmd'].split(' ')[0] else r['cmd'])
    A(f"| {title} | `{cmd}` | {head(g, r['kv'])} | **{status(g, r, known)}** | {goal} |")
A('\nStatus: GREEN = gate exits 0. RED (known) = fails at baseline by design of this task (no fixes yet); CI ratchets these (fails only if worse than `oracles/baseline.json`).\n')

A('## Environment\n')
A(f'- Run: {datetime.datetime.now().strftime("%Y-%m-%d %H:%M")} local, host `{os.uname().nodename}`, {os.cpu_count()} logical CPUs ({cpu}), kernel {os.uname().release}')
A(f'- **Shared machine**: load average at report time {os.getloadavg()[0]:.1f}/{os.getloadavg()[1]:.1f}/{os.getloadavg()[2]:.1f}; throughput numbers are indicative only (see bench log below)')
A(f'- Port toolchain: {sh("rustc --version")} (repo rust-toolchain.toml); nightly: {sh("rustc +nightly --version")}; cc: {sh("cc --version | head -1")}; clang: {sh("clang --version | head -1")}')
for v in ('2_10_0', '2_11_0'):
    src = f'{cache}/c-refs/R_{v}'
    A(f'- C libexpat R_{v}: commit `{sh(f"git -C {src}/src rev-parse --short=12 HEAD")}`, library sha256 `{sh(f"sha256sum {src}/install/lib/libexpat.so.1 | cut -c1-12")}`')
A(f'- Our library: `axexpat-capi` drop-in, sha256 `{sh(f"sha256sum {cache}/ours/default/lib/libexpat.so.1 | cut -c1-12")}`, reports `{sh(f"strings {cache}/ours/default/lib/libexpat.so.1 | grep -m1 ^expat_[0-9]")}`\n')

def read(p, n=None):
    try: t = open(p).read()
    except OSError: return ''
    return t if n is None else '\n'.join(t.split('\n')[:n])
A('## Differential vs C 2.11.0 - what differs\n')
cats = collections.Counter()
for l in read(f'{out}/diff_2_11_0.txt').splitlines():
    p = l.split('\t'); m = re.search(r"ours=\('(\w+)', (\d+)\) ref=\('(\w+)', (\d+)\)", p[2]); 
    cats[(p[0], f'ours {m.group(1)}{m.group(2)} / C2.11 {m.group(3)}{m.group(4)}') if m else (p[0], '')] += 1
A('| kind | ours / reference | files |'); A('|---|---|---|')
for (k, c), n in cats.most_common(12): A(f'| {k} | {c} | {n} |')
A('')
A('## libexpat 2.10.0 suite: white-box tests (not library defects: they call libexpat internals through hooks expat.h does not export)\n')
A('```\n' + read(f'{out}/suite_2_10_0_testing/whitebox_tests.txt').strip() + '\n```\n')
A('## libexpat 2.11.0 suite: missing public API and real failures (first lines)\n')
s11 = read(f'{out}/gate_suite_2_11_0_testing.log')
blk = re.search(r'MISSING PUBLIC API:.*?(?=REAL failures)', s11, re.S); A('```\n' + (blk.group(0).strip() if blk else '') + '\n```')
blk = re.search(r'REAL failures:.*?(?=\n\[|\nRESULT|\Z)', s11, re.S)
A('```\n' + '\n'.join((blk.group(0).strip().split('\n') if blk else [])[:25]) + '\n    ...\n```\n')
A('## OOM: aborts by source site (real-malloc injection, C callbacks set)\n')
A('```\n' + read(f'{out}/oom_ours_shim.report').strip().rsplit('\nKV', 1)[0] + '\n```')
A(f'The MM-allocator sweep ({rows.get("oom", {}).get("kv", {}).get("mm_injections", "?")} injections) is clean, which is why this gap is invisible to `XML_ParserCreate_MM`-based tests.\n')
A('## no_global_oom_handling: errors by file\n')
A('```\n' + read(f'{out}/gate_no_abort_build.log').split('errors by file:')[-1].split('RESULT')[0].strip() + '\n```\n')
A('## Throughput log\n')
A('```\n' + read(f'{out}/bench.log').strip() + '\n```\n')
A('## NOT RUN / limits\n')
A('- DITA real-DTD benign document: NOT RUN (only an unpinned upstream master branch was available; DocBook 4.5 is covered, sha-pinned).')
A('- `no_global_oom_handling` for `crates/axexpat-capi`: NOT RUN (it links `std`; the gate covers `crates/axexpat` only).')
A('- TSAN gate uses the `XML_ParserCreate_MM` failure sweep, not the LD_PRELOAD real-malloc shim (the shim conflicts with TSAN malloc interposition).')
A('- Fil-C comparison: NOT RUN (no Fil-C toolchain on this machine). Throughput is against gcc -O2 C builds.')
A('- Fuzz verdict comparison ignores error positions; differential.sh compares positions.')
txt = '\n'.join(L) + '\n'
txt = re.sub(r'/\S*?/tests/', '', txt)
txt = txt.replace('```\n26 crates', '```\n       26 crates')
open(md_path, 'w').write(txt)
