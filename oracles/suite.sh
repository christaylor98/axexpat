#!/usr/bin/env bash
# libexpat's own test suite (tests/runtests, -DXML_TESTING) linked against OUR capi library.
# Internal hooks that expat.h does not export (hash table, scanners, allocator wrappers...) are auto-stubbed from the
# linker's undefined-symbol list; a stub fails only the test that calls it, tagged "at STUB:<n>". Missing PUBLIC
# XML_* functions get a stub too but are counted as REAL failures (missing API), not white-box.
# usage: suite.sh [--ref 2_10_0|2_11_0] [--build testing|default]     exit 1 on any non-white-box failure
set -euo pipefail
source "$(dirname "$0")/lib.sh"
REF=2_10_0; BUILD=testing
while [ $# -gt 0 ]; do case $1 in --ref) REF=$2; shift 2;; --build) BUILD=$2; shift 2;; *) die "bad arg $1";; esac; done
need_c_ref "$REF"; need_ours "$BUILD"
d=$(c_ref_dir "$REF"); T=$d/src/expat/tests; LIB=$d/src/expat/lib
W=$ORACLE_OUT/suite_${REF}_$BUILD; rm -rf "$W"; mkdir -p "$W/obj"
OLIB=$ORACLE_CACHE/ours/$BUILD/lib
INC=(-I"$d/install/include" -I"$LIB" -I"$T" -I"$d/build")   # the ref's headers: API as of that libexpat version
log "compiling libexpat R_$REF tests against ours ($BUILD build)"
for f in "$T"/*.c; do cc -c -O1 -w -DXML_TESTING "${INC[@]}" "$f" -o "$W/obj/$(basename "${f%.c}").o" & done; wait
cc -c -O1 -w "${INC[@]}" "$LIB/xcs.c" -o "$W/obj/xcs.o"      # plain C string helpers, not parser hooks
link() { cc "$W"/obj/*.o "$@" -L"$OLIB" -lexpat -Wl,-rpath,"$OLIB" -lm -o "$W/runtests" 2>"$W/link.err"; }
: > "$W/stubs.c"
if ! link; then
  grep -o "undefined reference to \`[A-Za-z0-9_]*'" "$W/link.err" | sed "s/.*\`//; s/'//" | sort -u > "$W/undef.txt"
  log "$(wc -l < "$W/undef.txt") unresolved symbols -> generating stubs"
  { echo '#include <stddef.h>'; echo 'extern void _fail(const char *file, int line, const char *msg);'
    while read -r s; do
      case $s in
        g_*) echo "unsigned char $s[64]; /* DATA-HOOK $s */" ;;
        XML_*) echo "void *$s() { _fail(\"STUB\", __LINE__, \"AXEXPAT-MISSING-API: $s\"); return 0; } /* API $s */" ;;
        *) echo "void *$s() { _fail(\"STUB\", __LINE__, \"AXEXPAT-WHITEBOX: $s\"); return 0; } /* HOOK $s */" ;;
      esac
    done < "$W/undef.txt"; } > "$W/stubs.c"
  cc -c -O1 -w "$W/stubs.c" -o "$W/obj/zz_stubs.o"
  link || { cat "$W/link.err" >&2; die "link failed after stubbing"; }
fi
ldd "$W/runtests" | grep -q "$OLIB/libexpat.so.1" || die "runtests is not using our library"
log "running runtests -v (every test x chunk sizes x reparse-deferral settings)"
set +e; "$W/runtests" -v > "$W/runtests.txt" 2> "$W/runtests.err"; set -e
tail -n 1 "$W/runtests.txt"
summary=$(tail -n 1 "$W/runtests.txt"); total=$(sed -n 's/.*Checks: \([0-9]*\).*/\1/p' <<<"$summary"); failed=$(sed -n 's/.*Failed: \([0-9]*\).*/\1/p' <<<"$summary")
[ -n "$total" ] || die "runtests did not finish (see $W/runtests.err)"
python3 - "$W" <<'PY'
import re, sys, collections
W = sys.argv[1]
stubs = {}                                    # stubs.c line -> (kind, name)
for i, l in enumerate(open(f'{W}/stubs.c'), 1):
    m = re.search(r'/\* (HOOK|API|DATA-HOOK) (\w+) \*/', l)
    if m: stubs[i] = (m.group(1), m.group(2))
cnt = collections.Counter(); tests = collections.defaultdict(set)
for l in open(f'{W}/runtests.txt'):
    m = re.match(r'FAIL \[[^\]]*\]: (\S+)(.*)', l)
    if not m: continue
    name, rest = m.groups(); s = re.search(r'at STUB:(\d+)', rest)
    if s and int(s.group(1)) in stubs:
        kind, hook = stubs[int(s.group(1))]
        cls = 'missing_api' if kind == 'API' else 'whitebox'
        tests[cls].add((name, hook))
    else: cls = 'real'; tests[cls].add((name, rest.strip()))
    cnt[cls] += 1
for cls, title in (('whitebox', 'white-box (stubbed internal hook, not a library defect)'), ('missing_api', 'MISSING PUBLIC API'), ('real', 'REAL failures')):
    print(f'{title}: {cnt[cls]} failing runs, {len({n for n,_ in tests[cls]})} distinct tests')
    for n, h in sorted(tests[cls]): print(f'    {n}  [{h}]')
open(f'{W}/classes.kv', 'w').write(' '.join(f'{c}_runs={cnt[c]} {c}_tests={len({n for n,_ in tests[c]})}' for c in ('whitebox','missing_api','real')) + '\n')
open(f'{W}/whitebox_tests.txt', 'w').write('\n'.join(sorted({n for n,_ in tests['whitebox']})) + '\n')
PY
kv=$(cat "$W/classes.kv")
if [ "$REF" = 2_10_0 ] && [ -f "$ROOT/crates/axexpat-capi/tests/runtests-white-box.txt" ]; then
  grep -v '^#' "$ROOT/crates/axexpat-capi/tests/runtests-white-box.txt" | sed 's/ .*//' | grep . | sort -u > "$W/upstream_whitebox.txt"
  if diff -q "$W/upstream_whitebox.txt" "$W/whitebox_tests.txt" >/dev/null; then log "white-box list == expat-parity's runtests-white-box.txt"; else log "white-box list DIFFERS from expat-parity's list"; fi
fi
passed=$(( total - failed ))
real=$(sed -n 's/.*real_runs=\([0-9]*\).*/\1/p; s/.*missing_api_runs=\([0-9]*\).*/\1/p' "$W/classes.kv" | paste -sd+ | bc)
result "suite_${REF}_$BUILD" "checks=$total failed=$failed passed=$passed $kv"
[ "$real" -eq 0 ]
