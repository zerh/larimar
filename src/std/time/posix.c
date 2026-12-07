/* The C of std.time.posix: copied into the program by its native interface. */

/* PosixClock */
static int64_t lar_clock_ms(clockid_t which) {
    struct timespec t;
    clock_gettime(which, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
