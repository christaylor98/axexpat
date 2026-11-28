#!/usr/bin/env bash
# Multi-parse oracle: parse every document of the corpus in ONE process, a new parser per file (alternately plain and
# namespace parsers, fed in three pieces, freed after), printing every event with its position, with our capi and with
# C libexpat; the outputs must be identical. Catches state that survives from one parser to the next in a process
# (caches, pools, scratch buffers), which the per-file differential and the forking fuzzer cannot see.
# usage: multi.sh [--ref 2_10_0|2_11_0]   (default 2_10_0)     exit 1 on any differing line
set -euo pipefail
source "$(dirname "$0")/lib.sh"
REF=2_10_0; [ "${1:-}" = "--ref" ] && REF=${2:?}
id=c${REF//_/}
need_c_ref "$REF"; need_ours default
corpus=$(corpus_list)
da=$(cc_driver "$ORA/src/multidrv.c" multidrv ours); db=$(cc_driver "$ORA/src/multidrv.c" multidrv "$id")
log "multi-parse: ours vs C R_$REF, $(wc -l < "$corpus") files in one process each"
"$da" "$corpus" > "$ORACLE_OUT/multi_ours.txt"
"$db" "$corpus" > "$ORACLE_OUT/multi_$id.txt"
n=$(diff "$ORACLE_OUT/multi_$id.txt" "$ORACLE_OUT/multi_ours.txt" | grep -c '^[<>]' || true)
[ "$n" -eq 0 ] || { log "first differences:"; diff "$ORACLE_OUT/multi_$id.txt" "$ORACLE_OUT/multi_ours.txt" | head -8 >&2; }
result "multi_$REF" "lines=$(wc -l < "$ORACLE_OUT/multi_$id.txt") diff_lines=$n"
[ "$n" -eq 0 ]
