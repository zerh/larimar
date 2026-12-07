/* C without ccode-wrappers: pointers to C structs (a linked list), out parameters (&x), constants and */
/* macros (native const), a C global (native let), C strings in structs, arrays where C takes T*, `when`. */
typedef struct Node { int value; struct Node* next; const char* name; } Node;
static Node nodes[3] = { { 10, &nodes[1], "uno" }, { 20, &nodes[2], "dos" }, { 30, NULL, "tres" } };
static Node* first_node(void) { return &nodes[0]; }
static void two_results(int* a, int* b) { *a = 7; *b = 42; }
#define COUNT 3
#define LIMIT (COUNT * 33 + 1)
static int counter = 5;
static int sum_bytes(const unsigned char* p, int n) { int s = 0; for (int i = 0; i < n; i++) s += p[i]; return s; }
static int square_it(int x) { return x * x; }
static const char* maybe_text(int yes) { return yes ? "hola" : NULL; }
