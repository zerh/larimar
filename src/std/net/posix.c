/* The C of std.net.posix: copied into the program by its native interface. */

/* PosixNet */
typedef int LarSocket;
/* A socket "lent" by a thread to another (a server's loop, its workers) is not closed when the memory
   of the one that lends it is freed: the mark is set by its owner just before, and cleared here. */
#define LAR_NET_LENDABLE 65536
static unsigned char lar_net_lent[LAR_NET_LENDABLE];
static int32_t lar_socket_close(LarSocket s) {
    if (s >= 0 && s < LAR_NET_LENDABLE && lar_net_lent[s]) { lar_net_lent[s] = 0; return 0; }
    return (int32_t)close(s);
}
static int lar_net_lend(long long n) {
    if (n < 0 || n >= LAR_NET_LENDABLE) return 0;
    lar_net_lent[n] = 1;
    return 1;
}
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

/* The loop of a server on Linux (epoll) and on macOS and the BSDs (kqueue): the sockets are registered
   once, and a wait gives only the ready ones, by their numbers, however many are watched. Elsewhere
   lar_net_kq_new gives -1, and the loop uses poll. */
#if defined(__linux__)
#include <sys/epoll.h>
static long long lar_net_kq_new(void) { return (long long)epoll_create1(EPOLL_CLOEXEC); }
static int lar_net_kq_add(long long k, long long fd) {
    struct epoll_event e;
    e.events = EPOLLIN;
    e.data.u64 = (unsigned long long)fd;
    return epoll_ctl((int)k, EPOLL_CTL_ADD, (int)fd, &e);
}
/* a kept connection: one event, then it waits to be armed again (EPOLLONESHOT), without taking it out */
static int lar_net_kq_arm(long long k, long long fd) {
    struct epoll_event e;
    e.events = EPOLLIN | EPOLLONESHOT;
    e.data.u64 = (unsigned long long)fd;
    if (epoll_ctl((int)k, EPOLL_CTL_MOD, (int)fd, &e) == 0) return 0;
    return epoll_ctl((int)k, EPOLL_CTL_ADD, (int)fd, &e);
}
static int lar_net_kq_del(long long k, long long fd) {
    struct epoll_event e;
    e.events = 0;
    e.data.u64 = 0;
    return epoll_ctl((int)k, EPOLL_CTL_DEL, (int)fd, &e);
}
static int lar_net_kq_wait(long long k, long long* got, int count, int ms) {
    struct epoll_event ev[256];
    int n = epoll_wait((int)k, ev, count < 256 ? count : 256, ms);
    for (int i = 0; i < n; i++) got[i] = (long long)ev[i].data.u64;
    return n < 0 ? 0 : n;
}
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <sys/event.h>
static long long lar_net_kq_new(void) {
    int k = kqueue();
    if (k >= 0) fcntl(k, F_SETFD, FD_CLOEXEC);
    return (long long)k;
}
static int lar_net_kq_add(long long k, long long fd) {
    struct kevent c;
    EV_SET(&c, (uintptr_t)fd, EVFILT_READ, EV_ADD, 0, 0, NULL);
    return kevent((int)k, &c, 1, NULL, 0, NULL);
}
static int lar_net_kq_arm(long long k, long long fd) {
    struct kevent c;
    EV_SET(&c, (uintptr_t)fd, EVFILT_READ, EV_ADD | EV_ONESHOT, 0, 0, NULL);
    return kevent((int)k, &c, 1, NULL, 0, NULL);
}
static int lar_net_kq_del(long long k, long long fd) {
    struct kevent c;
    EV_SET(&c, (uintptr_t)fd, EVFILT_READ, EV_DELETE, 0, 0, NULL);
    return kevent((int)k, &c, 1, NULL, 0, NULL);
}
static int lar_net_kq_wait(long long k, long long* got, int count, int ms) {
    struct kevent ev[256];
    struct timespec t;
    t.tv_sec = ms / 1000;
    t.tv_nsec = (long)(ms % 1000) * 1000000L;
    int n = kevent((int)k, NULL, 0, ev, count < 256 ? count : 256, ms < 0 ? NULL : &t);
    for (int i = 0; i < n; i++) got[i] = (long long)ev[i].ident;
    return n < 0 ? 0 : n;
}
#else
static long long lar_net_kq_new(void) { return -1; }
static int lar_net_kq_add(long long k, long long fd) { (void)k; (void)fd; return -1; }
static int lar_net_kq_del(long long k, long long fd) { (void)k; (void)fd; return -1; }
static int lar_net_kq_arm(long long k, long long fd) { (void)k; (void)fd; return -1; }
static int lar_net_kq_wait(long long k, long long* got, int count, int ms) { (void)k; (void)got; (void)count; (void)ms; return 0; }
#endif
static void lar_net_kq_close(long long k) { if (k >= 0) close((int)k); }
/* Reading and sending without waiting, on a socket that waits for the rest of its calls: MSG_DONTWAIT, for
   one call only. macOS hides it from standard C and does not promise it for send: there, and where there is
   no such flag, the socket is put in that mode around the call. -2: it would have to wait. */
#define LAR_NET_NOT_NOW (-2)
#if defined(MSG_DONTWAIT) && !defined(__APPLE__)
#define LAR_NET_TRY MSG_DONTWAIT
static int lar_net_try_start(int s) { (void)s; return 0; }
static void lar_net_try_end(int s, int mode) { (void)s; (void)mode; }
#else
#define LAR_NET_TRY 0
static int lar_net_try_start(int s) {
    int mode = fcntl(s, F_GETFL);
    if (mode >= 0 && !(mode & O_NONBLOCK) && fcntl(s, F_SETFL, mode | O_NONBLOCK) < 0) return -1;
    return mode;
}
static void lar_net_try_end(int s, int mode) {
    int e = errno;
    if (!(mode & O_NONBLOCK)) fcntl(s, F_SETFL, mode);
    errno = e;
}
#endif
static int lar_net_try_result(ssize_t n) {
    if (n >= 0) return (int)n;
    return errno == EAGAIN || errno == EWOULDBLOCK ? LAR_NET_NOT_NOW : -1;
}
static int lar_net_try_receive(int s, uint8_t* buffer, int length) {
    ssize_t n;
    int mode = lar_net_try_start(s);
    if (mode < 0) return -1;
    do { n = recv(s, buffer, (size_t)length, LAR_NET_TRY); } while (n < 0 && errno == EINTR);
    lar_net_try_end(s, mode);
    return lar_net_try_result(n);
}
static int lar_net_try_send(int s, uint8_t* bytes, int length, int from) {
    ssize_t n;
    int mode = lar_net_try_start(s);
    if (mode < 0) return -1;
    do { n = send(s, bytes + from, (size_t)(length - from), LAR_NET_TRY); } while (n < 0 && errno == EINTR);
    lar_net_try_end(s, mode);
    return lar_net_try_result(n);
}
/* which of these sockets (numbers) can be read (or were closed), 1, and which of the ones in writing can be
   written (or failed), 2, within ms: the bits of ready[i] */
static int lar_net_poll(long long* fds, int count, bool* writing, int writingCount, int* ready, int readyCount, int ms) {
    struct pollfd few[64];
    struct pollfd* p = count <= 64 ? few : (struct pollfd*)malloc(sizeof(struct pollfd) * (size_t)count);
    int n = p ? count : 0;
    for (int i = 0; i < n; i++) { p[i].fd = (int)fds[i]; p[i].events = i < writingCount && writing[i] ? POLLIN | POLLOUT : POLLIN; p[i].revents = 0; }
    int r = n > 0 ? poll(p, (nfds_t)n, ms) : -1;
    for (int i = 0; i < readyCount; i++) {
        int got = i < n && r > 0 ? p[i].revents : 0;
        bool canRead = (got & ~POLLOUT) != 0;
        bool canWrite = i < writingCount && writing[i] && (got & ~POLLIN) != 0;
        ready[i] = (canRead ? 1 : 0) | (canWrite ? 2 : 0);
    }
    if (p != few) free(p);
    return r;
}
