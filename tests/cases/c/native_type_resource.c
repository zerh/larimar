/* A resource with fields and methods: a method whose C function takes the memory of the call first */
/* (its String is made there), a static function that makes the resource, a function that returns one */
/* (it lives where the caller says), and a C struct with fields renamed and a Larimar method. */
#include <ctype.h>
typedef struct Doc { int id; char title[32]; } Doc;
static int closed = 0;
static Doc* doc_open(int id) { if (id < 0) return NULL; Doc* d = (Doc*)calloc(1, sizeof(Doc)); d->id = id; strcpy(d->title, "untitled"); return d; }
static void doc_close(Doc* d) { closed++; free(d); }
static const char* doc_title(Doc* d) { return d->title; }
static const char* doc_shout(LarMemory* m, Doc* d, const char* suffix) {
    size_t n = strlen(d->title), k = strlen(suffix);
    char* out = (char*)lar_memory_alloc(m, n + k + 1, 0);
    for (size_t i = 0; i < n; i++) out[i] = (char)toupper((unsigned char)d->title[i]);
    memcpy(out + n, suffix, k);
    return out;
}
static int doc_closed(void) { return closed; }
typedef struct span_t { int from_; int to_; } span_t;
