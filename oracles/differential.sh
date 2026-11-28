#!/usr/bin/env bash
# Differential oracle: parse every document of the corpus (W3C xmlconf + libexpat testdata/doc XML) with our capi and
# with C libexpat, compare the full event stream INCLUDING positions and the final verdict+error code.
# usage: differential.sh [--ref 2_10_0|2_11_0]   (default 2_10_0)     exit 1 on any diff
set -euo pipefail
source "$(dirname "$0")/lib.sh"
REF=2_10_0; [ "${1:-}" = "--ref" ] && REF=${2:?}
id=c${REF//_/}; id=${id/c2100/c2100}
need_c_ref "$REF"; need_c_ref 2_10_0; need_ours default
corpus=$(corpus_list)
da=$(cc_driver "$ORA/src/drv.c" diffdrv ours); db=$(cc_driver "$ORA/src/drv.c" diffdrv "$id")
log "differential: ours vs C R_$REF on $(wc -l < "$corpus") files ($(lib_so ours) vs $(lib_so "$id"))"
set +e
python3 "$ORA/tools/diff_run.py" "$corpus" "$da" "$db" "$ORACLE_OUT/diff_$REF.txt" "$JOBS" | tee "$ORACLE_OUT/diff_$REF.log"
rc=${PIPESTATUS[0]}
set -e
kv=$(grep '^KV ' "$ORACLE_OUT/diff_$REF.log" | cut -d' ' -f2-)
[ "$rc" -eq 0 ] || { log "first diffs:"; head -5 "$ORACLE_OUT/diff_$REF.txt" >&2; }
result "differential_$REF" "$kv"
exit "$rc"
