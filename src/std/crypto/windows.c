/* The C of std.crypto.windows: copied into the program by its native interface. */

/* WindowsRandomSource */
BOOLEAN NTAPI SystemFunction036(PVOID buffer, ULONG length);     /* RtlGenRandom, in advapi32 */
