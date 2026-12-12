/* The C of std.lang: copied into the program by its native interface. */

/* Reading a float needs C's strtod. */
#include <stdlib.h>

/* StringBuilder: text built piece by piece in the memory of the builder; toString() is a view of it. It is
   the runtime's text builder, so the compiler can write sb.add("a ${x}") straight into it. */
typedef LarTextBuilder TextBuf;

/* ByteText: a String built from bytes, of a size known first (it grows if it has to) */
typedef struct { LarMemory* mem; char* bytes; int32_t length; int32_t capacity; } ByteText;
