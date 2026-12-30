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

/* A function with a place of its own on the stack, whatever the optimizer does. */
#if defined(__GNUC__) || defined(__clang__)
#define LAR_NOINLINE __attribute__((noinline))
#else
#define LAR_NOINLINE
#endif

/* Where a variable is on the stack. AddressSanitizer may keep the variables of a function outside of it
 * (detect_stack_use_after_return), and says the place of the function they are of. */
#ifdef LAR_ASAN
void* __asan_get_current_fake_stack(void);
void* __asan_addr_is_in_fake_stack(void* fakeStack, void* addr, void** begin, void** end);
static char* lar_guard_place(void* p) {
    void* fake = __asan_get_current_fake_stack();
    void* real = fake ? __asan_addr_is_in_fake_stack(fake, p, NULL, NULL) : NULL;
    return (char*)(real ? real : p);
}
#else
static char* lar_guard_place(void* p) { return (char*)p; }
#endif

/* A panic in a guarded call, before it goes back to the guard: the synchronized objects the call took are
 * let go, the lock of the default memory too, and the memories of the call (the ones with blocks whose
 * place is on the stack between the panic and the guard) are freed, with their finalizers. It is never
 * inlined: `here` has to be below every variable of the function that panicked, and the C compiler puts
 * the ones of one function in any order. */
static LAR_NOINLINE void lar_guard_unwind_now(LarGuard* g) {
    char mark;
    char* here = lar_guard_place(&mark);
    char* top = lar_guard_place(g->top);
    lar_guard_let_go(g->syncs);
    for (;;) {                                  /* again from the start: a finalizer may free others */
        LarMemory* m = lar_listed;
        while (m && !(lar_guard_place(m) > here && lar_guard_place(m) < top)) m = m->listNext;
        if (!m) break;
        lar_memory_free(m);
    }
}

/* Calls run with data: a panic in it ends the call, not the program; 1 if it panicked, 0 if it returned.
 * `run` is called through a volatile, so it is not inlined here: its variables have to be below `top`. */
static LAR_NOINLINE int32_t lar_guarded(void (*run)(void*), void* data) {
    void (*volatile call)(void*) = run;
    if (!LAR_GUARDS_ON) {                       /* tcc with threads: a panic ends the program */
        call(data);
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
        call(data);
        lar_guard = g.outer;
        return 0;
    }
    lar_guard = g.outer;
    return 1;
}
