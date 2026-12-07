/* The C of std.os.posix: copied into the program by its native interface. */

/* PosixSystem */
static volatile sig_atomic_t lar_os_terminating = 0;
static void lar_os_on_signal(int s) { (void)s; lar_os_terminating = 1; }
