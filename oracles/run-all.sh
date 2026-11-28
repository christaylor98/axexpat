#!/usr/bin/env bash
# Runs every oracle, streaming live output, and writes oracles/BASELINE.md (+ baseline.json for the CI ratchet).
# usage: run-all.sh [--fuzz-secs N=300] [--no-write]      always exits 0 if it ran (red gates are data, not errors)
set -uo pipefail
source "$(dirname "$0")/lib.sh"
FUZZ=300; WRITE=1
while [ $# -gt 0 ]; do case $1 in --fuzz-secs) FUZZ=$2; shift 2;; --no-write) WRITE=0; shift;; *) die "bad arg $1";; esac; done
TSV=$ORACLE_OUT/results.tsv; : > "$TSV"
"$ORA/fetch-c-refs.sh" || die "fetch-c-refs failed"
need_ours default; need_ours testing
gate() {   # gate "<label>" cmd...   -> runs, records rc + RESULT kv
  local label=$1; shift; local t0=$SECONDS
  echo; log "=== GATE $label: $* ==="
  "$@" 2>&1 | tee "$ORACLE_OUT/gate_$label.log"; local rc=${PIPESTATUS[0]}
  local kv; kv=$(grep '^RESULT ' "$ORACLE_OUT/gate_$label.log" | tail -1 | cut -d' ' -f2-)
  printf '%s\t%s\t%s\t%s\t%s\n' "$label" "$rc" "$((SECONDS - t0))" "${*#$ORA/}" "$kv" >> "$TSV"
  log "=== GATE $label: exit $rc ($((SECONDS - t0))s) ==="
}
gate differential_2_10_0 "$ORA/differential.sh" --ref 2_10_0
gate differential_2_11_0 "$ORA/differential.sh" --ref 2_11_0
gate suite_2_10_0_testing "$ORA/suite.sh" --ref 2_10_0
gate suite_2_11_0_testing "$ORA/suite.sh" --ref 2_11_0
gate oom "$ORA/oom.sh"
gate attacks "$ORA/attacks.sh"
gate multi_2_10_0 "$ORA/multi.sh" --ref 2_10_0
gate no_abort_build "$ORA/no-abort-build.sh"
gate tsan "$ORA/tsan.sh" 8 2
gate fuzz "$ORA/fuzz.sh" "$FUZZ" 8
gate bench "$ORA/bench.sh" 5
echo; log "all gates done:"; column -t -s$'\t' -N gate,rc,secs,cmd "$TSV" | cut -c1-110
if [ "$WRITE" = 1 ]; then python3 "$ORA/tools/make_baseline.py" "$TSV" "$ORA/BASELINE.md" "$ORA/baseline.json" "$FUZZ" && log "wrote oracles/BASELINE.md and oracles/baseline.json"; fi
