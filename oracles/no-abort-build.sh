#!/usr/bin/env bash
# Static OOM oracle: build crates/axexpat (no_std + alloc) on NIGHTLY against an `alloc` compiled with
# --cfg no_global_oom_handling (infallible Vec::push / Box::new / Arc::new / Clone-of-owning-types do not exist).
# Every compile error is a place that can abort the process on allocation failure. Goal: 0 errors.
# crates/axexpat-capi (links std) is NOT covered by this gate.
# usage: no-abort-build.sh     prints error count + per-file table; exit 1 if errors > 0
set -euo pipefail
source "$(dirname "$0")/lib.sh"
rustup toolchain list | grep -q '^nightly' || die "nightly toolchain not installed (rustup toolchain install nightly --component rust-src)"
log "nightly: $(rustc +nightly --version)"
cd "$ROOT"
set +e
CARGO_TERM_COLOR=never RUSTFLAGS="--cfg no_global_oom_handling" cargo +nightly build -p axexpat --no-default-features --ignore-rust-version \
  -Zbuild-std=core,alloc --target x86_64-unknown-linux-gnu --target-dir "$ORACLE_CACHE/nooom-target" \
  --message-format short 2>&1 | tee "$ORACLE_OUT/nooom.log" | grep -vE '^\s*(Downloaded|Downloading|Compiling)' >&2
set -e
n=$(grep -cE '^crates/.*: error' "$ORACLE_OUT/nooom.log" || true)
echo "errors by file:"; grep -E '^crates/.*: error' "$ORACLE_OUT/nooom.log" | sed -E 's/^([^:]+):.*/\1/' | sort | uniq -c | sort -rn | sed 's/^/  /'
echo "errors by kind:"; grep -E '^crates/.*: error' "$ORACLE_OUT/nooom.log" | grep -oE 'error\[E[0-9]+\]: [^`]*' | sed -E 's/[`'"'"'].*//' | sort | uniq -c | sort -rn | sed 's/^/  /'
result no_abort_build "errors=$n"
[ "$n" -eq 0 ]
