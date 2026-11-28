# Credits

**axexpat** is derived from [expat-parity](https://github.com/chemicalpeace/expat-parity)
(commit `ba46312c`) by its contributors, licensed MIT. expat-parity is a Rust
port of [libexpat](https://github.com/libexpat/libexpat) 2.10.0 by the Expat
maintainers (Thai Open Source Software Center Ltd, Clark Cooper and the Expat
maintainers), also licensed MIT.

- `LICENSE` and `NOTICE` are carried over from expat-parity unchanged.
- The full upstream git history is preserved (remote `upstream`).
- The vendored libexpat C sources under `crates/expat-oracle/vendor/expat/`
  are unmodified copies, used only as a test oracle.
- Files added by axexpat (e.g. `oracles/`, this file) are MIT-licensed under
  the same `LICENSE`.
