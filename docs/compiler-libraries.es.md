# Bibliotecas, tareas y C: cómo están hechas en el compilador

Para quien tenga que **tocar el compilador** (Larimar 2). Dice dónde vive cada pieza de las bibliotecas,
de las tareas (`std.task`), de lo que viaja y del C de un programa, con los nombres reales de las
funciones.

- Para escribir o usar una biblioteca: [libraries.es.md](libraries.es.md) y el capítulo 27 del
  [manual](manual.es.md). Las tareas y el C: capítulo 23.
- Cómo se organiza el código en general: [CONTRIBUTING.md](../CONTRIBUTING.md).
- Cada función del compilador, con su firma: [compiler-reference.md](compiler-reference.md).
- El C de la biblioteca estándar: [std-c.md](std-c.md).
- Las decisiones de Larimar 2: [v2-decisiones.es.md](v2-decisiones.es.md).

Todo comparte una idea: **lo que el compilador escribe para el programa es Larimar** (o AST de Larimar),
que se analiza como cualquier módulo. El C que hace falta (la memoria compartida, los procesos, cargar
librerías) está en std.

## Contenido

1. [El mapa](#1-el-mapa)
2. [Una biblioteca en un programa](#2-una-biblioteca-en-un-programa)
3. [Lo que viaja: serialización deducida](#3-lo-que-viaja-serialización-deducida)
4. [Tareas, hilos y procesos](#4-tareas-hilos-y-procesos)
5. [Canales](#5-canales)
6. [El C de un programa](#6-el-c-de-un-programa)
7. [Si quieres cambiar…](#7-si-quieres-cambiar)
8. [Lo que cuesta mantener](#8-lo-que-cuesta-mantener)

---

## 1. El mapa

```mermaid
flowchart TB
    toml["main.lar: project<br/>larimar.toml opcional, [static]"]
    libs["project/libraries.lar<br/>larimarLibraries, libraryConfig"]
    linker["semantics/linker.lar<br/>visit, moduleFile"]
    data["linker.lar: writeData<br/>std.task.data"]
    loads["linker.lar: writeLibraries<br/>Nombre__loaded antes de main"]
    on["expressions/calls.lar<br/>messageCallback: on(Tipo, cb)"]
    threads["analyzer/threads.lar<br/>checkThreadRun, checkTaskFields"]
    wrapper["codegen/gen/classes.lar<br/>mainWrapper: LARIMAR_PROCESS"]
    toml --> libs
    libs --> linker
    linker --> data
    linker --> loads
    data -. taskClasses .-> wrapper
```

| Archivo | Qué hace |
|---|---|
| `src/compiler/main.lar` | `load` y `project`: sin `larimar.toml`, la carpeta lo dice (nombre, `src/<nombre>.lar`); `kind` se deduce de `main`; `[static]` da `staticBefore` y `staticAfter` al comando de C |
| `src/compiler/project/libraries.lar` | `larimarLibraries` y `libraryConfig`: una biblioteca puede no tener toml; es biblioteca si su archivo principal no tiene `main` |
| `src/compiler/semantics/linker.lar` | `writeData` (lo que viaja y las tareas), `writeLibraries` (librerías de C), `linkFirst`, `inLanguageFile` |
| `src/compiler/semantics/expressions/calls.lar` | `messageCallback`: `canal.on(Tipo, cb)` pasa a `onKey("Tipo", (m_) -> { if (m_ is Tipo v) { ... } })` |
| `src/compiler/semantics/analyzer/threads.lar` | `checkThreadRun` (`Thread { task: ... }`), `checkTaskFields` (campos de `Task` y `SharedTask`), `isChannel` |
| `src/compiler/codegen/gen.lar` | `Thread__entry` llama a `Thread.body`; `launch` y `join` los escribe el compilador |
| `src/std/task.lar` | `SharedTask`, `Task`, `Channel`, `Thread`, `listen`, `encodeValue`/`decodeValue`, `taskLeft`/`taskBack` |
| `src/std/os/process.lar` | `Process { task }`, `ProcessPool`, `serveTasks`, `TaskWire` (control: task, done, fail) |
| `src/std/os/process/shared.lar` | los streams de memoria compartida, transporte de los canales |
| `src/std/os/library.lar` | `Library.open`, `bind`, `load` (lo que corre antes de `main`) |

---

## 2. Una biblioteca en un programa

No hay frontera: la biblioteca son módulos más del programa. Lo único especial es dónde se buscan sus
archivos (`libraryOf`, `moduleFile`) y que el nombre de un módulo del programa no puede chocar con uno de
una biblioteca (`visit`). Sin `larimar.toml`, el nombre es el de la carpeta y el archivo principal
`src/<nombre>.lar` (o `src/main.lar`).

---

## 3. Lo que viaja: serialización deducida

`writeData` corre en el linker cuando el programa enlaza `std.task`:

1. Junta las clases (no `synchronized`) y structs de los módulos que no son de std, con los campos de
   sus clases padre (`classChain`).
2. Decide, a punto fijo, cuáles **viajan**: cada campo es un escalar (`taskScalar`), `Table`, un extremo
   de canal (`Channel`, solo como campo simple), otro tipo que viaja, o un opcional o una lista de ellos
   (`travels`). Se resuelve por nombre (`dataTypeNamed`: del módulo, importado por nombre o `alias.Nombre`).
3. Escribe en cada módulo `larimarDataEncode(v: Table): Table` (`{ "@t": clave, f: campos, d: profundidad }`)
   y `larimarDataDecode(name, fields): Table`, y para sus clases `Task`, `larimarTaskValue`,
   `larimarTaskOf`, `larimarTaskInto` (los campos que volvieron, uno por uno: `backField`; los canales no)
   y `larimarTaskChannels` (los extremos que la tarea tiene en sus campos). La clave es el nombre del tipo en el programa (`mangledIn`), el mismo que usa
   `messageCallback`.
4. Escribe el módulo `std.task.data`, que pregunta a todos (el más profundo gana: una subclase antes que su
   padre), y cambia `encodeObject`, `decodeObject`, `taskData`, `taskFrom`, `taskInto` y `taskChannels`
   de `std.task` para que le pregunten. std no importa `std.task.data` por sí mismo: así no tiene ciclos.

Un extremo de canal viaja como los nombres de sus dos streams, cruzados (`{ "@ch": [recibo, envío] }`):
del otro lado es el otro extremo. Al codificarlo se marca `given`; darlo a una segunda tarea es un panic.

---

## 4. Tareas, hilos y procesos

- **`Thread`** es de `std.task`; `classInfo.thread` es la clase `std__task__Thread`. `start()` y `join()`
  están en Larimar; `launch()` y `joinThread()` los escribe el compilador. Con un objeto de una clase
  `Task`, `start()` lo codifica como texto (los canales cruzan) y el hilo (`body()` → `runCopy`) hace su
  propia copia en su memoria, la corre, cierra sus canales y devuelve con `taskLeft` lo que cambió por un
  canal interno; `join()` atiende los canales, espera el hilo y copia de vuelta (`taskBack`). Así nada se
  comparte entre hilos fuera de la memoria por defecto. Una lambda o una `SharedTask` corre tal cual.
- **`checkThreadRun`**: una lambda en `task:` se revisa como antes (§18.5: lo que captura, y las globales);
  un objeto de una clase, con `checkTaskFields`: una `Task` lleva datos y extremos de canal; una
  `SharedTask`, valores, extremos y objetos `synchronized`.
- **`Process { task }`**: `start()` codifica la tarea (`taskValue`), arranca una copia (`startCopy`) y le
  manda `{ kind: "task", value }` por el `TaskWire`. La copia (`serveTasks`, porque `mainWrapper` ve
  `LARIMAR_PROCESS`) hace la tarea de nuevo (`taskOfValue`), corre `run()`, cierra sus canales y responde
  `{ kind: "done", value }` con solo los campos que cambiaron (`taskLeft`, comparando con lo que llegó).
  `join()` atiende los canales de la tarea (`channelsOf`) mientras espera `done` o `fail`, copia de vuelta
  (`taskBack`) y al final `drain()`. Esperar no sondea a ritmo fijo: `pause(paso)` gira y luego duerme cada
  vez más.
- **`ProcessPool`**: `submit` codifica, guarda la tarea y encola; `dispatch` reparte entre copias; `wait`
  atiende los canales y los avisos de cada copia, y copia de vuelta cada tarea al terminar.

---

## 5. Canales

- Un `Channel` son dos nombres de stream (envío y recibo) y, al usarse, los streams abiertos. **El
  primero que lo usa crea cada stream; el otro lo abre** (`streamOut`, `streamIn`: primero abre, si no
  existe crea, y si otro lo creó en ese momento, abre).
- Un stream **conserva su nombre** mientras el otro lado no lo abrió, aunque quien lo creó ya lo cerró
  (`lar_shared_close`): lo escrito antes de cerrar no se pierde.
- `send` codifica con `encodeValue` y escribe un frame (`framed`, JSON); `poll` y `listen` leen frames
  (`Frames`) y `deliver` llama al callback de la clave del mensaje; sin callback, un `panic` que la nombra.
- `drain` lee lo que ya llegó sin esperar (`available()`), y termina el extremo (`onClose`).

---

## 6. El C de un programa

- **`native interface X "h" from "lib"`** (o `from file`, u `optional`) se parsea en `nativeInterface`
  (`syntax/parser/natives.lar`): queda `opened`, sus funciones son punteros (`X__f__bound`) y no tienen
  cuerpo de C. `writeLibraries` agrega al principio del módulo un global
  `X__loaded: bool = LarimarLibrary.load(X, "lib", esArchivo, opcional)`, y `loaded` como miembro de `X`:
  los globales se inicializan antes de `main`, así que la librería se carga entonces.
- **Sin `from`**, la interfaz es estática: llamadas directas, y la librería va en `[static]`.
- `NoCOutsideStd` (`semantics/rules.lar`) deja native interfaces arriba de un módulo de un programa; lo
  demás de C sigue siendo de std.
- `type T = c_t* { campos } released by f;`: `nativeCType` acepta `released by` después de los campos;
  `typeWithFields` distingue un puntero con campos de un struct por valor.

---

## 7. Si quieres cambiar…

| Quieres | Toca |
|---|---|
| Qué tipos viajan, y cómo | `travels`, `writeData` (`semantics/linker.lar`); `encodeValue`, `decodeValue` (`src/std/task.lar`) |
| Qué puede llevar una tarea | `checkTaskFields`, `sendableIn` (`analyzer/threads.lar`) |
| `on(Tipo, cb)` | `messageCallback` (`expressions/calls.lar`), `onKey` (`src/std/task.lar`) |
| Cómo arranca una copia | `mainWrapper` (`codegen/gen/classes.lar`), `serveTasks` y `TASKS_ENV` (`src/std/os/process.lar`) |
| Cómo se carga una librería de C | `writeLibraries` (`semantics/linker.lar`), `load` (`src/std/os/library.lar`) |
| El proyecto sin toml, `[static]` | `load`, `project` (`main.lar`), `libraryConfig` (`project/libraries.lar`) |
| Cómo esperan los streams | `lar_shared_wait`, `lar_shared_close` (`src/std/os/process/shared/common.lar`) |

Después de cualquier cambio en `src/compiler`:

```mermaid
flowchart TB
    a["Cambio en src/compiler"] --> b["Punto fijo:<br/>dos C seguidos idénticos"]
    b --> c["cp a bootstrap/larimarc.c"]
    c --> d["./bootstrap/build.sh --verify --test"]
    d --> e["tests/std/pool_test.lar, tests/project/libraries_test.lar,<br/>tests/c/native_interface_test.lar"]
```

---

## 8. Lo que cuesta mantener

- **El código que escribe el compilador está en textos** (`writeData`); un error en él sale como un error
  de análisis del módulo generado. `writeLibraries` arma AST directamente.
- **Todo viaja por JSON**, también sobre memoria compartida: simple y legible, pero cada mensaje se
  serializa; aún no hay una forma binaria ni se entrega una memoria sin copiar.
- **Solo se ha ejecutado en Linux.** En Windows, un stream con nombre desaparece cuando se cierra su último
  handle: lo escrito por un proceso que ya terminó, y que el otro lado no abrió, puede perderse allí.
