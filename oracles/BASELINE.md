# axexpat oracle baseline (BEFORE any fix)

This is the "before" picture: every gate below was run by `oracles/run-all.sh` on the unmodified import of expat-parity `ba46312c` (axexpat commit `251c1d6bec06`). Red gates are expected and are the work list for Release 1. Every number is produced by the command in the table; nothing is hand-entered.

| Gate | Command | Result | Status | Goal |
|---|---|---|---|---|
| Differential vs C 2.10.0 | `differential.sh --ref 2_10_0` | 3087 files: 0 verdict diffs, 0 output/position diffs, 0 exit-code diffs | **GREEN** | 0 diffs |
| Differential vs C 2.11.0 (R1 parity target) | `differential.sh --ref 2_11_0` | 3087 files: 663 verdict diffs, 3 output/position diffs, 0 exit-code diffs | **RED (known)** | 0 diffs |
| libexpat 2.10.0 runtests (testing build) | `suite.sh --ref 2_10_0` | 5328 checks, 5230 pass, 98 fail = 98 white-box (12 tests) + 0 missing-API (0 fns) + 0 real (0 tests) | **GREEN** | 0 real failures; white-box list may not grow |
| libexpat 2.11.0 runtests (testing build) | `suite.sh --ref 2_11_0` | 5556 checks, 4394 pass, 1162 fail = 99 white-box (13 tests) + 75 missing-API (9 fns) + 988 real (91 tests) | **RED (known)** | 0 real/missing-API failures |
| OOM: real-malloc + MM Nth-failure sweep | `oom.sh` | real-malloc: 2704 injections -> **1538 aborts** at 15 sites; MM allocator: 538 injections -> 0 aborts, 0 leaks; C 2.10.0 control: 0 aborts | **RED (known)** | 0 aborts |
| Entity attacks + benign + external-entity docs | `attacks.sh` | 40 rows (19 attack, 16 benign, 5 external): 0 diffs vs C 2.10.0, 0 attacks accepted, 0 benign rejected; max RSS 116.8 MB | **GREEN** | identical to C 2.10.0 |
| no_global_oom_handling build of crates/expat | `no-abort-build.sh` | **101 compile errors** | **RED (known)** | 0 compile errors |
| ThreadSanitizer: N parsers on N threads | `tsan.sh 8 2` | 8 threads x 2 rounds: 1200 parses, 1326 OOM runs, 0 TSAN reports, 0 mismatches | **GREEN** | 0 reports |
| Differential fuzz (300s, 8 shards) | `fuzz.sh 300 8` | 920105 cases: 0 crashes, 0 timeouts, 0 diffs vs C 2.10.0 (info: 96936 diffs vs C 2.11.0) | **GREEN** | 0 crash / 0 diff |
| Throughput (informational until R2) | `bench.sh 5` | generated ours=100.9, generated c2100=172.4, generated c2110=183.9, corpus ours=116.8, corpus c2100=226.0, corpus c2110=193.6 MB/s (median of 5; load1=41.65) | **INFO** | R2 target |

Status: GREEN = gate exits 0. RED (known) = fails at baseline by design of this task (no fixes yet); CI ratchets these (fails only if worse than `oracles/baseline.json`).

## Environment

- Run: 2026-11-24 11:54 local, a 32-thread Ryzen 9 5950X host, kernel 6.12.111+deb13-amd64
- **Shared machine**: load average at report time 41.1/40.7/38.0; throughput numbers are indicative only (see bench log below)
- Port toolchain:  (repo rust-toolchain.toml); nightly: ; cc: cc (Debian 14.2.0-19) 14.2.0; clang: Debian clang version 19.1.7 (3+b1)
- C libexpat R_2_10_0: commit `a70841d9ffa6`, library sha256 `c20701f7d910`
- C libexpat R_2_11_0: commit `bbdb35e85b68`, library sha256 `61021874389c`
- Our library: `expat-capi` drop-in, sha256 `6a01e7d3d80a`, reports `expat_2.10.0`

## Differential vs C 2.11.0 - what differs

| kind | ours / reference | files |
|---|---|---|
| VERDICT | ours ERR4 / C2.11 OK0 | 647 |
| VERDICT | ours ERR4 / C2.11 ERR2 | 9 |
| VERDICT | ours ERR4 / C2.11 ERR9 | 7 |
| POSITION | ours ERR4 / C2.11 ERR4 | 3 |

## libexpat 2.10.0 suite: white-box tests (not library defects: they call libexpat internals through hooks expat.h does not export)

```
test_alloc_tracker_getbuffer_unlimited
test_alloc_tracker_maximum_amplification
test_alloc_tracker_pointer_alignment
test_alloc_tracker_size_recorded
test_alloc_tracker_threshold
test_hash_salt_ulong
test_hash_table
test_helper_unsigned_char_to_printable
test_is_cdata_comment_or_pi_start
test_is_predefined_entity_name
test_scan_entity_text
test_utf8_auto_align
```

## libexpat 2.11.0 suite: missing public API and real failures (first lines)

```
MISSING PUBLIC API: 75 failing runs, 9 distinct tests
    test_eventptr_after_initial_error_parse  [XML_Parse64]
    test_eventptr_fresh  [XML_Parse64]
    test_fifth_edition_name_characters  [XML_Parse64]
    test_get_buffer_1  [XML_GetBuffer64]
    test_get_buffer_3_overflow  [XML_GetBuffer64]
    test_misc_unknown_encoding_no_source_overread  [XML_GetBuffer64]
    test_misc_utf16_no_trailing_high_surrogate  [XML_Parse64]
    test_parse64  [XML_Parse64]
    test_parsebuffer64  [XML_GetBuffer64]
```
```
REAL failures: 988 failing runs, 91 distinct tests
    test_alloc_attribute_enum_value  [(during actual test at alloc_tests.c:91)]
    test_alloc_attribute_predefined_entity  [(during actual test at alloc_tests.c:91)]
    test_alloc_attribute_whitespace  [(during actual test at alloc_tests.c:91)]
    test_alloc_comment_in_epilog  [(during actual test at alloc_tests.c:91)]
    test_alloc_create_external_parser  [(during teardown at alloc_tests.c:91)]
    test_alloc_dtd_copy_default_atts  [(during teardown at alloc_tests.c:91)]
    test_alloc_dtd_default_handling  [(during actual test at alloc_tests.c:91)]
    test_alloc_explicit_encoding  [(during teardown at alloc_tests.c:91)]
    test_alloc_ext_entity_realloc_buffer  [(during actual test at alloc_tests.c:91)]
    test_alloc_ext_entity_set_encoding  [(during actual test at alloc_tests.c:91)]
    test_alloc_external_entity  [(during actual test at alloc_tests.c:91)]
    test_alloc_internal_entity  [(during actual test at alloc_tests.c:91)]
    test_alloc_large_group  [(during actual test at alloc_tests.c:91)]
    test_alloc_long_attr_default_with_char_ref  [(during actual test at alloc_tests.c:91)]
    test_alloc_long_attr_value  [(during actual test at alloc_tests.c:91)]
    test_alloc_long_base  [(during actual test at alloc_tests.c:91)]
    test_alloc_long_doc_name  [(during actual test at alloc_tests.c:91)]
    test_alloc_long_entity_value  [(during actual test at alloc_tests.c:91)]
    test_alloc_long_notation  [(during actual test at alloc_tests.c:91)]
    test_alloc_long_public_id  [(during actual test at alloc_tests.c:91)]
    test_alloc_nested_entities  [(during teardown at alloc_tests.c:91)]
    test_alloc_nested_groups  [(during actual test at alloc_tests.c:91)]
    test_alloc_notation  [(during actual test at alloc_tests.c:91)]
    test_alloc_parameter_entity  [(during actual test at alloc_tests.c:91)]
    ...
```

## OOM: aborts by source site (real-malloc injection, C callbacks set)

```
ours/shim: injections=2704 clean_nomem=1046 null_parser=120 ok_despite_fail=0 aborts=1538 hang=0 leak=0 badfree=0
ours/shim: aborts by site (file:line function)
     880  crates/expat-capi/src/lib.rs:1341  pieces
     100  crates/expat/src/hash/mod.rs:345  lookup_or_insert
      69  crates/expat-capi/src/lib.rs:854  strs
      69  crates/expat-capi/src/lib.rs:855  strs
      63  crates/expat-capi/src/lib.rs:1071  event_text
      60  crates/expat/src/fallible.rs:138  try_arc
      54  crates/expat-capi/src/lib.rs:1023  start_element
      54  crates/expat-capi/src/lib.rs:1029  start_element
      54  crates/expat-capi/src/lib.rs:838  copy
      51  crates/expat-capi/src/lib.rs:839  copy
      30  crates/expat-capi/src/lib.rs:1072  event_text
      21  crates/expat-capi/src/lib.rs:1034  start_element
      18  crates/expat/src/parse/decl.rs:443  {closure#1}
       9  crates/expat-capi/src/lib.rs:840  copy
       6  crates/expat-capi/src/lib.rs:1033  start_element
ours/shim: aborts in expat-capi (C-callback adapter) = 1360, in expat core = 178
```
The MM-allocator sweep (538 injections) is clean, which is why this gap is invisible to `XML_ParserCreate_MM`-based tests.

## no_global_oom_handling: errors by file

```
       26 crates/expat/src/parse/mod.rs
       17 crates/expat/src/parse/tracker.rs
       13 crates/expat/src/parse/dtd.rs
       12 crates/expat/src/pool/mod.rs
        8 crates/expat/src/parse/content.rs
        6 crates/expat/src/parse/model.rs
        6 crates/expat/src/fallible.rs
        5 crates/expat/src/hash/mod.rs
        3 crates/expat/src/parse/entity.rs
        2 crates/expat/src/parse/external.rs
        2 crates/expat/src/api.rs
        1 crates/expat/src/parse/decl.rs
errors by kind:
       52 error[E0277]: the trait bound 
       43 error[E0599]: no method named 
        3 error[E0599]: no function or associated item named 
        2 error[E0277]: a value of type 
        1 error[E0425]: cannot find function
```

## Throughput log

```
load average at start: (42.31494140625, 40.93603515625, 37.95166015625)  (cpu pinned: 31, nproc=32)
  [generated 55MB] round 1/5 done  load=42.3
  [generated 55MB] round 2/5 done  load=42.3
  [generated 55MB] round 3/5 done  load=42.3
  [generated 55MB] round 4/5 done  load=41.6
  [generated 55MB] round 5/5 done  load=41.6
## generated 55MB  (MB/s, median [min-max] of 5)
  KVB generated ours median=100.9 min=100.3 max=102.2
  KVB generated c2100 median=172.4 min=170.7 max=174.0
  KVB generated c2110 median=183.9 min=183.2 max=187.2
  [corpus x3] round 1/5 done  load=41.6
  [corpus x3] round 2/5 done  load=41.6
  [corpus x3] round 3/5 done  load=41.6
  [corpus x3] round 4/5 done  load=41.6
  [corpus x3] round 5/5 done  load=41.6
## corpus x3  (MB/s, median [min-max] of 5)
  KVB corpus ours median=116.8 min=115.9 max=117.1
  KVB corpus c2100 median=226.0 min=223.8 max=226.2
  KVB corpus c2110 median=193.6 min=191.7 max=194.5
load average at end: (41.64892578125, 40.82080078125, 37.93017578125)
```

## NOT RUN / limits

- DITA real-DTD benign document: NOT RUN (only an unpinned upstream master branch was available; DocBook 4.5 is covered, sha-pinned).
- `no_global_oom_handling` for `crates/expat-capi`: NOT RUN (it links `std`; the gate covers `crates/expat` only).
- TSAN gate uses the `XML_ParserCreate_MM` failure sweep, not the LD_PRELOAD real-malloc shim (the shim conflicts with TSAN malloc interposition).
- Fil-C comparison: NOT RUN (no Fil-C toolchain on this machine). Throughput is against gcc -O2 C builds.
- Fuzz verdict comparison ignores error positions; differential.sh compares positions.
