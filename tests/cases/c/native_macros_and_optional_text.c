/* A macro with named arguments: "(name)" calls the function it hides, with a native struct literal; a */
/* String? goes to C as NULL when it is null. */
struct sum_args { int a; int b; };
static int sum(struct sum_args s) { return s.a + s.b; }
#define sum(...) sum((struct sum_args){__VA_ARGS__})
static void greet(const char* who) { printf("hello, %s\n", who ? who : "nobody"); }
