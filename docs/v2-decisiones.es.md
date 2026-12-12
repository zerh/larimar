# Larimar 2: decisiones

Lo que cambia en la versión 2 del lenguaje, separado según quién lo decidió. Sirve para revisar la
versión 2 antes de darla por buena.

- **Aprobado**: lo decidió el autor del lenguaje.
- **Detalle de implementación**: hacía falta para implementar algo aprobado y no se discutió, o se
  propuso sin confirmar. Se implementó así para poder revisarlo funcionando; puede cambiar.
- **Estado**: al final, qué quedó hecho en la rama `v2` y qué no.
- **No adoptado**: se discutió y se descartó.
- **Pendiente**: se discutió sin decidir; la versión 2 no lo incluye.

La meta de la versión 2: **una forma para cada cosa, reglas claras, sin excepciones raras.**

---

## 1. Aprobado

### Comunicación entre hilos y procesos

> **Reemplazado en la revisión (§6, «Vuelta a los hilos de v1»):** las tareas ya no van a otros procesos.
> Lo de esta sección sobre `Task`, `SharedTask`, `Channel` y `ProcessPool` queda como historia.

- Hay **una sola forma** de comunicar procesos: mensajes con tipo por un `Channel`, recibidos con
  callbacks (`canal.on(Tipo, cb)`). Una petición con respuesta es un patrón (con un id), no otro mecanismo.
- **`Task` es una sola interfaz para hilos y procesos** (`Thread` y `Process` reciben la misma):
  1. `Task { function run(padre: Channel): void; }`; un lambda también es una tarea.
  2. Al arrancar, la tarea se lleva sus datos: se copian, y quien la creó ya no los usa.
  3. Sus campos son datos y extremos de canal; el compilador lo revisa en la clase.
  4. Las globales que nunca cambian se leen desde cualquier tarea; una tarea no modifica globales.
- **Híbrido: `SharedTask`**, una interfaz que corre solo en hilos y puede además llevar objetos
  `synchronized` (compartidos, no copiados). `synchronized class` y `wait until` se quedan para eso.
  (Implementado con `Task extends SharedTask`: así un `Thread` acepta las dos y un `Process` solo `Task`,
  y el compilador lo revisa.)
- `ProcessPool` corre `Task`; lo común entre tareas vive en quien las lanzó y se actualiza por mensajes.
- Con la cola llena, `send` **espera**, con un tope fijo.
- Programas que no son de Larimar: se les habla por su entrada y salida estándar o por un socket.
- Se eliminan: `std.os.rpc`, `UnsafeTask` y su `setup`, `LibraryLoader`, los "tableros" de memoria
  compartida (la memoria compartida deja de ser pública).

### C

- **Toda llamada a C es por `native interface`**, en el mismo proceso. `unsafe_c` ya no existía.
- La vida de un callback que C guarda se dice con `in`; el contexto puede ir en un campo del tipo nativo
  (`in timer.data`).
- Tipos nativos con campos y liberación al final:
  `type uv_timer = uv_timer_t* { let data: void*; } released by uv_close(done);`
- Las librerías se cargan de forma programática, desde un nombre o una ruta.

### Tipos y expresiones

- **`as` convierte, `is` pregunta.** `as` solo entre números y entre punteros, y nunca falla. Bajar de
  clase o leer un valor de un `Table` es con `is`.
- **`Any` se llama `Table`**, y es el mapa del lenguaje: puede guardar objetos. **No hay genéricos.**
- **Mapas con tipo: `V[String]`** (implementado), al lado de `T[N]` y `T[*]`, como `int[string]` en D.
  Entre corchetes, `String` siempre es la clave (nunca una capacidad); claves enteras chicas ya son un
  arreglo. Se escriben como una `Table` con entradas con nombre (`{ web: 80 }`), así que cambiar el tipo
  de una variable de `Table` a mapa no cambia sus datos. Leer da `V?`; `m[k] += v` en mapas de números
  empieza en 0; un mapa no guarda `null`; se recorre sin orden fijo. `Table` queda para datos de forma
  desconocida.
- **Mapas y tablas resisten "hash flooding"** (implementado): semilla propia por mapa (un secreto del
  proceso, del azar del sistema, mezclado con su dirección) y un hash rápido; si una inserción mira más de
  128 casillas (con el mapa a menos de la mitad, eso no pasa por azar), el mapa pasa a SipHash-1-3 con su
  semilla como clave, para siempre. Es la "amortized hashing strategy" que se propuso para Rust. El orden
  de un `for` sobre un mapa puede cambiar entre ejecuciones; el de `Table` no (orden de inserción).
- **Serialización deducida**: se serializan los primitivos, los textos, las listas y las instancias cuyos
  campos son serializables. No se marca nada.
- **Las funciones estáticas se escriben fuera del tipo** (`function Tipo.f()`), también en interfaces.
  `static function` dentro de un tipo desaparece.
- **Lambdas de una expresión**: después de `->` va una expresión o un bloque, igual que en `switch`.
- **Un lambda se convierte en una interfaz de un solo método**, como en Java (se mantiene). `::` se
  mantiene.
- **Los operadores definidos por el usuario se mantienen.**
- **El texto crudo mantiene su regla**: si el contenido tiene comillas, se agrega una más al delimitador.

### Memoria

- **`Memory.compact` se elimina.**
- Sin `in` en bloques.
- **Los errores de vida útil dicen exactamente qué escribir** (créalo dentro del `push`, `in m`,
  `clone()`).

- **`in` solo donde se declara un lugar, siempre después del tipo** (decidido el 2026-12-09,
  implementado el 2026-12-10): `let s: Session in conn = Session(client);`, `p: T in m` (como hoy) y
  `function f(): T in default`. No hay `in` dentro de expresiones: ni en `return`, ni en argumentos,
  ni al asignar. El valor se crea donde va:
  - al asignar a una variable, campo o global, en la memoria de ese lugar (una global vive en
    `default`; un campo, en la de su objeto; una variable, en la que dice su `let`, o la del bloque);
  - un argumento, donde dice su parámetro (`push` recibe `in self`: va a la memoria de la lista); si
    el parámetro no dice nada, en la memoria del bloque;
  - `return`, donde dice el tipo del resultado; sin `in`, en la memoria de quien llama.
  Hoy hay unos 1.400 `in default` y unos 110 `return ... in` en el compilador, casi todos se borran sin
  más; los `return ... in default` pasan al tipo del resultado.
  - Un parámetro sin `in` solo se lee. Para guardarlo (en un campo, una lista del objeto, una global),
    su `in` es obligatorio: es parte del tipo del lugar donde se guarda (`c: Cita in self` para
    `self.citas`). No es el valor por defecto: de unos 389 parámetros de métodos del repo, 3 lo llevan.
    El error dice qué agregar: "agrega `in self` al parámetro `c`".
  - Sin `in`, todo vive en el bloque: una variable muere al cerrar el suyo; un parámetro se presta
    durante la llamada; un resultado vive en el bloque de quien llama. Con `in`, donde dice: `default`,
    una memoria con nombre, `self` (parámetros) o una memoria recibida (`): Tree in mem`).
  - En una interfaz o un método abstracto, el `in` del resultado obliga a cada implementación, y quien
    llama guarda el resultado sin `clone()` (ej. `function nombre(): String in default;`).
  - `clone()` queda solo para copiar algo que ya existe en una memoria más corta.
  - Las globales viven en `default` sin escribirlo: sin `in`, un valor vive en su bloque, y el bloque de
    una global es el programa entero. Asignarle algo nuevo lo crea en `default`, que no se libera nunca.
    La documentación lo advierte (sin aviso del compilador: solo vería el caso de un bucle directo): para estados que se reemplazan seguido, usar un objeto o una memoria
    propia (`in heap`) en el bloque adecuado, y llaves para liberar lo temporal antes.
  - Larimar no tiene usuarios todavía: sin periodo de transición. La forma vieja (`in` al final) deja de
    existir, y el código del repo se migra con un script interno.
  - Después, en el editor (sin cambiar el lenguaje): el LSP muestra dónde vive cada valor al pasar el
    ratón y, opcionalmente, en gris junto a la declaración; y ofrece como acción rápida los arreglos que
    piden los errores ("agrega `in self` al parámetro `c`", "este `clone()` sobra").

### Proyectos

- **`larimar.toml` es opcional.** Sin él: el nombre es el de la carpeta y el archivo principal es
  `src/<nombre>.lar`. Programa o biblioteca se deduce: con `function main()` es un programa. `version`
  se elimina. El toml aparece solo para `[dependencies]`, C enlazado estático y flags de C.
- **El C de un proyecto, en `[c]`** (acordado el 2026-12-08, implementado el 2026-12-10). `[static]` se une a `[c]`
  sin periodo de transición. Las claves dicen qué hace el compilador:

  | Clave | Lleva | Hace |
  |---|---|---|
  | `compiler`, `flags` | programa, opciones | como hoy; los decide solo el programa |
  | `include` | carpetas | `-I` |
  | `compile` | archivos `.c` | los compila con el programa |
  | `link` | archivos `.a` / `.lib` | los mete dentro del ejecutable |
  | `system` | nombres; `X.framework` en macOS | `-lX`, o `-framework X` |
  | `ship` | archivos o carpetas | los copia junto al ejecutable al construir |

  - Las rutas son relativas a la carpeta del toml que las escribe, y se escriben tal cual (sin
    variables: cada librería nombra sus archivos a su manera).
  - `[c]`, luego `[c.linux]` / `[c.macos]` / `[c.windows]` / `[c.unix]`, luego
    `[c.<sistema>.x86_64]` / `[c.<sistema>.arm64]`: cada nivel suma al anterior; solo `compiler`
    reemplaza. La arquitectura es la del programa que se construye, no la de la máquina.
  - Una dependencia aporta `include`, `compile`, `link`, `system` y `ship` al programa (hoy su
    `[static]` no llega); no aporta `compiler` ni `flags`.
  - Una dependencia puede declarar en `[project]` lo que cubre:
    `targets = ["linux.x86_64", "linux.arm64", "macos", "windows.x86_64"]` (`macos`: las dos
    arquitecturas). Al construir para algo que no cubre, el error sale antes de generar C, con lo que sí
    cubre. Sin `targets`, se asume que cubre todo.
  - `from "nombre"` busca primero junto al ejecutable (y en su `libs/`), después en el sistema: el
    mismo código sirve instalado o repartido con `ship`.
  - Avisos para errores típicos: un nombre en `link` sugiere `system`; un `.framework` fuera de macOS.

---

## 2. Detalles de implementación (a revisar)

- **Canales**: `Channel.pair()` da `first` y `second`; `send(v)` (da `false` si el otro lado ya no está),
  `on(Tipo, cb)`, `onClose(cb)`; `canal.listen()` atiende un canal, `listen(extremos)` varios, `poll(ms)`
  espera un rato y `drain()` lee lo que ya llegó. Un mensaje sin callback de su tipo es un `panic` que
  dice el tipo. Todo viaja como JSON sobre memoria compartida.
- **`Thread` pasa de `std.lang` a `std.task`** (`import std.task { Thread }`), porque necesita `Channel`.
- **`run(padre: Channel in self)`**: `in self` hace falta para que los callbacks que la tarea guarda en sus
  canales puedan usar `padre`.
- **`Library`**: `Library.open(ruta)` y `lib.bind(Interfaz)` (en lugar de `Iface.of(lib)`).
- **`is` sobre una tabla**: un entero cuenta como un tipo entero en el que cabe; un patrón float toma
  solo floats de ese tamaño (para que un `switch` distinga enteros de decimales).
- **`run` no lanza errores**: si una tarea falla, quien la lanzó se entera por `onClose` o por `join()`.
- **Vidas de callbacks de C**: sin `in`, vive solo durante la llamada; `in default`, todo el programa;
  `in param` y `in result`, lo que vive ese parámetro o el resultado; `in x.campo`, lo que vive `x`.
- **Carga de librerías**: `native interface X "h.h" from "nombre"` o `from file "ruta"` (relativa a la
  carpeta del programa) se carga antes de `main`; `optional native interface` no falla si falta, y `X.loaded` dice
  si se cargó. Sin `from`, se enlaza estático. Las librerías nunca se descargan.
- **`[static]`** en el toml: `libraries`, `sources` e `include`.
- **`in byte[N]`** se mantiene (se entendió de "dejemos `in` como está").

## 3. No adoptado

- Palabra `hidden` para no serializar; `JsonValue`; `context` y `= cb` para callbacks; palabra `plugin`;
  `catch` al final de una llamada.
- Quitar `::`; quitar la conversión de lambda a interfaz.
- Leer entradas de `Table` solo con corchetes; limitar `Table` a datos.
- `as T ?? valor` obligatorio.
- Clases `synchronized` compartidas entre procesos. (Se retomó en la revisión: ver §6.)
- Exigir que las tareas vivan en su propio módulo.
- Deducir dónde nace un valor; `in` sobre una lista u objeto; `in` en bloques.
- Quitar los operadores definidos por el usuario.
- (2026-12-08) Árbol de memorias con rutas (`in /server/conn`, `/` como raíz, `../`): las memorias se
  reciben por parámetro, y una ruta fija ataría cada función a un lugar del árbol.
- (2026-12-08) Copias congeladas para hilos (`| frozen`, `in rom`, `.snapshot()`) y quitar las clases
  sincronizadas apoyándose en ellas: el lenguaje quedaría igual o más grande, y las colas y pools serían
  más lentos. Los hilos siguen como en la v1.
- (2026-12-08) Variables `{os}` / `{arch}` en las rutas del toml: no hay estándar de cómo cada librería
  nombra sus archivos; se usan secciones por sistema y arquitectura.

## 4. Pendiente

- Deducir el tipo en `let`.
- `main` sin `return 0`.
- La sangría del texto crudo multilínea.
- Qué hacer ante un bloqueo mutuo por colas llenas.
- Entregar una memoria entera a otra tarea sin copiarla (datos grandes, juegos).
- Quitar los restos del nombre `Any` en el código del compilador y del runtime: `runtime/any.c` → `table.c`,
  `LarAny` → `LarValue` y `lar_any_*` → `lar_value_*` (es un valor de una tabla, no la tabla: `LarTable` ya
  existe) y `T_ANY` → `T_TABLE`. Unas 250 sustituciones mecánicas, más los scripts del depurador
  (`tools/debuggers`) y la parte de depuración de los manuales.

## Plan futuro: placas y microcontroladores

Larimar para placas (Arduino con ARM, ESP32, Raspberry Pi Pico), después de la versión 2:

- **Un modo freestanding:** sin `malloc` (las regiones salen de una memoria fija reservada al compilar),
  sin std salvo lo que no depende del sistema (textos, números, JSON), y un `panic` configurable
  (detenerse y parpadear un LED, o reiniciar).
- **Interfaces nativas al hardware:** las funciones de C de Arduino (`pinMode`, `digitalWrite`,
  `delay`) se declaran directo; lo de C++ (`Serial`) necesita una capa pequeña en C.
- **Primero ESP32 o Pico:** su entorno trae `malloc` (y en el ESP32, pthreads), así que el primer paso es
  compilar con su compilador y medir cuánto ocupa un programa. El Arduino Uno clásico (2 KB de RAM, 8 bits)
  queda para el final, si cabe.
- **Integración con las herramientas de siempre** (arduino-cli o PlatformIO): `larimarc` genera el C y
  ellas compilan y suben a la placa.

## 5. Estado de la rama `v2`

Hecho, con pruebas (la suite completa pasa y el compilador se compila a sí mismo):

- Lambdas de una expresión, y de un parámetro sin paréntesis (`x -> ...`); `as` convierte e `is` pregunta.
- `Any` se llama `Table`. Funciones estáticas fuera del tipo.
- Hilos como en v1: `Task` y `Thread` en `std.lang`, `synchronized class`, `wait until`, `thread safe` y
  `ThreadPool`. Se quitaron las tareas en procesos (`std.task`, `Channel`, `ProcessPool`, la serialización
  deducida), `std.os.rpc`, la memoria compartida, `UnsafeTask`, `LibraryLoader`, `Memory.compact` y el
  búfer `in byte[N]`. `Process` corre otros programas.
- `std.net`: `TcpHandler` y `UdpHandler`, un handler por hilo (`handler` en `TcpServer` y `UdpServer`).
- Listas: `remove(i)`, `swapRemove(i)`, `swap(i, j)` y `last`.
- C solo por interfaces nativas (con `from`, `optional`, archivos `.c` y cuerpos de C); las funciones de un
  módulo de un sistema (`std.time.posix`) son de ese sistema, también las escritas en Larimar.
- `larimar.toml` opcional; `[static]`; bibliotecas por carpeta o desde git (`url` y `tag`, con
  `larimar.lock`).
- Especificación 2.0, manuales, README, CHANGELOG, guía de bibliotecas y documentos del compilador.

Sin hacer:

- `Table` a std; `Unsafe` y mover a Larimar el resto del C (el de std que queda es de procesos, sockets y
  TLS, y cambiarlo pide probar en Windows y macOS).
- `Json.decode` a una clase; las vidas `in` de callbacks de C y `released by f(args)`; `is` con interfaces
  y convertir una interfaz a la que extiende.
- `docs/manual.html` e `index.html` (este todavía describe v1).

---

## 6. Revisión de la versión 2

Lo que salió de revisar la rama `v2` funcionando. Lo implementado está en «Revisado al implementar».

### Aprobado en la revisión

- **Vuelta a los hilos de v1 (decidido después de las fases 1 y 2, y por encima de lo que sigue):**
  - **Las tareas ya no corren en otros procesos.** Los procesos no son más rápidos que los hilos (en
    Larimar los hilos corren en paralelo de verdad), y el aislamiento que dan es para casos estrechos que
    ya cubre `Process { program }`. Todo para respetar el **lenguaje pequeño**.
  - **`Process` queda para correr programas del sistema**, como ya lo hace; no recibe una `Task`.
  - **Se quitan:** `Process { task }`, `ProcessPool`, `SharedTask`, `Channel`, la serialización que
    deduce el compilador (`std.task.data`), el servidor de tareas de la copia y la memoria compartida
    para tareas (`std.os.process.shared`, si nada más la usa). **`in shared heap` no se hace**: sin
    procesos que compartan estado no hace falta.
  - **Los hilos vuelven al modelo de v1:** `Thread` y su interfaz en `std.lang` (sin import),
    `Thread { run: ... }` con `start()` y `join()`; un lambda es una tarea. Se mantienen
    `synchronized class` (el candado son sus métodos), `wait until`, `thread safe` y `ThreadPool`.
  - **`Runnable` se llama `Task`:** `public interface Task { function run(): void; }`. El campo de
    `Thread` sigue siendo `run`. Un programa con una clase propia `Task` la tapa (compila igual).
  - Lo implementado en las fases 1 y 2 para procesos se descarta.
  - **Implementado.** El compilador perdió la serialización deducida, la revisión de campos de las
    tareas y los callbacks por tipo de los canales (unas 560 líneas); std perdió `std.task`, los streams
    de memoria compartida y el servidor de tareas. Medido aquí: arrancar y esperar un hilo vacío, unos
    55 µs; una tarea en un `ThreadPool` ya arrancado, alrededor de 1 µs.
- **C a Larimar, con una interfaz `Unsafe` mínima (decidido):**
  - **`Unsafe`** es una interfaz nativa de std, solo importable desde std: reservar y liberar
    (`malloc`, `free`), copiar y llenar bytes, leer y escribir números en un puntero, desplazarlo. Lo
    que depende de opciones de compilación (AddressSanitizer, el candado con hilos) queda como cuerpos
    de C de una línea dentro de ella. Cada uso lleva un comentario de por qué es seguro.
  - **El compilador comprueba "no reserva memoria"** en las funciones que lo declaran, recorriendo su
    cuerpo y lo que llaman (como con las globales que alcanza un hilo): lo necesitan el allocator y el
    tramo después de `fork`.
  - **Se mueve C a Larimar, de menos a más riesgo:** el mapa de `clone()`; `panic` y los métodos de
    texto; el pegamento de std (tiempo, sockets, TLS, procesos); el allocator de las memorias al final,
    en una rama, medido antes y después, y se vuelve atrás si pierde velocidad. Lo que lee la forma de
    los objetos (`class.c`) lo escribe el compilador.
  - No achica el compilador (medido: lo que existe solo para el C de std son unas 240 líneas); lo que
    gana es tener el núcleo en Larimar, con tipos, y el C de verdad en pocas funciones de una línea.
- **Bytes crudos en `std.memory` (implementado; posiciones `int32`, como los largos):** `Memory.sizeof(T)`, `Memory.read(bloque, at)` (el tipo
  sale del esperado, como `[]`) y `Memory.write(bloque, at, valor)`, solo para tipos planos (números,
  `bool`, structs y `T[N]` de ellos) y con los límites comprobados. Para los datos de un programa ya
  basta una lista de structs, que guarda los structs contiguos y se modifica en su lugar.
  **`Memory.copy` no se hace** mientras no haga falta: no es `clone()` (que copia valores a otra memoria),
  sino copiar bytes tal cual entre bloques, y con `read`/`write` se puede hacer valor por valor.
- **Descartado:** sacar de la lambda las capturas grandes (una lambda vive poco, y su memoria se libera
  con su región).
- **Descartado:** la memoria congelada (`freeze m`).
- **`xs.remove(i)` en arreglos y listas (decidido):** saca el elemento de esa posición y lo devuelve; los
  siguientes se corren un lugar (un `memmove`), así que el orden se mantiene. Solo por posición, para no
  tener la ambigüedad de Java con `remove(3)` en una lista de números; por valor ya está `filter`. No se
  usan marcas de borrado como en `Table`: en una lista se busca por posición, y con marcas `xs[i]` dejaría
  de ser inmediato.
- **`xs.last` en arreglos y listas (implementado):** el último elemento, como propiedad (igual
  que `length`), de solo lectura; en una lista vacía, un panic, como `xs[i]` fuera de rango y `pop()`. Con
  `pop()` (sacar el último) y `remove(i)` (sacar por posición) son las formas de leer y quitar.
- **`xs.swapRemove(i)` y `xs.swap(i, j)` (implementados):** sacar por posición con el último en su
  lugar (el `swap_remove` de Rust: más rápido, cambia el orden), e intercambiar dos elementos.
- **`Table` pasa a std (decidido):** deja de ser parte del lenguaje y queda como un tipo de la biblioteca
  estándar.
- **Un handler por hilo en `TcpServer` (decidido):** la interfaz `TcpHandler { function handle(c:
  Connection): void; }` en `std.net`, y el campo `handler: () -> TcpHandler` de `TcpServer`: una función
  que el servidor llama una vez por cada hilo de trabajo, y cada hilo se queda con el suyo. Así un
  framework (repo aparte, al estilo Javalin y servlets) tiene su `HttpHandler implements TcpHandler` por
  hilo, sin candados; lo compartido va en clases sincronizadas. `Handler` a secas queda para el framework
  (lo que atiende una petición).
- **Arreglos anidados, documentados:** el tipo se lee de izquierda a derecha (`int32[3][4]` son 4 filas
  de 3, al revés que en C); en el spec (literales de arreglo) y en los manuales, capítulo 15.
- **Descartado:** una `Queue` en std. Sin genéricos no puede servir para cualquier tipo; el patrón
  (clase sincronizada con `wait until`) es corto y va como ejemplo en el manual.

- **Rendimiento:** la versión 2 es más lenta que la 1 con procesos (medido en la misma máquina: arrancar un
  proceso 6,8 ms → 25,8 ms; una tarea pequeña en el pool 65–97 µs → 462–483 µs). La meta no es volver a
  los números de v1 sino **mejorarlos**.
- **`Task` sin `padre`:** `override function run(): void`, sin parámetro ni `in self`. La tarea **va y
  vuelve**: al arrancar viaja copiada y en `join()` sus campos se copian de vuelta al objeto original.
  Quien necesita hablar mientras la tarea corre le pone un campo `Channel`.
- **Se mantienen las `synchronized class`.** Creadas en memoria normal las comparten los hilos; creadas en
  memoria compartida también los procesos.
- **Memoria compartida con la forma actual de las memorias:**
  - se declara con `let m: byte[*] = [] in shared heap;` (como `in heap`, y también `byte[N]`);
  - un valor se crea en ella con `in shared m` (la palabra `shared` es obligatoria ahí, para que se vea);
  - sirve **solo para compartir estado**: un proceso no está obligado a usar memoria compartida; dentro de
    él, su memoria propia sigue siendo privada.
- **Sin bloques de candado** (`with`, `in m { }`): el candado es el de los métodos de la clase
  sincronizada, como hoy.
- **Una sola forma de poner C: `native interface`.** Se eliminan `ccode` y `cinclude` del lenguaje: el
  encabezado va en la interfaz, el C auxiliar de std pasa a archivos `.c` cargados con `from file`, y las
  funciones con cuerpo en C siguen en su interfaz. La regla `no-c-outside-std` desaparece.

- **Más simplificaciones aprobadas:**
  - una interfaz se implementa con una clase, o con un lambda si tiene un solo método: se quita el
    literal de interfaz;
  - un `case` de un `switch` expresión es una sola expresión: se quitan `yield` y sus bloques;
  - el código por sistema operativo va solo en módulos por sistema: se quitan las clases de un sistema;
  - se quitan el búfer temporal `in byte[N]`, `Memory.compact`, los errores sobre código inofensivo
    (`'in' has no effect`, `can never be a`) y la forma de método de los callbacks de C (un método va en
    un lambda que lo llama; el "this" vuelve en el primer `void*`);
  - los nombres de tipos y funciones aceptan cualquier letra, como las variables (el C los escribe en
    ASCII: `A_u00f1o`).

### Revisado al implementar

- **`in p` entre parámetros se mantiene.** Se aprobó quitarlo creyendo que se usaba unas 5 veces; los
  recorridos del compilador (`allStmts`, `allExprs`, `exprAll`) lo necesitan para juntar nodos en una lista
  sin copiarlos, y sin él no hay otra forma en datos que no viven en `default`.
- **Los errores `can never be null` y `'??' ... can never be null` se mantienen**: no son código
  inofensivo, `null` no es un valor de ese tipo y el C no compilaría.
- **`ccode` y `cinclude` se quitaron, y el código por sistema va en módulos.** `from file` carga una
  biblioteca compilada, no C fuente, así que el C propio no va por ahí: una interfaz nativa nombra sus
  archivos `.c` entre sus cabeceras (`"posix.c"`, junto al módulo; el compilador lo copia al programa) y
  puede escribir funciones con cuerpo de C, también en un programa. La biblioteca estándar pasó de clases
  de un sistema (`implements UnixPlatform`, con `cinclude`, `ccode` y `native function T.f() { C }`) a
  interfaces nativas en módulos de un sistema: el sistema lo dice el último nombre del módulo (`posix`,
  `linux`, `macos`, `windows`). Un `.c` más estrecho que su módulo (los nombres de OpenSSL de Linux y de
  macOS) lo dice con `#if`. El runtime pasó a archivos `.c`. Windows y macOS no se pudieron compilar
  aquí: se comparó el C que genera el compilador para esos sistemas (`--target`) con el de antes (las
  mismas cabeceras y las mismas funciones de C).
- **La regla `no-c-outside-std` se mantiene, más corta**: las declaraciones `native` sueltas al principio
  de un módulo (`native function`, `native type`, `native const`) siguen siendo solo de la biblioteca
  estándar; un programa usa una interfaz nativa.

- **Esperar sin sondeo (fase 1):** `join()` y `wait()` ya no duermen 1 ms por vuelta: giran un poco y
  luego duermen cada vez más (`pause`). Medido aquí: arrancar y esperar un proceso vacío 26 ms → 6,7 ms
  (v1: 6,8 ms).
- **`Task` sin `padre` y canal que cambia de extremo (fase 2):** `run()` sin parámetros; la tarea va y
  vuelve; un `Channel` en un campo cruza como el otro extremo; `Channel.pair()`, `ChannelPair` y
  `channel()` se fueron. Al implementarlo:
  - **en un hilo, una `Task` también va como copia** (no el mismo objeto): si el hilo cambiara los campos
    del objeto de quien lo lanzó, crearía valores en una memoria que ese otro hilo está usando (las
    memorias, salvo la por defecto, son de un hilo). La copia vive en la memoria del hilo y vuelve en
    `join()`, igual que de un proceso. Una lambda o una `SharedTask` corre tal cual;
  - **vuelven solo los campos que cambiaron** (se compara con lo que llegó): sumar 2 millones de números
    en 80 partes con procesos 498 ms → 360 ms;
  - medido aquí con procesos: 2.000 tareas pequeñas en un pool de 4, 1.044 ms (v2 antes) → 45 ms
    (v1: 141–161 ms); cada tarea con el pool ya arrancado, 487 µs → 21 µs (v1: 65–97 µs).

### Propuesto, sin confirmar

> Sin efecto tras «Vuelta a los hilos de v1»: estas propuestas eran para tareas en procesos y memoria
> compartida.

- **Una sola regla para lo que cruza a otra tarea:** se copia, salvo los canales y los objetos
  sincronizados, que se comparten (para un proceso, el objeto debe estar en memoria compartida). Con eso
  se irían `SharedTask` y `thread safe`: el manejador del servidor viaja como campo de una tarea y se
  copia a cada hilo. Lo que viaja no puede modificar lo que capturó (sería su copia): eso es un error.
- **Lo que entra y sale de un método sincronizado se copia**, en lugar de las reglas actuales sobre sus
  parámetros, lo que devuelve y sus campos.
- **En memoria compartida solo se crean objetos de clases sincronizadas** (lo que guardan en sus campos
  nace ahí solo); nada de funciones en sus campos (sus direcciones cambian entre procesos). Si un proceso
  muere a mitad de un método, el objeto queda marcado como dañado y la próxima llamada es un `panic`.
- **Sin memoria compartida por defecto** (`in shared` sin nombre): cada estado compartido se declara con
  su nombre y su candado. Si hiciera falta, por simetría sería `in shared default`.

### Meta: el compilador, al menos 5.000 líneas menos

Quitando reglas innecesarias (y con ellas sus pruebas), no funciones. Candidatas, sin medir regla por
regla todavía (estimado entre 1.500 y 2.500 líneas, no llega solo):

1. Las reglas de hilos y clases sincronizadas que reemplaza la regla única de arriba.
2. `Memory.compact` (ya aprobado en §1; el LSP es lo que lo frena).
3. `in p` entre parámetros (se usa unas 5 veces): quedarían `in self` y `in default`.
4. Una sola forma de callback de C (un lambda, con su "this" en el `void*` que C devuelve).
5. Errores sobre código inofensivo (`'in' has no effect`, `can never be null`, `can never be a`).
6. `ccode` y `cinclude` (aprobado arriba).
7. El búfer temporal `in byte[N]` (se usa 5 veces): es más una función que una regla; sin decidir.

La otra fuente grande sería sacar del compilador el soporte para editores (2.025 líneas) y el depurador
(1.490) a un programa de herramientas aparte; sin decidir.
