#!/usr/bin/env bash
# CI wrapper: run one oracle script, then apply the ratchet to its RESULT line.
# The script's own exit code is ignored (a red gate is allowed to be red); the job fails only if a metric is worse
# than oracles/baseline.json, or the gate did not produce a RESULT line.   usage: ci-gate.sh <script.sh> [args...]
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
s=$1; shift
out=$("$here/$s" "$@" | tee /dev/stderr); rc=$?
echo "--- $s exited $rc (ignored; ratchet decides) ---"
echo "$out" | python3 "$here/tools/ratchet.py" "$here/baseline.json" | tee /tmp/ratchet.$$; r=${PIPESTATUS[1]}
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then { echo "### $s $*"; echo '```'; echo "$out" | grep '^RESULT'; cat /tmp/ratchet.$$; echo '```'; } >> "$GITHUB_STEP_SUMMARY"; fi
exit "$r"
