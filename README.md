# Larimar

Larimar is a programming language that compiles to C99: classes, interfaces, lambdas, threads and
modules, with **memory without a garbage collector and without `free`**. Every value lives in a memory
(the block that created it, an object, a memory of your own), and the compiler checks that nothing
outlives what it points to. Threads run in parallel and share synchronized objects; other programs
run as processes that talk through their input and output; C libraries are reached through native
interfaces. The compiler is written in Larimar.

> **Larimar 2** (in progress, branch `v2`): what changes and why is in
> [docs/v2-decisiones.es.md](docs/v2-decisiones.es.md).

```ts
function main(): int32 {
    let names: String[*] = ["Ana", "Luis"];
    for (n in names) { println("Hello, ${n}!"); }
    return 0;
}
```

## Install

```sh
curl -fsSL https://zerh.github.io/larimar/install.sh | sh                    # macOS and Linux
powershell -c "irm https://zerh.github.io/larimar/install.ps1 | iex"         # Windows
```

Or download a release from [Releases](https://github.com/zerh/larimar/releases): Linux and Windows bring
their own C compiler (tcc), so `larimar hello.lar` runs a file at once.

## Documentation

- [Manual](docs/manual.md) ([en español](docs/manual.es.md)): the language with examples, projects,
  other programs, libraries, the editor and the tests.
- [Specification](docs/spec.md) (language 2.1): when it and the manual disagree, it wins.
- [Larimar for AI assistants](docs/llms.txt): the rules that differ from other languages, in one page
  (also for people who know other languages).
- [Bibliotecas en Larimar](docs/libraries.es.md) (in Spanish): every scenario of writing, publishing and
  using a library, each with its code and the output it gave.
- [Changelog](CHANGELOG.md) and [how to contribute](CONTRIBUTING.md): how the compiler is organized, with
  [every function of it](docs/compiler-reference.md), [every public name of std](docs/std-reference.md),
  [how libraries and tasks are made inside](docs/compiler-libraries.es.md) (in Spanish) and
  [the C of the standard library](docs/std-c.md).

## Threads and other programs

```ts
import std.os.process { Process, ProcessError };
import std.io { IoError };

synchronized class Total {
    let sum: int64 = 0;
    function add(n: int64): void { self.sum += n; }
    function get(): int64 { return self.sum; }
}

function main(): int32 {
    let total: Total = {};
    {
        let workers: byte[*] in heap = [];
        for (w in 0..4) {
            let t: Thread in workers = { run: () -> { for (k in 0..1000) { total.add(k as int64); } } };
            t.start();
        }
    }                                                   // the threads end with their memory
    println("${total.get()}");
    let git: Process = { program: "git", args: ["--version"] };
    try {
        git.start();
        println(git.stdout.readLine() ?? "");           // stdout is a stream, like a file
        git.join();
    } catch (ProcessError e) {
        println("git did not run");
    } catch (IoError e) {
        println("could not read git");
    }
    return 0;
}
```

Output: `1998000` and the version of git. Threads run in parallel and share what lives in a
`synchronized class`, whose methods take its lock (`wait until (condition)` waits inside one). Another
program runs as a `Process`: its `stdin` and `stdout` are streams, read and written like files.

## C

Larimar becomes C, and the standard library talks to the operating system through it. A program reaches
a C library through a **native interface**: its header, and where the library comes from.

```ts
native interface Sqlite "<sqlite3.h>" from "sqlite3" {      // loaded before main, in this process
    function sqlite3_libversion(): String;
}
optional native interface Gpu "gpu.h" from file "plugins/libgpu.so" { ... }   // Gpu.loaded
```

Without `from`, the library is linked with the program (`[c]` in `larimar.toml`: `include`, `compile`, `link`, `system`).

## Libraries

A project is a folder: its name, and `src/<name>.lar`; `larimar.toml` is optional. A project whose main
file has no `main` is a library. A program names its folder in `[dependencies]` and writes
`import <name>`: the library's source is compiled with the program, with one runtime and the whole
language on both sides. Its modules are `<name>` and `<name>.<part>`, so they never meet the program's
([manual of libraries](docs/libraries.es.md), in Spanish).

## Building from source

Only a C99 compiler is needed (cc, gcc, clang, tcc...):

```sh
./bootstrap/build.sh                     # builds bin/larimarc from bootstrap/larimarc.c and installs ../out/larimar
./bootstrap/build.sh --verify            # also checks that the compiler compiles itself (stage 2 = stage 3)
./bootstrap/build.sh --verify --test     # and runs all the tests
./bootstrap/build.sh --no-install
LARIMAR_PREFIX=/opt/larimar ./bootstrap/build.sh   # install somewhere else
```

On Windows, `.\bootstrap\build.ps1 -verify` (with MinGW's gcc). `bootstrap/larimarc.c` is the compiler
already translated to C. After changing `src/compiler`, `--verify` says whether it is older than it; then:

```sh
cp build/stage2.c bootstrap/larimarc.c
```

`src/std/` can only use what the compiler that compiles it already understands: something new in the
language goes into the compiler first, the bootstrap is regenerated, and then `src/std/` may use it. To
run the compiler of the repository by hand: `LARIMAR_HOME=src bin/larimarc file.lar` (or
`LARIMAR_HOME=$PWD`: the compiler finds `src/std` there too).

## Repository layout

```
larimar/
├── src/
│   ├── compiler/        the compiler (Larimar), one folder per stage, each with a README.md (its API)
│   │   ├── main.lar     the commands
│   │   ├── pipeline.lar a compilation as passes: Link, CheckRules, Assemble, Analyze, EmitC, NameC, Prune
│   │   ├── syntax/      lexer, parser, ast
│   │   ├── semantics/   linker (modules), rules, types, analyzer, expressions
│   │   ├── codegen/     gen, expressions, localnames, cprogram, prune, debugmap
│   │   ├── editor/      session (larimar check), lsp, ide, opendocuments, dap
│   │   └── project/     cc (the C compiler), testing (larimar test), libraries
│   ├── std/             the standard library (io, os, net, thread, encoding, text, time...)
│   └── runtime/         the runtime: the C under every program
├── tests/               the tests (tests/run-tests.sh)
├── bootstrap/           larimarc.c (the compiler in C), build.sh, build.ps1
├── bin/                 the launchers installed as larimar/bin/larimar(.cmd)
├── tools/
│   ├── debuggers/       lldb and gdb formatters (installed as larimar/debug)
│   └── tcc/             build the tcc that the releases bring (Linux, Windows)
├── docs/                the website (GitHub Pages), with manual.md, manual.es.md and spec.md
└── larimar.toml
```

Everything is edited here. `../out/larimar/` is the **installation**, which `bootstrap/build.sh` fills
and can be deleted and regenerated at any time: `bin/larimarc`, `bin/larimar` (sets `LARIMAR_HOME`),
`std/`, `doc/`, `debug/` and, in the releases for Linux and Windows, `toolchain/tcc/`.

## Tests

```bash
tests/run-tests.sh            # everything: larimarc test on tests/, plus the runner check and std-check
tests/run-tests.sh memory     # only the tests whose path or name contains "memory"
bin/larimarc test tests/std   # only larimarc test, on one folder
```

Tests are `test function`s with `std.test` checks ([manual, chapter 26](docs/manual.md#tests-test-function-and-larimar-test)), grouped one file per topic
(`tests/std/pool_test.lar`, `tests/language/threads_test.lar`...), run with AddressSanitizer and UBSan. The
ones that test the compiler itself use `tests/support/compiler.lar`: `failsWith(raw"""...""", "error")` for a
program the compiler must reject, and `runs("tests/cases/...", [lines])`, `panics(...)`, `memoryError(...)`
for the programs in `tests/cases/` (chapter 29).
Every bug found goes in as a test first.

`tests/lsp/lsp_test.lar`, `tests/debug/debug_test.lar` and `tests/tls/tls_test.lar` start the compiler,
the debuggers and a client as other programs (`std.os.process`) and talk to them like an editor would:
`larimar check --json` and `larimar lsp`, `larimar --debug` with lldb, gdb and `larimar dap`, and
`https://` against a local HTTPS server (the certificate in `tests/tls`). No Python is needed.

## Plugins and dependencies

Other programs of `$LARIMAR_HOME/bin` answer commands of `larimar`, declared in `$LARIMAR_HOME/plugins/<name>.toml`
(a tool can add `larimar hello` that way). The libraries written in Larimar that a project
uses are named in `[dependencies]`, each with the folder of its project. ([manual, chapter 26](docs/manual.md#26-projects-larimartoml-and-larimar-build).)

## Editor support

`larimar check [file|folder] [--json]` reports the errors without generating C. `larimar lsp` is the
language server (see "The editor" in chapter 26 of the [manual](docs/manual.md)): the server keeps the open documents
(in a memory it compacts; `editor/opendocuments.lar` for the worker) and answers each request with a
`larimarc lsp-worker`, a process that links and analyzes the program (`editor/session.lar`) and answers
from the analysis (`editor/ide.lar`).

`larimar test --list --json` lists the tests and `larimar test --json [file] [--test <name>]` runs them,
one JSON object per line: that is how the VS Code extension shows them in its Testing view.

`larimar build --debug` compiles with `-g -O0`, `#line` directives to the `.lar` files and a debug map
(`build/<name>.debug.json`, from `codegen/debugmap.lar`). `larimar dap` (`editor/dap.lar`) is the debugger for editors:
a DAP adapter written in Larimar over LLVM's `lldb-dap`, which shows the stack, variables and values
as Larimar (names, real classes, Table, enums), understands Larimar paths in evaluate and stops on
panics as exceptions. `tools/debuggers/larimar_lldb.py` and
`tools/debuggers/larimar_gdb.py` show the same values in lldb and gdb from a terminal. `tests/debug/debug_test.lar`
checks all of it.

## Source Files Overview

Each folder of `src/compiler` has a README.md: what it does, and its API (written by
`tools/reference.py` from the code). Every function: [docs/compiler-reference.md](docs/compiler-reference.md).

| File | Purpose |
|------|---------|
| main.lar | CLI, project management |
| pipeline.lar | One compilation (`Compilation`) and its passes |
| syntax/ | Lexer, parser (its grammar, by theme), the tree (`ast.lar`) |
| semantics/linker.lar | Modules and imports, native interfaces (and what tasks need) |
| semantics/rules.lar | The rules about modules, one object each (`languageRules()`; `error[rule-id]`) |
| semantics/types.lar | Type system, symbol tables |
| semantics/analyzer.lar, analyzer/ | Semantic analysis: declarations, classes, statements, flow, compact, narrowing, threads, order |
| semantics/expressions.lar, expressions/ | Expressions: constants, conversions, literals, operators, calls, callbacks to C, switches |
| codegen/gen.lar, gen/ | C generation: the file, types, classes, statements |
| codegen/expressions.lar, expressions/ | C of expressions: strings, operators, calls, callbacks to C, clone, lambdas, patterns |
| codegen/localnames.lar | The names of the compiler's variables in the C |
| codegen/cprogram.lar | The C as parts: text, and each function whole (CProgram, CFunction) |
| codegen/prune.lar | Only the C the program reaches: of what it generates, and of the runtime (src/runtime/) |
| codegen/debugmap.lar | Debug map: C names and types of every variable, for the debugger |
| editor/session.lar | One analysis without C; larimar check |
| editor/lsp.lar | Language server: JSON-RPC, documents, workers |
| editor/ide.lar | Editor answers: hover, definition, references, symbols, completion |
| editor/opendocuments.lar | The editor's open documents, which the linker reads before the disk |
| editor/dap.lar | Debugger: DAP adapter over lldb-dap, values shown as Larimar |
| project/cc.lar | Calling the C compiler and other programs |
| project/testing.lar | Test runner: larimar test and test functions |
| project/libraries.lar | Libraries of [dependencies]: their folders and their checks |

## License

[MIT](LICENSE).
