/* A C type with members: its fields through its pointer (let), C functions that take it first */
/* (native function ... = c_name), a native let, a Larimar method and a static native function. */
typedef struct Counter { int value; const char* name; } Counter;
static Counter* counter_new(const char* name) { Counter* c = (Counter*)calloc(1, sizeof(Counter)); c->name = name; return c; }
static void counter_free(Counter* c) { free(c); }
static void counter_add(Counter* c, int n) { c->value += n; }
static int counter_get(Counter* c) { return c->value; }
static int twice(int x) { return 2 * x; }
