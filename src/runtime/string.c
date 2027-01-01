/*
 * runtime.string: String: texts and their memory.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

/* ---- runtime: strings (immutable, always NUL-terminated) -------------- */

typedef struct LarString { const char* ptr; int32_t len; } LarString;

static inline LarString lar_string(const char* p, int32_t len) {
    LarString s;
    s.ptr = p;
    s.len = len;
    return s;
}

static inline LarString lar_string_of_c(const char* p) {
    return p ? lar_string(p, (int32_t)strlen(p)) : lar_string("", 0);
}

/* panic("...") written in Larimar */
static inline void lar_panic_str(LarString msg, int line) {
    char buf[512];
    int n = msg.len < (int32_t)sizeof buf - 1 ? msg.len : (int32_t)sizeof buf - 1;
    memcpy(buf, msg.ptr, (size_t)n);
    buf[n] = 0;
    lar_panic(buf, line);
}

static inline bool lar_string_eq(LarString a, LarString b) {
    return a.len == b.len && (a.len == 0 || memcmp(a.ptr, b.ptr, (size_t)a.len) == 0);
}

static inline LarString lar_string_clone(LarString s, LarMemory* m, int line) {
    char* p = (char*)lar_memory_alloc(m, (size_t)s.len + 1, line);
    memcpy(p, s.ptr, (size_t)s.len);
    p[s.len] = 0;
    return lar_string(p, s.len);
}

static inline void lar_print(LarString s) { fwrite(s.ptr, 1, (size_t)s.len, stdout); }
static inline void lar_println(LarString s) { lar_print(s); fputc('\n', stdout); }

/* A buffer a StringBuilder gave out (toString) before it grew: kept until the builder's memory is freed. */
typedef struct LarTextOld { struct LarTextOld* next; char* buf; } LarTextOld;

/* String builder used by interpolation, in a memory. A StringBuilder's (own) keeps its text apart, in the C
   heap: while no view of it was given out it grows in place (realloc), with no old copies left behind. */
typedef struct LarTextBuilder {
    LarMemory* mem; char* buf; int32_t len; int32_t cap; int line;
    bool own; bool viewed; LarTextOld* old;
} LarTextBuilder;

static inline LarTextBuilder lar_text_builder_mem(LarMemory* m, int line) {
    LarTextBuilder b;
    memset(&b, 0, sizeof b);
    b.mem = m;
    b.cap = 32;
    b.line = line;
    b.buf = (char*)lar_memory_alloc(m, 32, line);
    return b;
}

/* The buffer of an own builder becomes an old one (a view of it may be in use); a new one takes its place. */
static void lar_text_builder_retire(LarTextBuilder* b, char* next) {
    LarTextOld* o = (LarTextOld*)malloc(sizeof(LarTextOld));
    if (!o) lar_panic("memory is full", b->line);
    o->buf = b->buf;
    o->next = b->old;
    b->old = o;
    b->buf = next;
    b->viewed = false;
}

static void lar_text_builder_final(void* p) {
    LarTextBuilder* b = (LarTextBuilder*)p;
    free(b->buf);
    while (b->old) {
        LarTextOld* o = b->old;
        b->old = o->next;
        free(o->buf);
        free(o);
    }
}

static inline void lar_text_builder_add(LarTextBuilder* b, const char* s, int32_t n) {
    if (n <= 0) return;
    if ((int64_t)b->len + n + 1 > (int64_t)b->cap) {
        int32_t nc = b->cap;
        while ((int64_t)b->len + n + 1 > (int64_t)nc) {
            if (nc > INT32_MAX / 2) lar_panic("text is too large", b->line);
            nc *= 2;
        }
        if (b->own && !b->viewed) {                 /* nobody sees this buffer: it may move */
            char* nb = (char*)realloc(b->buf, (size_t)nc);
            if (!nb) lar_panic("memory is full", b->line);
            b->buf = nb;
        } else if (b->own) {                        /* a view of it is out there: it stays */
            char* nb = (char*)malloc((size_t)nc);
            if (!nb) lar_panic("memory is full", b->line);
            memcpy(nb, b->buf, (size_t)b->len + 1);
            lar_text_builder_retire(b, nb);
        } else {
            char* nb = (char*)lar_memory_try_realloc(b->mem, b->buf, (size_t)b->cap, (size_t)nc);
            if (!nb) lar_panic("memory is full", b->line);
            b->buf = nb;
        }
        b->cap = nc;
    }
    memcpy(b->buf + b->len, s, (size_t)n);
    b->len += n;
    b->buf[b->len] = 0;
}

static inline void lar_text_builder_str(LarTextBuilder* b, LarString s) { lar_text_builder_add(b, s.ptr, s.len); }
static inline void lar_text_builder_add_c(LarTextBuilder* b, const char* s) { lar_text_builder_add(b, s, (int32_t)strlen(s)); }

/* The digits of an integer, written from the end of t[24]; with a '-' in front when negative. Its first byte. */
static inline int lar_digits(char* t, uint64_t u, bool negative) {
    int i = 24;
    do { t[--i] = (char)('0' + u % 10); u /= 10; } while (u != 0);
    if (negative) t[--i] = '-';
    return i;
}

static inline void lar_text_builder_i64(LarTextBuilder* b, int64_t v) {
    char t[24];
    int i = lar_digits(t, v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v, v < 0);
    lar_text_builder_add(b, t + i, 24 - i);
}

static inline void lar_text_builder_u64(LarTextBuilder* b, uint64_t v) {
    char t[24];
    int i = lar_digits(t, v, false);
    lar_text_builder_add(b, t + i, 24 - i);
}

/* The text of a float64 of few digits (up to 15, from 1e-4 up to 1e15) without snprintf: 4.5, 19.99, 2.0.
   The smallest power of ten that makes it an integer which, divided by it, gives the same value back: both are
   exact, so the division is the value its digits read as. 0 when there is none (lar_fmt_float goes on). */
static int lar_fmt_short(char* t, double v) {
    static const double tens[] = { 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15 };
    double a = v < 0 ? -v : v;
    if (!(a >= 1e-4 && a < 1e15)) return 0;
    for (int p = 0; p <= 15; p++) {
        double scaled = a * tens[p];
        if (scaled >= 1e15) return 0;
        uint64_t whole = (uint64_t)(scaled + 0.5);
        if ((double)whole / tens[p] != a) continue;      /* it reads back as another value: a digit is missing */
        int decimals = p > 0 ? p : 1;                    /* 2.0: always a decimal */
        if (p == 0) whole *= 10;
        char r[24];
        int i = 24;
        for (int k = 0; k < decimals; k++) { r[--i] = (char)('0' + whole % 10); whole /= 10; }
        r[--i] = '.';
        do { r[--i] = (char)('0' + whole % 10); whole /= 10; } while (whole);
        int n = 0;
        if (v < 0) t[n++] = '-';
        while (i < 24) t[n++] = r[i++];
        t[n] = 0;
        return n;
    }
    return 0;
}

/* The text of a decimal: the fewest digits that read back as the same value (17 at most for a float64,
   9 for a float32). From 1e-4 up to 1e15 it is written without an exponent; always with a '.' or an
   exponent, so that it reads as a decimal: 2.0, 0.1, 0.30000000000000004, 1e+20. */
static int lar_fmt_float(char* t, size_t size, double v, bool single) {
    if (v != v) return snprintf(t, size, "nan");
    if (v - v != 0) return snprintf(t, size, v > 0 ? "inf" : "-inf");
    if (!single) {
        int length = lar_fmt_short(t, v);
        if (length > 0) return length;
    }
    int most = single ? 9 : 17;
    char e[48];
    int digits = 1;
    for (; digits < most; digits++) {
        snprintf(e, sizeof e, "%.*e", digits - 1, v);
        double back = strtod(e, NULL);
        if (single ? (float)back == (float)v : back == v) break;
    }
    snprintf(e, sizeof e, "%.*e", digits - 1, v);
    int exponent = atoi(strchr(e, 'e') + 1);
    int n;
    if (exponent < -4 || exponent >= 15) {        /* the exponent with at least two digits everywhere (msvcrt writes three) */
        int mantissa = (int)(strchr(e, 'e') - e);
        n = snprintf(t, size, "%.*se%c%02d", mantissa, e, exponent < 0 ? '-' : '+', exponent < 0 ? -exponent : exponent);
    } else {
        int decimals = digits - 1 - exponent;
        n = snprintf(t, size, "%.*f", decimals < 0 ? 0 : decimals, v);
    }
    if (n > 0 && (size_t)n + 2 < size && strpbrk(t, ".e") == NULL) { t[n++] = '.'; t[n++] = '0'; t[n] = 0; }
    return n;
}

static inline void lar_text_builder_f64(LarTextBuilder* b, double v) {
    char t[64];
    lar_text_builder_add(b, t, lar_fmt_float(t, sizeof t, v, false));
}

static inline void lar_text_builder_f32(LarTextBuilder* b, float v) {
    char t[64];
    lar_text_builder_add(b, t, lar_fmt_float(t, sizeof t, (double)v, true));
}

static inline void lar_text_builder_bool(LarTextBuilder* b, bool v) { lar_text_builder_add_c(b, v ? "true" : "false"); }

static inline LarString lar_text_builder_finish(LarTextBuilder* b) { return lar_string(b->buf, b->len); }
