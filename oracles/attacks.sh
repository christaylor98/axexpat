#!/usr/bin/env bash
# Entity-attack + benign-document suite (billion laughs, quadratic blowup, nested attrs, PE laughs, deep chains,
# external-subset handler cases, heavy-but-legitimate documents incl. real DocBook 4.5 DTD). Each row runs through ours,
# C 2.10.0 and C 2.11.0 (peak RSS + wall time measured); gate = ours must give C 2.10.0's exact verdict+hash on every row.
# usage: attacks.sh      exit 1 on any diff vs C 2.10.0, any attack not rejected, any benign doc C accepts that ours rejects
set -euo pipefail
source "$(dirname "$0")/lib.sh"
need_c_ref 2_10_0; need_c_ref 2_11_0; need_ours default
A=$ORACLE_CACHE/attack; [ -f "$A/in/bl_classic.xml" ] || python3 "$ORA/tools/attack_gen.py" "$A/in" > /dev/null
# real DocBook 4.5 DTD (sha-pinned); DITA is NOT RUN (only an unpinned master branch was available)
if [ ! -d "$A/in/db45" ]; then
  if curl -sSfL -m 90 --retry 2 -o "$A/db45.zip" https://www.oasis-open.org/docbook/xml/4.5/docbook-xml-4.5.zip \
     && echo "4e4e037a2b83c98c6c94818390d4bdd3f6e10f6ec62dd79188594e26190dc7b4  $A/db45.zip" | sha256sum -c - >&2; then
    python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$A/db45.zip" "$A/in/db45"
    cat > "$A/in/ext_docbook45.xml" <<'XML'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE book SYSTEM "db45/docbookx.dtd" [
<!ENTITY prodname "Widget &amp; Co">
<!ENTITY % local.para.char.mix "|trademark">
]>
<book id="b1" lang="en"><title>&prodname; Manual &copy; &mdash; &nbsp;</title>
 <chapter id="c1"><title>One</title><para>Text with <emphasis>emph</emphasis>, <literal>lit</literal> &amp; &lt;x&gt; &prodname; &hellip;</para></chapter>
</book>
XML
  else log "DocBook 4.5 DTD NOT FETCHED (network/sha) - row skipped"; fi
fi
# the external-DTD rows need the handler (mode 1) to find the .dtd next to the .xml
for f in "$ORA"/data/attack/pe_ext*.dtd; do cp -n "$f" "$A/in/" 2>/dev/null || true; done
for f in "$ORA"/data/attack/pe_ext*.xml; do cp -n "$f" "$A/in/" 2>/dev/null || true; done
cp -n "$ORA"/data/attack/ext_* "$A/in/"
d0=$(cc_driver "$ORA/src/atk.c" atk ours); d1=$(cc_driver "$ORA/src/atk.c" atk c2100); d2=$(cc_driver "$ORA/src/atk.c" atk c2110)
log "attacks: $(ls "$A/in"/*.xml | wc -l) documents x pe-modes x 3 libraries"
set +e; python3 "$ORA/tools/atk_run.py" "$A/in" "$d0" "$d1" "$d2" | tee "$ORACLE_OUT/attacks.log"; rc=${PIPESTATUS[0]}; set -e
result attacks "$(grep '^KV ' "$ORACLE_OUT/attacks.log" | cut -d' ' -f2-)"
exit "$rc"
