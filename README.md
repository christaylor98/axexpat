# axexpat

A memory-safe Rust port of [libexpat](https://github.com/libexpat/libexpat) 2.10.0, built to be a drop-in
replacement: the `axexpat-capi` crate builds a `libexpat.so.1` that exposes the libexpat C ABI, so a program built
against libexpat can run against it unchanged. The parser core is also usable directly from Rust as the `axexpat`
crate.

axexpat is derived from [expat-parity](https://github.com/chemicalpeace/expat-parity) (MIT), itself a port of
libexpat (MIT). See [`CREDITS.md`](CREDITS.md); `LICENSE` and `NOTICE` are carried over from upstream.

## How it is verified

Every claim is backed by a script in [`oracles/`](oracles/) that compares the port against C libexpat 2.10.0, or
checks a property directly, and exits non-zero when the claim fails. Results at the published commit (`cfe55ea0` of
the development tree):

| Gate | Result |
|---|---|
| Unit tests | 360 pass |
| Differential vs C 2.10.0 (events, errors and error positions) | 3087 files, 0 diffs |
| libexpat's own `runtests` suite | same result as the C baseline; the 98 checks that differ are white-box tests (see Known limits) |
| Out-of-memory injection | 358 shim-abort cases, down from 1538; 0 MM aborts; 0 leaks |
| Attack gate (`oracles/attacks.sh`) | 0 diffs vs C |
| Multi-parser gate (`oracles/multi.sh`) | 0 diffs |
| Differential fuzzing | 888,155 cases, 0 crashes, 0 diffs |

The parser core (`crates/axexpat`) is `#![forbid(unsafe_code)]`. The `unsafe` code needed for the C ABI is confined
to `crates/axexpat-capi` and the oracle FFI in `crates/expat-oracle`.

[`oracles/BASELINE.md`](oracles/BASELINE.md) is the snapshot taken **before** the hardening fixes (red gates
included); it is kept as history and does not describe the current state.

## Known limits

- **OOM:** 358 allocation-failure cases still abort via the C shim on a real allocator (down from 1538). The
  remaining ones are not graceful failures.
- **runtests:** 98 of the libexpat `runtests` checks are white-box tests that call internal functions libexpat does
  not export (`expat.h` does not expose them), so they cannot run against any drop-in library. They are not
  counted as library defects, and they are not passing either.
- The C API slice is not guaranteed complete; see the `axexpat-capi` crate docs.
- Status is experimental. Pre-1.0, not used in production.

## Speed

Indicative only, measured on a loaded machine on 2026-11-28: about 0.92x the throughput of C libexpat 2.10.0 on a
55 MB document, and about 0.75x on a small-file corpus. The port is slower than the C original.

## Running the oracles

```sh
oracles/fetch-c-refs.sh   # fetch the C reference sources
oracles/run-all.sh        # all gates; writes oracles/BASELINE.md
oracles/differential.sh   # or one gate at a time: suite.sh, oom.sh, attacks.sh, multi.sh, fuzz.sh
scripts/build-dropin.sh   # build target/dropin/lib/libexpat.so.1
```

Note: rebuild `oracles/.cache` (C reference builds and generated inputs; it is not shipped) before rerunning
the gates. `fetch-c-refs.sh` rebuilds the C references on demand.

## License

MIT, see [`LICENSE`](LICENSE) and [`NOTICE`](NOTICE).
