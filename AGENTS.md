# Notes for AI assistants

- **Writing Larimar code:** read [docs/llms.txt](docs/llms.txt) first: the rules that differ from other
  languages, with examples that compile. The specification ([docs/spec.md](docs/spec.md)) is normative.
- **Checking code:** `larimar check` (or `larimar check --json`) after each change; the messages usually say
  how to fix the problem.

## This repository: the compiler

- The compiler is written in Larimar (`src/compiler`), with the standard library in `src/std` and the C
  runtime in `src/runtime`. `bootstrap/larimarc.c` is the compiler already translated to C, to build it
  without a previous Larimar.
- Build and install: `./bootstrap/build.sh`. Check that the compiler compiles itself and that the bootstrap
  is up to date: `./bootstrap/build.sh --verify --no-install`.
- Tests: `tests/run-tests.sh` (everything) or `tests/run-tests.sh tests/language/maps_test.lar` (one file),
  with `LARIMAR_HOME` at this folder and `LARIMARC` at the compiler to test.
- After changing the compiler, refresh `bootstrap/larimarc.c` with the C of a compiler built from the current
  sources, and run `--verify`.
- The references are generated: `python3 tools/reference.py; python3 tools/std_reference.py`.
