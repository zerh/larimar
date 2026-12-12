/*
 * runtime.string_methods: the methods of String written in C.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

/* ---- runtime: String methods ------------------------------------------ */

/* Cuts (substring, trim, split) are views: they share the bytes of the original text.
   Everything the runtime creates ends with a 0 byte, so the byte after a view can always be read. */

/* A NUL-terminated copy for C, only when the text is a view that does not end there. */
static inline const char* lar_text_to_c(LarString s, LarMemory* tmp, int line) {
    if (s.ptr[s.len] == 0) return s.ptr;
    return lar_string_clone(s, tmp, line).ptr;
}

static inline uint8_t lar_string_byte(LarString s, int64_t i, int line) { return (uint8_t)s.ptr[lar_index(i, s.len, line)]; }

static inline int32_t lar_string_find(LarString s, LarString t, int64_t from) {
    if (from < 0) from = 0;
    if (from > s.len) return -1;
    if (t.len == 0) return (int32_t)from;
    const char* p = s.ptr + from;
    const char* end = s.ptr + s.len - t.len + 1;          /* one past the last place t can start */
    while (p < end) {                                      /* its first byte with memchr, then the rest */
        const char* q = (const char*)memchr(p, (unsigned char)t.ptr[0], (size_t)(end - p));
        if (!q) return -1;
        if (memcmp(q + 1, t.ptr + 1, (size_t)(t.len - 1)) == 0) return (int32_t)(q - s.ptr);
        p = q + 1;
    }
    return -1;
}

static inline LarString lar_string_sub(LarString s, int64_t from, int64_t to, int line) {
    if (from < 0 || to > s.len || from > to) {
        char msg[128];
        snprintf(msg, sizeof msg, "substring(%lld, %lld) is out of range (length %d)", (long long)from, (long long)to, (int)s.len);
        lar_panic(msg, line);
    }
    return lar_string(s.ptr + from, (int32_t)(to - from));
}

static inline int32_t lar_string_cmp(LarString a, LarString b) {
    int32_t n = a.len < b.len ? a.len : b.len;
    int c = memcmp(a.ptr, b.ptr, (size_t)n);
    if (c != 0) return c < 0 ? -1 : 1;
    return a.len == b.len ? 0 : a.len < b.len ? -1 : 1;
}

static inline LarString lar_string_join(const LarString* items, int32_t n, LarString sep, LarMemory* m, int line) {
    LarTextBuilder sb = lar_text_builder_mem(m, line);
    for (int32_t i = 0; i < n; i++) {
        if (i > 0) lar_text_builder_str(&sb, sep);
        lar_text_builder_str(&sb, items[i]);
    }
    return lar_text_builder_finish(&sb);
}
