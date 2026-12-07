/* El ccode del programa se copia entero, aunque Larimar no use cada cosa directamente */
/* (aquí, un puntero a función global que solo usa otra función de C). */
static int32_t sumar(int32_t a, int32_t b) { return a + b; }
static int32_t multiplicar(int32_t a, int32_t b) { return a * b; }

int32_t (*some_operation)(int32_t, int32_t) = sumar;

static void use_multiply(void) { some_operation = multiplicar; }
