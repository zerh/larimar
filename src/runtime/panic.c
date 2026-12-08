/*
 * runtime.panic: panics: the message, the line, the exit code.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

/* ---- runtime: panics -------------------------------------------------- */

static inline void lar_panic(const char* msg, int line) {
    fflush(stdout);
#ifdef LAR_FILES
    static const char* const files[] = { LAR_FILES };
    if (line > 0) fprintf(stderr, "panic [%s:%d]: %s\n", files[line / 1000000], line % 1000000, msg);
#else
    if (line > 0) fprintf(stderr, "panic [line %d]: %s\n", line, msg);
#endif
    else fprintf(stderr, "panic: %s\n", msg);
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
