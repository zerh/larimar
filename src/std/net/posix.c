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
