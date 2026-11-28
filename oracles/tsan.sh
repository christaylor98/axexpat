#!/usr/bin/env bash
# ThreadSanitizer oracle: N parsers on N threads. axexpat-capi is built on nightly with -Zsanitizer=thread -Zbuild-std
# (std instrumented too); a C driver runs, per thread, the differential (result must equal the single-threaded reference)
# and an XML_ParserCreate_MM Nth-allocation-failure sweep (NO_MEMORY or OK only, no leak). Any TSAN report = failure.
# (The LD_PRELOAD real-malloc shim of oom.sh is not used here: it conflicts with TSAN's malloc interposition.)
# usage: tsan.sh [THREADS=8] [ROUNDS=2]
set -euo pipefail
source "$(dirname "$0")/lib.sh"
N=${1:-8}; ROUNDS=${2:-2}
need_c_ref 2_10_0; corpus=$(corpus_list)
rustup toolchain list | grep -q '^nightly' || die "nightly toolchain not installed"
T=$ORACLE_CACHE/tsan; mkdir -p "$T/lib"
log "building axexpat-capi with -Zsanitizer=thread (nightly, build-std)"
( cd "$ROOT" && RUSTFLAGS="-Zsanitizer=thread -C link-arg=-Wl,-soname,libexpat.so.1" CARGO_PROFILE_RELEASE_DEBUG=line-tables-only \
  cargo +nightly build -q --release -p axexpat-capi --ignore-rust-version -Zbuild-std=std,panic_abort \
  --target x86_64-unknown-linux-gnu --target-dir "$ORACLE_CACHE/tsan-target" ) >&2
cp "$ORACLE_CACHE/tsan-target/x86_64-unknown-linux-gnu/release/libexpat_capi.so" "$T/lib/libexpat.so.1"
need_ours default
# the Rust cdylib takes its TSAN runtime from the host executable, so the driver must be TSAN-built too
TCC=$(command -v clang || command -v gcc)
for v in "" "-DRACE_CONTROL"; do
  $TCC -fsanitize=thread -O1 -g -w $v -I"$(inc_dir ours)" "$ORA/src/tsan_drv.c" -o "$T/tsan_drv${v:+_control}" -L"$T/lib" -lexpat -Wl,-rpath,"$T/lib" -lpthread
done
TSAN_OPTIONS="halt_on_error=0 exitcode=66" "$T/tsan_drv_control" 2 1 "$corpus" 20 > /dev/null 2> "$ORACLE_OUT/tsan-control.err" || true
ctl=$(grep -c 'WARNING: ThreadSanitizer: data race' "$ORACLE_OUT/tsan-control.err" || true)
[ "$ctl" -gt 0 ] && log "TSAN control: deliberate race detected ($ctl report(s)) - detector is live" || die "TSAN control FAILED: deliberate race not detected, results would be meaningless"
log "running tsan_drv: $N threads x $ROUNDS rounds"
set +e
TSAN_OPTIONS="halt_on_error=0 exitcode=66 second_deadlock_stack=1" "$T/tsan_drv" "$N" "$ROUNDS" "$corpus" 300 > "$ORACLE_OUT/tsan.out" 2> "$ORACLE_OUT/tsan.err"
rc=$?; set -e
cat "$ORACLE_OUT/tsan.out"
races=$(grep -c 'WARNING: ThreadSanitizer' "$ORACLE_OUT/tsan.err" || true)
mism=$(grep -c '^MISMATCH\|^OOM-' "$ORACLE_OUT/tsan.err" || true)
[ "$races" -eq 0 ] || { log "TSAN reports (first):"; grep -A12 -m1 'WARNING: ThreadSanitizer' "$ORACLE_OUT/tsan.err" >&2; }
result tsan "threads=$N rounds=$ROUNDS tsan_reports=$races driver_mismatches=$mism driver_exit=$rc $(sed -n 's/^tsan_drv: threads=[0-9]* //p' "$ORACLE_OUT/tsan.out")"
[ "$races" -eq 0 ] && [ "$rc" -eq 0 ]
