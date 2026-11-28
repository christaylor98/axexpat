#!/usr/bin/env bash
# Builds C libexpat R_2_10_0 and R_2_11_0 (shared, -O2) into oracles/.cache/c-refs/.
# usage: fetch-c-refs.sh [2_10_0 2_11_0 ...]     (default: both)
# env:   LIBEXPAT_GIT=<local clone to fetch tags from instead of github>
set -euo pipefail
source "$(dirname "$0")/lib.sh"
refs=("$@"); [ ${#refs[@]} -gt 0 ] || refs=(2_10_0 2_11_0)
for v in "${refs[@]}"; do
  d=$(c_ref_dir "$v")
  if [ -f "$d/install/include/expat.h" ]; then log "R_$v already built: $d"; continue; fi
  mkdir -p "$d"
  if [ ! -d "$d/src/.git" ]; then
    log "cloning libexpat tag R_$v"
    git clone -q --depth 1 --branch "R_$v" "${LIBEXPAT_GIT:-https://github.com/libexpat/libexpat}" "$d/src"
  fi
  log "R_$v commit $(git -C "$d/src" rev-parse --short=12 HEAD)"
  log "configuring + building R_$v"
  cmake -S "$d/src/expat" -B "$d/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="-O2 -DNDEBUG" \
    -DEXPAT_SHARED_LIBS=ON -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_EXAMPLES=OFF \
    -DEXPAT_BUILD_DOCS=OFF -DCMAKE_INSTALL_PREFIX="$d/install" -DCMAKE_INSTALL_LIBDIR=lib > "$d/cmake.log" 2>&1 \
    || { tail -20 "$d/cmake.log"; die "cmake failed for R_$v"; }
  cmake --build "$d/build" -j "$(nproc)" > "$d/build.log" 2>&1 || { tail -20 "$d/build.log"; die "build failed for R_$v"; }
  cmake --install "$d/build" >> "$d/build.log" 2>&1
  ver=$(strings "$d/install/lib/libexpat.so" | grep -m1 '^expat_[0-9]') || true
  log "R_$v built: $ver  sha256 $(sha256sum "$d/install/lib/libexpat.so.1" 2>/dev/null | cut -c1-12 || true)"
done
