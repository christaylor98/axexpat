# shellcheck shell=bash
# Shared helpers for the oracle scripts. Source it; do not run it.
# Everything heavy lives in $ORACLE_CACHE (default oracles/.cache, not committed).
ORA=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT=$(cd "$ORA/.." && pwd)
ORACLE_CACHE=${ORACLE_CACHE:-$ORA/.cache}
ORACLE_OUT=${ORACLE_OUT:-$ORA/.out}
export PATH="$HOME/.cargo/bin:$PATH"
mkdir -p "$ORACLE_CACHE" "$ORACLE_OUT"
JOBS=${JOBS:-$(( $(nproc) / 2 > 0 ? $(nproc) / 2 : 1 ))}

log()  { printf '[%s] %s\n' "$(date +%H:%M:%S)" "$*" >&2; }
die()  { log "ERROR: $*"; exit 2; }
# result GATE KEY=VAL ...  -> one machine-readable line, collected by run-all.sh and CI
result() { local g=$1; shift; printf 'RESULT %s %s\n' "$g" "$*"; }

# lib ids: ours (axexpat-capi drop-in), c2100 (C R_2_10_0), c2110 (C R_2_11_0)
c_ref_dir()  { echo "$ORACLE_CACHE/c-refs/R_$1"; }
lib_dir() {
  case $1 in
    ours)    echo "$ORACLE_CACHE/ours/${OURS_VARIANT:-default}/lib" ;;
    c2100)   echo "$(c_ref_dir 2_10_0)/install/lib" ;;
    c2110)   echo "$(c_ref_dir 2_11_0)/install/lib" ;;
    *) die "unknown lib id $1" ;;
  esac
}
inc_dir() {
  case $1 in
    ours)    echo "$ORACLE_CACHE/ours/${OURS_VARIANT:-default}/include" ;;
    c2100)   echo "$(c_ref_dir 2_10_0)/install/include" ;;
    c2110)   echo "$(c_ref_dir 2_11_0)/install/include" ;;
  esac
}
lib_so() { local d; d=$(lib_dir "$1"); ls "$d"/libexpat.so.1 2>/dev/null || ls "$d"/libexpat.so 2>/dev/null; }

need_c_ref() {   # need_c_ref 2_10_0
  [ -f "$(c_ref_dir "$1")/install/include/expat.h" ] || "$ORA/fetch-c-refs.sh" "$1" >&2
}

# build_ours default|testing  (debug line tables on, so OOM sites can be symbolised)
build_ours() {
  local variant=${1:-default} feats=()
  [ "$variant" = testing ] && feats=(--features testing)
  log "building axexpat-capi drop-in ($variant)"
  CARGO_PROFILE_RELEASE_DEBUG=line-tables-only OUT_DROPIN="$ORACLE_CACHE/ours/$variant" \
    TARGET_DIR="$ORACLE_CACHE/ours-target-$variant" "$ROOT/scripts/build-dropin.sh" "${feats[@]}" >&2
}
need_ours() { local v=${1:-default}; [ -f "$ORACLE_CACHE/ours/$v/lib/libexpat.so.1" ] || build_ours "$v"; }

# need_xmlconf -> echoes dir (W3C xmlts20130923, sha-pinned, same pin as scripts/w3c-check.sh)
need_xmlconf() {
  local d=$ORACLE_CACHE/xmlconf-src
  if [ ! -d "$d/xmlconf" ]; then
    mkdir -p "$d"
    log "fetching W3C XML conformance suite"
    curl -sSfL --retry 3 -o "$d/xmlts.tgz" https://www.w3.org/XML/Test/xmlts20130923.tar.gz >&2
    echo "9b61db9f5dbffa545f4b8d78422167083a8568c59bd1129f94138f936cf6fc1f  $d/xmlts.tgz" | sha256sum -c - >&2
    tar -xzf "$d/xmlts.tgz" -C "$d"
  fi
  echo "$d/xmlconf"
}

# corpus_list -> echoes path of the file list: all xmlconf *.xml + libexpat test XML (2.10.0 checkout)
corpus_list() {
  local f=$ORACLE_CACHE/corpus.txt
  if [ ! -s "$f" ]; then
    need_c_ref 2_10_0
    local xc ref; xc=$(need_xmlconf); ref=$(c_ref_dir 2_10_0)/src
    { find "$xc" -name '*.xml' -type f | sort
      find "$ref/testdata" "$ref/expat/doc" -name '*.xml' -type f 2>/dev/null | sort; } > "$f"
  fi
  echo "$f"
}

# cc_driver SRC.c OUTNAME LIBID [extra cc args]  -> $ORACLE_CACHE/bin/OUTNAME_LIBID
cc_driver() {
  local src=$1 name=$2 id=$3; shift 3
  mkdir -p "$ORACLE_CACHE/bin"
  local out=$ORACLE_CACHE/bin/${name}_$id ld; ld=$(lib_dir "$id")
  if [ ! -x "$out" ] || [ "$src" -nt "$out" ] || [ "$(lib_so "$id")" -nt "$out" ]; then
    cc -O2 -g -w -I"$(inc_dir "$id")" "$src" -o "$out" -L"$ld" -lexpat -Wl,-rpath,"$ld" -ldl "$@"
  fi
  echo "$out"
}
