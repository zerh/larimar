# Bibliotecas, hilos y C: cómo están hechos en el compilador

Para quien tenga que **tocar el compilador** (Larimar 2). Dice dónde vive cada pieza de las bibliotecas,
de los hilos y del C de un programa, con los nombres reales de las funciones.

- Para escribir o usar una biblioteca: [libraries.es.md](libraries.es.md) y el capítulo 27 del
  [manual](manual.es.md). Los hilos: capítulo 22; otros programas y el C: capítulo 23.
- Cómo se organiza el código en general: [CONTRIBUTING.md](../CONTRIBUTING.md).
- Cada función del compilador, con su firma: [compiler-reference.md](compiler-reference.md).
- El C de la biblioteca estándar: [std-c.md](std-c.md).
- Las decisiones de Larimar 2: [v2-decisiones.es.md](v2-decisiones.es.md).

Lo que el compilador escribe para el programa es Larimar (o AST de Larimar), que se analiza como cualquier
módulo. El C que hace falta (los procesos, cargar librerías) está en std.

## Contenido

1. [El mapa](#1-el-mapa)
2. [Una biblioteca en un programa](#2-una-biblioteca-en-un-programa)
3. [Hilos](#3-hilos)
4. [El C de un programa](#4-el-c-de-un-programa)
5. [Si quieres cambiar…](#5-si-quieres-cambiar)

---

## 1. El mapa

```mermaid
flowchart TB
    toml["main.lar: project<br/>larimar.toml opcional, [c]"]
    libs["project/libraries.lar<br/>larimarLibraries, libraryConfig"]
    linker["semantics/linker.lar<br/>visit, moduleFile"]
    loads["linker.lar: writeLibraries<br/>Nombre__loaded antes de main"]
    threads["analyzer/threads.lar<br/>checkThreadRun, checkThreads"]
    toml --> libs
    libs --> linker
    linker --> loads
```

| Archivo | Qué hace |
|---|---|
| `src/compiler/main.lar` | `load` y `project`: sin `larimar.toml`, la carpeta lo dice (nombre, `src/<nombre>.lar`); `kind` se deduce de `main`; `[c]` (con las secciones por sistema y procesador, y el `[c]` de cada dependencia) da `staticBefore`, `staticAfter` y `ship` al comando de C |
| `src/compiler/project/libraries.lar` | `larimarLibraries` y `libraryConfig`: una biblioteca puede no tener toml; es biblioteca si su archivo principal no tiene `main` |
| `src/compiler/semantics/linker.lar` | `writeLibraries` (librerías de C), `linkFirst`, `inLanguageFile` |
| `src/compiler/semantics/analyzer/threads.lar` | `checkThreadRun` (`Thread { run: ... }`), `checkThreads`, `sendable`, las reglas de las clases sincronizadas |
| `src/compiler/codegen/gen.lar` | `Thread__entry` llama a `Thread.body`; `start` y `join` los escribe el compilador |
| `src/std/lang.lar` | `Task` y `Thread` |
| `src/std/thread.lar` | `ThreadPool` |
| `src/std/os/process.lar` | `Process`: otro programa |
| `src/std/os/library.lar` | `Library.open`, `bind`, `load` (lo que corre antes de `main`) |

---

## 2. Una biblioteca en un programa

No hay frontera: la biblioteca son módulos más del programa. Lo único especial es dónde se buscan sus
archivos (`libraryOf`, `moduleFile`) y que el nombre de un módulo del programa no puede chocar con uno de
una biblioteca (`visit`). Sin `larimar.toml`, el nombre es el de la carpeta y el archivo principal
`src/<nombre>.lar` (o `src/main.lar`).

---

## 3. Hilos

- **`Thread`** es de `std.lang`; `classInfo.thread` es esa clase (`builtin` y `Thread`). `start()` y
  `join()` no tienen cuerpo: los escribe el compilador (`lar_thread_start`, `lar_thread_join`); el hilo
  nuevo corre `Thread__entry`, que llama a `body()`, y este a `run.run()`.
- **`checkThreadRun`**: `run:` es una lambda escrita ahí (se revisa lo que captura y, con `checkThreads`,
  las globales que alcanza) o un objeto de una clase sincronizada.
- La memoria de un `Thread` lo espera antes de liberarse (`lar_memory_on_free` con `lar_thread_final`).

---

## 4. El C de un programa

- **`native interface X "h" from "lib"`** (o `from file`, u `optional`) se parsea en `nativeInterface`
  (`syntax/parser/natives.lar`): queda `opened`, sus funciones son punteros (`X__f__bound`) y no tienen
  cuerpo de C. `writeLibraries` agrega al principio del módulo un global
  `X__loaded: bool = LarimarLibrary.load(X, "lib", esArchivo, opcional)`, y `loaded` como miembro de `X`:
  los globales se inicializan antes de `main`, así que la librería se carga entonces.
- **Sin `from`**, la interfaz es estática: llamadas directas, y la librería va en `[c]` (`link`, `system`).
- `NoCOutsideStd` (`semantics/rules.lar`) deja native interfaces arriba de un módulo de un programa; lo
  demás de C sigue siendo de std.
- `type T = c_t* { campos } released by f;`: `nativeCType` acepta `released by` después de los campos;
  `typeWithFields` distingue un puntero con campos de un struct por valor.

---

---

## 5. Si quieres cambiar…

| Quieres | Toca |
|---|---|
| Qué puede usar un hilo | `sendableIn`, `checkThreads` (`analyzer/threads.lar`) |
| Cómo arranca un hilo | `Thread__entry`, `start`, `join` (`codegen/gen.lar`), `src/runtime/thread.c` |
| Cómo se carga una librería de C | `writeLibraries` (`semantics/linker.lar`), `load` (`src/std/os/library.lar`) |
| El proyecto sin toml, `[c]` | `load`, `project` (`main.lar`), `libraryConfig` (`project/libraries.lar`) |

Después de cualquier cambio en `src/compiler`:

```mermaid
flowchart TB
    a["Cambio en src/compiler"] --> b["Punto fijo:<br/>dos C seguidos idénticos"]
    b --> c["cp a bootstrap/larimarc.c"]
    c --> d["./bootstrap/build.sh --verify --test"]
    d --> e["tests/language/threads_test.lar, tests/project/libraries_test.lar,<br/>tests/c/native_interface_test.lar"]
```
