/*
 * runtime.panic: panics: the message, the line, the exit code.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

/* ---- runtime: panics -------------------------------------------------- */

#if 1   /* one paragraph with the guards (runtime pruning): setjmp.h comes with what uses it */
#include <setjmp.h>
/* Where a panic goes back to in a guarded call (lar_guarded, runtime.thread): the stack above `top` is the
 * guard's caller's; what the guarded call made lies below it. */
typedef struct LarGuard {
    jmp_buf back;
    char* top;
    int32_t syncs;              /* synchronized objects this thread held when it entered */
    struct LarGuard* outer;
} LarGuard;
static LAR_TLS LarGuard* lar_guard = NULL;
/* what a panic does before it goes back: set by lar_guarded (std/lang.c) */
static void (*lar_guard_unwind)(LarGuard* g, char* here) = NULL;
#endif

static inline void lar_panic(const char* msg, int line) {
    fflush(stdout);
#ifdef LAR_FILES
    static const char* const files[] = { LAR_FILES };
    if (line > 0) fprintf(stderr, "panic [%s:%d]: %s\n", files[line / 1000000], line % 1000000, msg);
#else
    if (line > 0) fprintf(stderr, "panic [line %d]: %s\n", line, msg);
#endif
    else fprintf(stderr, "panic: %s\n", msg);
    if (LAR_GUARDS_ON && lar_guard != NULL && lar_guard_unwind != NULL) {   /* a guarded call: it ends there */
        LarGuard* g = lar_guard;
        char here;
        lar_guard_unwind(g, &here);
        longjmp(g->back, 1);
    }
    exit(101);
}

static inline int32_t lar_index(int64_t i, int32_t len, int line) {
    if (i < 0 || i >= (int64_t)len) {
        char msg[96];
        snprintf(msg, sizeof msg, "index %lld out of range (length %d)", (long long)i, (int)len);
        lar_panic(msg, line);
    }
    return (int32_t)i;
}

static inline int64_t lar_bytes_at(int64_t at, int64_t size, int64_t length, int line) {
    if (at < 0 || at > length - size) lar_panic("bytes out of range (Memory.read or Memory.write past the end)", line);
    return at;
}

static inline int32_t lar_last(int32_t length, int line) {
    if (length <= 0) lar_panic("last of an empty list", line);
    return length - 1;
}

static inline int32_t lar_pop(int32_t* length, int line) {
    if (*length <= 0) lar_panic("pop() on an empty list", line);
    return --*length;
}
