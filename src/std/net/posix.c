/* The C of std.net.posix: copied into the program by its native interface. */

/* PosixNet */
typedef int LarSocket;
static int32_t lar_socket_close(LarSocket s) { return (int32_t)close(s); }
static long long lar_net_dup(int s) { return (long long)dup(s); }
static int lar_net_adopt(long long n) { return (int)n; }
static int lar_net_readable(int s, int ms) {
    struct pollfd p;
    p.fd = s;
    p.events = POLLIN;
    p.revents = 0;
    return poll(&p, 1, ms) > 0;
}
static long long lar_net_number(int s) { return (long long)s; }
/* what wakes a server's loop when a worker gives a connection back: a pipe; pair[0] is watched, a byte
   written to pair[1] wakes it */
static int lar_net_wake_open(long long* pair, int count) {
    int p[2];
    if (count < 2 || pipe(p) != 0) return -1;
    for (int i = 0; i < 2; i++) {
        fcntl(p[i], F_SETFL, fcntl(p[i], F_GETFL) | O_NONBLOCK);
        fcntl(p[i], F_SETFD, FD_CLOEXEC);
    }
    pair[0] = p[0];
    pair[1] = p[1];
    return 0;
}
static void lar_net_wake_send(long long n) { char c = 1; ssize_t r = write((int)n, &c, 1); (void)r; }
static void lar_net_wake_drain(long long n) { char b[64]; while (read((int)n, b, sizeof b) > 0) {} }
static void lar_net_wake_close(long long n) { close((int)n); }
/* which of these sockets (numbers) can be read (or were closed) within ms: 1 in ready[i] */
static int lar_net_poll(long long* fds, int count, int* ready, int readyCount, int ms) {
    struct pollfd few[64];
    struct pollfd* p = count <= 64 ? few : (struct pollfd*)malloc(sizeof(struct pollfd) * (size_t)count);
    int n = p ? count : 0;
    for (int i = 0; i < n; i++) { p[i].fd = (int)fds[i]; p[i].events = POLLIN; p[i].revents = 0; }
    int r = n > 0 ? poll(p, (nfds_t)n, ms) : -1;
    for (int i = 0; i < readyCount; i++) ready[i] = i < n && r > 0 && p[i].revents != 0;
    if (p != few) free(p);
    return r;
}
