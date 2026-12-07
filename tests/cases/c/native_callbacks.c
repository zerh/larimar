/* Callbacks given to C: a function and its "this", the void* C gives back. */
typedef int32_t (*row_fn)(void* data, int32_t count, char** values, char** columns);
static int32_t each_row(const char* sql, row_fn row, void* data) {
    char* columns[] = { "name", "age" };
    char* rows[][2] = { { "ana", "31" }, { "luis", NULL } };
    (void)sql;
    for (int i = 0; i < 2; i++) {
        if (row(data, 2, rows[i], columns) != 0) return 1;
    }
    return 0;
}
typedef int32_t (*cmp_fn)(const void* a, const void* b);
static void sort_ints(int32_t* items, int32_t count, cmp_fn compare) {
    qsort(items, (size_t)count, sizeof(int32_t), compare);
}
typedef void (*free_fn)(void* ctx, void* ptr);
static void release_all(free_fn f, void* ctx) { f(ctx, (void*)0x10); f(ctx, (void*)0x20); }
