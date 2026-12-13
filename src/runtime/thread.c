/*
 * runtime.thread: Thread and synchronized objects.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

/* ---- runtime: Thread and synchronized objects ------------------------- */

typedef struct LarThread {
    LarThreadHandle handle;
    void (*fn)(void*);
    void* arg;
    int32_t state;      /* 0 created, 1 running, 2 joined */
} LarThread;

#ifdef _WIN32
static inline DWORD WINAPI lar_thread_main(LPVOID p) { LarThread* t = (LarThread*)p; t->fn(t->arg); return 0; }
#else
static inline void* lar_thread_main(void* p) { LarThread* t = (LarThread*)p; t->fn(t->arg); return NULL; }
#endif

static inline void lar_thread_join(LarThread* t) {
    if (t->state != 1) return;
#ifdef _WIN32
    WaitForSingleObject(t->handle, INFINITE);
    CloseHandle(t->handle);
#else
    pthread_join(t->handle, NULL);
#endif
    t->state = 2;
}

static inline void lar_thread_final(void* p) { lar_thread_join((LarThread*)p); }

/* The stack of a thread: 0 is the size of the system; one under the minimum of the system is raised to it,
 * and the size is rounded up to whole pages. */
#if defined(_WIN32) && !defined(STACK_SIZE_PARAM_IS_A_RESERVATION)
#define STACK_SIZE_PARAM_IS_A_RESERVATION 0x00010000
#endif
static inline size_t lar_thread_stack(int64_t size) {
    if (size <= 0) return 0;
#ifdef _WIN32
    int64_t page = 64 * 1024;                          /* Windows reserves stacks in 64 KB steps */
#else
    int64_t page = (int64_t)sysconf(_SC_PAGESIZE);
    if (page <= 0) page = 4096;
#ifdef PTHREAD_STACK_MIN
    if (size < (int64_t)PTHREAD_STACK_MIN) size = (int64_t)PTHREAD_STACK_MIN;
#endif
#endif
    return (size_t)((size + page - 1) / page * page);
}

/* The thread is waited for before the memory of its Thread object is freed. */
static inline void lar_thread_start(LarThread* t, LarMemory* mem, void (*fn)(void*), void* arg, int64_t stack, int line) {
    if (t->state != 0) lar_panic("this thread was already started", line);
    t->fn = fn;
    t->arg = arg;
    size_t size = lar_thread_stack(stack);
#ifdef _WIN32
    t->handle = CreateThread(NULL, size, lar_thread_main, t, size ? STACK_SIZE_PARAM_IS_A_RESERVATION : 0, NULL);
    if (t->handle == NULL) lar_panic("the system could not create a thread", line);
#else
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    if (size) pthread_attr_setstacksize(&attr, size);
    int failed = pthread_create(&t->handle, &attr, lar_thread_main, t);
    pthread_attr_destroy(&attr);
    if (failed) lar_panic(size ? "the system could not create a thread with that stackSize" : "the system could not create a thread", line);
#endif
    t->state = 1;
    lar_memory_on_free(mem, lar_thread_final, t, line);
}

/* A synchronized object: a recursive lock, a condition, and its own memory for its fields. */
typedef struct LarSync {
    LarMutex m;
    LarCondition c;
    int32_t depth;
    int32_t waiting;            /* threads in lar_sync_wait (wait until) */
    LarMemory own;
} LarSync;

static inline void lar_sync_final(void* p) {
    LarSync* s = (LarSync*)p;
    lar_memory_free(&s->own);
    lar_condition_destroy(&s->c);
    lar_mutex_destroy(&s->m);
}

static inline LarSync* lar_sync_new(LarMemory* mem, int line) {
    LarSync* s = (LarSync*)lar_memory_alloc(mem, sizeof(LarSync), line);
    lar_mutex_init(&s->m);
    lar_condition_init(&s->c);
    s->depth = 0;
    s->waiting = 0;
    s->own = lar_memory_growable();
    lar_memory_on_free(mem, lar_sync_final, s, line);
    return s;
}

#ifdef LAR_GUARDS
#define LAR_SYNCS_KEPT 64
static _Thread_local LarSync* lar_syncs[LAR_SYNCS_KEPT];   /* the synchronized objects this thread holds */
static _Thread_local int32_t lar_syncs_count = 0;
#endif

static inline void lar_sync_lock(LarSync* s) {
    lar_mutex_lock(&s->m);
    s->depth++;
#ifdef LAR_GUARDS
    if (lar_syncs_count < LAR_SYNCS_KEPT) lar_syncs[lar_syncs_count] = s;
    lar_syncs_count++;
#endif
}
/* Leaving the last method of the object: whoever waits (wait until) looks at its condition again. */
static inline void lar_sync_unlock(LarSync* s) {
#ifdef LAR_GUARDS
    lar_syncs_count--;
#endif
    s->depth--;
    if (s->depth == 0 && s->waiting > 0) lar_condition_broadcast(&s->c);
    lar_mutex_unlock(&s->m);
}

/* wait until: releases the lock completely while waiting (the others it held may have changed the
 * object: they look again too), and takes it back as it was. Called from the method itself (depth 1), it
 * has changed nothing yet: nobody needs to look again. */
static inline void lar_sync_wait(LarSync* s) {
    int32_t d = s->depth;
    if (d > 1 && s->waiting > 0) lar_condition_broadcast(&s->c);
    for (int32_t i = 1; i < d; i++) lar_mutex_unlock(&s->m);
    s->depth = 0;
    s->waiting++;
    lar_condition_wait(&s->c, &s->m);
    s->waiting--;
    for (int32_t i = 1; i < d; i++) lar_mutex_lock(&s->m);
    s->depth = d;
}

#ifdef LAR_GUARDS
/* A panic in a guarded call, before it goes back to the guard: the synchronized objects the call took are
 * let go, the lock of the default memory too, and the memories of the call (the ones with blocks whose
 * place is on the stack between the panic and the guard) are freed, with their finalizers. */
static void lar_guard_unwind(LarGuard* g, char* here) {
    while (lar_syncs_count > g->syncs) {
        lar_syncs_count--;
        if (lar_syncs_count < LAR_SYNCS_KEPT) {
            LarSync* s = lar_syncs[lar_syncs_count];
            s->depth--;
            lar_mutex_unlock(&s->m);
        }
    }
    if (lar_shared_held > 0) lar_shared_unlock();
    for (;;) {                                  /* again from the start: a finalizer may free others */
        LarMemory* m = lar_listed;
        while (m && !((char*)m > here && (char*)m < g->top)) m = m->listNext;
        if (!m) break;
        lar_memory_free(m);
    }
}

/* Calls run(data); a panic in it ends the call, not the program: 1 if it panicked, 0 if it returned. */
static int32_t lar_guarded(void (*run)(void*), void* data) {
    LarGuard g;
    char top;
    g.top = &top;
    g.syncs = lar_syncs_count;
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
#else
static int32_t lar_guarded(void (*run)(void*), void* data) {
    run(data);
    return 0;
}
#endif
#endif
