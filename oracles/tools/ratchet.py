#!/usr/bin/env python3
"""CI ratchet. usage: ratchet.py baseline.json < output-containing-RESULT-lines
A gate's metrics are 'lower is better' counts; the build fails only if a metric is WORSE than baseline.json says.
A gate with no baseline entry must be all-zero. Prints a verdict line per metric."""
import json, sys
base = json.load(open(sys.argv[1]))['gates']; bad = 0; seen = 0
for line in sys.stdin:
    if not line.startswith('RESULT '): continue
    parts = line.split(); gate = parts[1]; kv = dict(p.split('=', 1) for p in parts[2:] if '=' in p)
    seen += 1; b = base.get(gate, {}).get('ratchet', {})
    if gate not in base: print(f'ratchet: {gate}: no baseline entry'); bad += 1; continue
    for m, bv in b.items():
        if m not in kv: print(f'ratchet: {gate}.{m}: MISSING from result'); bad += 1; continue
        v = int(float(kv[m])); tag = 'OK' if v == bv else ('IMPROVED (re-baseline!)' if v < bv else 'WORSE')
        print(f'ratchet: {gate}.{m}: baseline={bv} now={v} -> {tag}')
        if v > bv: bad += 1
if not seen: print('ratchet: no RESULT line found - gate did not run'); bad += 1
sys.exit(1 if bad else 0)
