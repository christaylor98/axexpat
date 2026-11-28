#!/usr/bin/env bash
# Time-boxed differential fuzz: mutate W3C + libexpat test XML (bit flips, markup fragments, CR/LF/BOM, truncation...),
# run each case in a forked child per library, in whole-buffer AND chunked feed modes, with namespace / default-handler /
# param-entity option bits. Libraries: ours, C 2.10.0, C 2.11.0 (2.11.0 only classifies upstream drift).
# usage: fuzz.sh [SECONDS=300] [SHARDS=8]      exit 1 on any crash/timeout of ours or any diff vs C 2.10.0 (non-drift)
set -euo pipefail
source "$(dirname "$0")/lib.sh"
SECS=${1:-300}; SHARDS=${2:-8}; SEED=${FUZZ_SEED:-20261124}
need_c_ref 2_10_0; need_c_ref 2_11_0; need_ours default
xc=$(need_xmlconf); seeds=$ORACLE_CACHE/fuzz-seeds
if [ ! -d "$seeds" ]; then mkdir -p "$seeds"; cp -r "$xc" "$seeds/xmlconf"; cp -r "$(c_ref_dir 2_10_0)/src/testdata" "$seeds/testdata"; fi
mkdir -p "$ORACLE_CACHE/bin"; bin=$ORACLE_CACHE/bin/fz; cc -O2 -w -o "$bin" "$ORA/src/fz.c" -ldl
W=$ORACLE_OUT/fuzz; rm -rf "$W"; mkdir -p "$W"
libs=("$(lib_so ours)" "$(lib_so c2100)" "$(lib_so c2110)")
log "fuzz: ${SECS}s x $SHARDS shards, seed base $SEED, libs: ours, C 2.10.0, C 2.11.0"
pids=()
for s in $(seq 1 "$SHARDS"); do
  "$bin" "$seeds" $((SEED + s)) "$SECS" "$W/s$s" 000 "${libs[@]}" 2> "$W/s$s.stderr" & pids+=($!)
done
start=$(date +%s)
while kill -0 "${pids[0]}" 2>/dev/null; do
  sleep 30
  n=$(cat "$W"/s*.log 2>/dev/null | wc -l)
  echo "  [$(date +%H:%M:%S)] t=$(( $(date +%s) - start ))s cases so far (flushed): $n" >&2
done
wait "${pids[@]}" || true
set +e; python3 "$ORA/tools/fz_analyze.py" "$W/s" | tee "$W/analysis.txt"; rc=${PIPESTATUS[0]}; set -e
result fuzz "secs=$SECS shards=$SHARDS $(grep '^KV ' "$W/analysis.txt" | cut -d' ' -f2-)"
exit "$rc"
