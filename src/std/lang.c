/* The C of std.lang: copied into the program by its native interface. */

/* Reading a float needs C's strtod. */
#include <stdlib.h>

/* StringBuilder: text built piece by piece in the memory of the builder; toString() is a view of it. It is
   the runtime's text builder, so the compiler can write sb.add("a ${x}") straight into it. */
typedef LarTextBuilder TextBuf;

/* ByteText: a String built from bytes, of a size known first (it grows if it has to) */
typedef struct { LarMemory* mem; char* bytes; int32_t length; int32_t capacity; } ByteText;

/* Guarded calls (panicked, std.lang): a panic in one ends the call, not the program (runtime.panic). */
#ifdef LAR_THREADS
static int32_t lar_guard_syncs(void) { return lar_syncs_count; }
/* lets go of the synchronized objects taken after `syncs`, and of the lock of the default memory */
static void lar_guard_let_go(int32_t syncs) {
    while (lar_syncs_count > syncs) {
        lar_syncs_count--;
        if (lar_syncs_count < LAR_SYNCS_KEPT) lar_sync_let_go(lar_syncs[lar_syncs_count]);
    }
    if (lar_shared_held > 0) lar_shared_unlock();
}
#else
static int32_t lar_guard_syncs(void) { return 0; }
static void lar_guard_let_go(int32_t syncs) { (void)syncs; }
#endif

/* A panic in a guarded call, before it goes back to the guard: the synchronized objects the call took are
 * let go, the lock of the default memory too, and the memories of the call (the ones with blocks whose
 * place is on the stack between the panic and the guard) are freed, with their finalizers. */
static void lar_guard_unwind_now(LarGuard* g, char* here) {
    lar_guard_let_go(g->syncs);
    for (;;) {                                  /* again from the start: a finalizer may free others */
        LarMemory* m = lar_listed;
        while (m && !((char*)m > here && (char*)m < g->top)) m = m->listNext;
        if (!m) break;
        lar_memory_free(m);
    }
}

/* Calls run with data: a panic in it ends the call, not the program; 1 if it panicked, 0 if it returned. */
static int32_t lar_guarded(void (*run)(void*), void* data) {
    if (!LAR_GUARDS_ON) {                       /* tcc with threads: a panic ends the program */
        run(data);
        return 0;
    }
    lar_guard_unwind = lar_guard_unwind_now;    /* lar_panic calls it */
    LarGuard g;
    char top;
    g.top = &top;
    g.syncs = lar_guard_syncs();
    g.outer = lar_guard;
    lar_guard = &g;
    if (setjmp(g.back) == 0) {
        run(data);
        lar_guard = g.outer;
        return 0;
    }
    lar_guard = g.outer;
    return 1;
}
