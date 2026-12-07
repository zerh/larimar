/* The C of std.time.windows: copied into the program by its native interface. */

/* WindowsClock */
#if defined(__TINYC__)          /* the windows.h of tcc predates Vista */
ULONGLONG WINAPI GetTickCount64(void);
#endif
