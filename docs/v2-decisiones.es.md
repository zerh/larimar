# Larimar 2: decisiones

Lo que cambia en la versión 2 del lenguaje, separado según quién lo decidió. Sirve para revisar la
versión 2 antes de darla por buena.

- **Aprobado**: lo decidió el autor del lenguaje.
- **Detalle de implementación**: hacía falta para implementar algo aprobado y no se discutió, o se
  propuso sin confirmar. Se implementó así para poder revisarlo funcionando; puede cambiar.
- **No adoptado**: se discutió y se descartó.
- **Pendiente**: se discutió sin decidir; la versión 2 no lo incluye.

La meta de la versión 2: **una forma para cada cosa, reglas claras, sin excepciones raras.**

---

## 1. Aprobado

### Comunicación entre hilos y procesos

- Hay **una sola forma** de comunicar procesos: mensajes con tipo por un `Channel`, recibidos con
  callbacks (`canal.on(Tipo, cb)`). Una petición con respuesta es un patrón (con un id), no otro mecanismo.
- **`Task` es una sola interfaz para hilos y procesos** (`Thread` y `Process` reciben la misma):
  1. `Task { function run(padre: Channel): void; }`; un lambda también es una tarea.
  2. Al arrancar, la tarea se lleva sus datos: se copian, y quien la creó ya no los usa.
  3. Sus campos son datos y extremos de canal; el compilador lo revisa en la clase.
  4. Las globales que nunca cambian se leen desde cualquier tarea; una tarea no modifica globales.
- **Híbrido: `SharedTask`**, una interfaz aparte que corre solo en hilos y puede además llevar objetos
  `synchronized` (compartidos, no copiados). `synchronized class` y `wait until` se quedan para eso.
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
- **`in` se queda como está** (sin deducción automática de dónde nace un valor, sin `in` en bloques).
- **Los errores de vida útil dicen exactamente qué escribir** (créalo dentro del `push`, `in m`,
  `clone()`).

### Proyectos

- **`larimar.toml` es opcional.** Sin él: el nombre es el de la carpeta y el archivo principal es
  `src/<nombre>.lar`. Programa o biblioteca se deduce: con `function main()` es un programa. `version`
  se elimina. El toml aparece solo para `[dependencies]`, C enlazado estático y flags de C.

---

## 2. Detalles de implementación (a revisar)

- **Canales**: `Channel.pair()` da `first` y `second`; un extremo tiene un solo dueño (usarlo después de
  entregarlo es un `panic`); `send(v)`, `on(Tipo, cb)`, `onClose(cb)`; **`listen()` es una función
  suelta** que atiende todos los canales con callbacks de quien la llama y termina cuando se cierran.
  Un mensaje sin callback de su tipo es un `panic` que dice el tipo.
- **`run` no lanza errores**: si una tarea falla, quien la lanzó se entera por `onClose` o por `join()`.
- **Vidas de callbacks de C**: sin `in`, vive solo durante la llamada; `in default`, todo el programa;
  `in param` y `in result`, lo que vive ese parámetro o el resultado; `in x.campo`, lo que vive `x`.
- **Carga de librerías**: `native interface X "h.h" from "nombre"` o `from file "ruta"` (relativa al
  ejecutable) se carga antes de `main`; `optional native interface` no falla si falta, y `X.loaded` dice
  si se cargó. Sin `from`, se enlaza estático. Las librerías nunca se descargan.
- **`[static]`** en el toml: `libraries`, `sources` e `include`.
- **Convertir a una clase sin genéricos**: la decodificación toma el tipo de la variable que recibe el
  resultado (como `map`): `let p: Propiedad = Json.decode(texto);`.
- **`in byte[N]`** se mantiene (se entendió de "dejemos `in` como está").

## 3. No adoptado

- Palabra `hidden` para no serializar; `JsonValue`; `context` y `= cb` para callbacks; palabra `plugin`;
  `catch` al final de una llamada.
- Quitar `::`; quitar la conversión de lambda a interfaz.
- Leer entradas de `Table` solo con corchetes; limitar `Table` a datos.
- `as T ?? valor` obligatorio.
- Clases `synchronized` compartidas entre procesos.
- Exigir que las tareas vivan en su propio módulo.
- Deducir dónde nace un valor; `in` sobre una lista u objeto; `in` en bloques.
- Quitar los operadores definidos por el usuario.

## 4. Pendiente

- Deducir el tipo en `let`.
- `main` sin `return 0`.
- La sangría del texto crudo multilínea.
- Qué hacer ante un bloqueo mutuo por colas llenas.
- Entregar una memoria entera a otra tarea sin copiarla (datos grandes, juegos).
