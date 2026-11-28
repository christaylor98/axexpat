#!/usr/bin/env bash
# Throughput benchmark: ours vs C 2.10.0 vs C 2.11.0 (gcc -O2 -DNDEBUG, same harness, same inputs).
# Workloads: (1) generated ~55MB document fed in 64KB chunks, (2) the 3079-file corpus (files <=2MB) x3 passes.
# 5 interleaved runs per cell, pinned to one CPU; prints median/min/max MB/s AND the machine load average (shared box!).
# usage: bench.sh [RUNS=5]       never fails on speed (R2 will gate it); exit 0 unless it cannot run
set -euo pipefail
source "$(dirname "$0")/lib.sh"
RUNS=${1:-5}; CPU=${BENCH_CPU:-$(( $(nproc) - 1 ))}
need_c_ref 2_10_0; need_c_ref 2_11_0; need_ours default
big=$ORACLE_CACHE/bench-big.xml
if [ ! -f "$big" ]; then log "generating ~55MB benchmark document"; python3 - "$big" <<'PY'
import sys
row = '<item id="%d" kind="k%d" flag="on"><name>Item number %d</name><desc>Lorem ipsum dolor sit amet, consectetur adipiscing elit &amp; sed do &lt;eiusmod&gt;</desc><!-- c --><v>%d</v></item>\n'
with open(sys.argv[1], 'w') as f:
    f.write('<?xml version="1.0"?>\n<root>\n'); n = 0
    while f.tell() < 55_000_000: f.write(row % (n, n % 9, n, n * 7)); n += 1
    f.write('</root>\n')
PY
fi
list=$ORACLE_CACHE/bench-corpus.txt
[ -s "$list" ] || awk '1' "$(corpus_list)" > "$list"
libs=""
for id in ours c2100 c2110; do libs="$libs $id=$(cc_driver "$ORA/src/bench.c" bench "$id")"; done
log "benchmark: $RUNS interleaved runs per cell, cpu $CPU"
BENCH_LIBS="${libs# }" python3 "$ORA/tools/bench_run.py" "$CPU" "$RUNS" "generated 55MB=big,$big" "corpus x3=list,$list,3" | tee "$ORACLE_OUT/bench.log"
kv=$(grep '^  KVB' "$ORACLE_OUT/bench.log" | awk '{printf "%s_%s_MBps=%s ", $2, $3, substr($4,8)}')
result bench "${kv}load1=$(cut -d' ' -f1 /proc/loadavg)"
