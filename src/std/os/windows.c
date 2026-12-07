/* The C of std.os.windows: copied into the program by its native interface. */

/* WindowsSystem */
static volatile LONG lar_os_terminating = 0;
static BOOL WINAPI lar_os_on_console(DWORD event) {
    (void)event;
    InterlockedExchange(&lar_os_terminating, 1);
    return TRUE;                                  /* handled: the program ends on its own */
}
