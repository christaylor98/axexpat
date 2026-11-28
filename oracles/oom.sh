#!/usr/bin/env bash
# OOM oracle: Nth-allocation-failure sweep over 10 valid W3C documents x 3 configs (whole / 7-byte chunks / namespaces).
#  shim: LD_PRELOAD real-malloc failure (libc malloc/calloc/realloc/posix_memalign) with C callbacks SET
#        (element, chardata, doctype, entity, attlist, default handlers) - catches Rust alloc-error aborts.
#  mm:   XML_ParserCreate_MM allocator failure (the C-visible allocator).
# Control: C libexpat R_2_10_0 must show 0 aborts. Aborts are attributed to source sites via addr2line.
# usage: oom.sh [--only ours]      exit 1 if ours has any abort/leak/badfree/hang
set -euo pipefail
source "$(dirname "$0")/lib.sh"
ONLY=; [ "${1:-}" = "--only" ] && ONLY=${2:-}
need_c_ref 2_10_0; need_ours default; xc=$(need_xmlconf)
cc -O2 -w -shared -fPIC -o "$ORACLE_CACHE/bin/oom_shim.so" "$ORA/src/oom_shim.c" -ldl 2>/dev/null || { mkdir -p "$ORACLE_CACHE/bin"; cc -O2 -w -shared -fPIC -o "$ORACLE_CACHE/bin/oom_shim.so" "$ORA/src/oom_shim.c" -ldl; }
SHIM=$ORACLE_CACHE/bin/oom_shim.so
FILES=(xmltest/valid/sa/097.xml ibm/valid/P56/ibm56v04.xml ibm/valid/P18/ibm18v01.xml ibm/valid/P86/ibm86v01.xml
       ibm/valid/P60/ibm60v03.xml ibm/xml-1.1/valid/P02/ibm02v03.xml xmltest/valid/ext-sa/012.xml
       ibm/valid/P02/ibm02v01.xml ibm/valid/P62/ibm62v01.xml ibm/valid/P29/ibm29v02.xml)
fail=0
run_sweep() {  # id mode
  local id=$1 mode=$2 bin sw="$ORACLE_OUT/oom_${1}_${2}.txt"
  bin=$(cc_driver "$ORA/src/oom.c" oom "$id")
  log "oom sweep: lib=$id mode=$mode (${#FILES[@]} files x 3 configs, $JOBS parallel)"
  : > "$sw"
  for cfg in "0 0" "0 1" "1 0"; do for f in "${FILES[@]}"; do printf '%s|%s\n' "$cfg" "$xc/$f"; done; done |
    xargs -P "$JOBS" -I{} bash -c '
      IFS="|" read -r cfg f <<< "{}"
      if [ "'"$mode"'" = shim ]; then export OOM_SHIM=1 LD_PRELOAD='"$SHIM"'; fi
      out=$('"$bin"' "$f" $cfg 2>/dev/null | grep -E "^SUMMARY|^CRASHSITE") || true
      printf "%s\n" "$out" >> '"$sw"'
      echo "  done $(basename "$f") cfg=[$cfg]: $(echo "$out" | grep -o "crash=[0-9]*" | head -1)" >&2'
  python3 "$ORA/tools/oom_report.py" "$id/$mode" "$sw" | tee "$ORACLE_OUT/oom_${id}_${mode}.report"
}
declare -A AB
for id in ours c2100; do
  [ -n "$ONLY" ] && [ "$ONLY" != "$id" ] && continue
  for mode in shim mm; do
    run_sweep "$id" "$mode"
    kv=$(grep '^KV ' "$ORACLE_OUT/oom_${id}_${mode}.report" | cut -d' ' -f2-)
    AB["${id}_${mode}"]=$kv
  done
done
get() { echo "${AB[$1]}" | tr ' ' '\n' | grep "^$2=" | cut -d= -f2; }
for m in shim mm; do
  a=$(get "ours_$m" aborts); l=$(get "ours_$m" leak); b=$(get "ours_$m" badfree); h=$(get "ours_$m" hang)
  [ $((a + l + b + h)) -eq 0 ] || fail=1
done
result oom "shim_injections=$(get ours_shim injections) shim_aborts=$(get ours_shim aborts) shim_abort_sites=$(get ours_shim sites) mm_injections=$(get ours_mm injections) mm_aborts=$(get ours_mm aborts) mm_leaks=$(( $(get ours_mm leak) + $(get ours_shim leak) )) control_c2100_aborts=$(( $(get c2100_shim aborts 2>/dev/null || echo 0) + $(get c2100_mm aborts 2>/dev/null || echo 0) ))"
exit $fail
