/* The C of std.net.windows: copied into the program by its native interface. */

/* WindowsNet */
typedef SOCKET LarSocket;
static int32_t lar_socket_close(LarSocket s) { return (int32_t)closesocket(s); }
static long long lar_net_dup(SOCKET s) {
    WSAPROTOCOL_INFOW info;
    SOCKET d;
    if (WSADuplicateSocketW(s, GetCurrentProcessId(), &info) != 0) return -1;
    d = WSASocketW(FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, &info, 0, 0);
    return d == INVALID_SOCKET ? -1 : (long long)d;
}
static SOCKET lar_net_adopt(long long n) { return (SOCKET)n; }
static int lar_net_readable(SOCKET s, int ms) {
    WSAPOLLFD p;
    p.fd = s;
    p.events = POLLRDNORM;
    p.revents = 0;
    return WSAPoll(&p, 1, ms) > 0;
}
static long long lar_net_number(SOCKET s) { return (long long)s; }
/* what wakes a server's loop when a worker gives a connection back: two connected sockets of 127.0.0.1
   (WSAPoll watches only sockets); pair[0] is watched, a byte sent to pair[1] wakes it */
static int lar_net_wake_open(long long* pair, int count) {
    struct sockaddr_in addr = {0};
    int length = (int)sizeof addr;
    u_long on = 1;
    SOCKET l, c = INVALID_SOCKET, a = INVALID_SOCKET;
    if (count < 2) return -1;
    l = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (l == INVALID_SOCKET) return -1;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(l, (struct sockaddr*)&addr, sizeof addr) == 0 && listen(l, 1) == 0 &&
        getsockname(l, (struct sockaddr*)&addr, &length) == 0) {
        c = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (c != INVALID_SOCKET && connect(c, (struct sockaddr*)&addr, sizeof addr) == 0) a = accept(l, NULL, NULL);
    }
    closesocket(l);
    if (a == INVALID_SOCKET) {
        if (c != INVALID_SOCKET) closesocket(c);
        return -1;
    }
    ioctlsocket(a, FIONBIO, &on);
    ioctlsocket(c, FIONBIO, &on);
    pair[0] = (long long)a;
    pair[1] = (long long)c;
    return 0;
}
static void lar_net_wake_send(long long n) { char c = 1; send((SOCKET)n, &c, 1, 0); }
static void lar_net_wake_drain(long long n) { char b[64]; while (recv((SOCKET)n, b, sizeof b, 0) > 0) {} }
static void lar_net_wake_close(long long n) { closesocket((SOCKET)n); }
/* epoll and kqueue have no plain equal on Windows (IOCP works another way): the loop uses WSAPoll */
static long long lar_net_kq_new(void) { return -1; }
static int lar_net_kq_add(long long k, long long fd) { (void)k; (void)fd; return -1; }
static int lar_net_kq_del(long long k, long long fd) { (void)k; (void)fd; return -1; }
static int lar_net_kq_arm(long long k, long long fd) { (void)k; (void)fd; return -1; }
/* SOCKET values are not small numbers: a socket is lent as a copy (lar_net_dup) */
static int lar_net_lend(long long n) { (void)n; return 0; }
static int lar_net_kq_wait(long long k, long long* got, int count, int ms) { (void)k; (void)got; (void)count; (void)ms; return 0; }
static void lar_net_kq_close(long long k) { (void)k; }
/* Reading and sending without waiting, on a socket that waits for the rest of its calls: Winsock has no flag
   for one call, so the socket is put in that mode around it. -2: it would have to wait. */
#define LAR_NET_NOT_NOW (-2)
static void lar_net_waits(SOCKET s, bool waits) {
    u_long now = waits ? 0 : 1;
    int e = WSAGetLastError();
    ioctlsocket(s, FIONBIO, &now);
    WSASetLastError(e);
}
static int lar_net_try_result(int n) {
    if (n != SOCKET_ERROR) return n;
    return WSAGetLastError() == WSAEWOULDBLOCK ? LAR_NET_NOT_NOW : -1;
}
static int lar_net_try_receive(SOCKET s, uint8_t* buffer, int length) {
    lar_net_waits(s, false);
    int n = recv(s, (char*)buffer, length, 0);
    lar_net_waits(s, true);
    return lar_net_try_result(n);
}
static int lar_net_try_send(SOCKET s, uint8_t* bytes, int length, int from) {
    lar_net_waits(s, false);
    int n = send(s, (const char*)bytes + from, length - from, 0);
    lar_net_waits(s, true);
    return lar_net_try_result(n);
}
/* which of these sockets (numbers) can be read (or were closed), 1, and which of the ones in writing can be
   written (or failed), 2, within ms: the bits of ready[i] */
static int lar_net_poll(long long* fds, int count, bool* writing, int writingCount, int* ready, int readyCount, int ms) {
    WSAPOLLFD few[64];
    WSAPOLLFD* p = count <= 64 ? few : (WSAPOLLFD*)malloc(sizeof(WSAPOLLFD) * (size_t)count);
    int n = p ? count : 0;
    for (int i = 0; i < n; i++) { p[i].fd = (SOCKET)fds[i]; p[i].events = i < writingCount && writing[i] ? POLLRDNORM | POLLWRNORM : POLLRDNORM; p[i].revents = 0; }
    int r = n > 0 ? WSAPoll(p, (ULONG)n, ms) : -1;
    for (int i = 0; i < readyCount; i++) {
        int got = i < n && r > 0 ? p[i].revents : 0;
        bool canRead = (got & ~POLLWRNORM) != 0;
        bool canWrite = i < writingCount && writing[i] && (got & ~POLLRDNORM) != 0;
        ready[i] = (canRead ? 1 : 0) | (canWrite ? 2 : 0);
    }
    if (p != few) free(p);
    return r;
}

/* WindowsTlsServers */
#define LAR_OPENSSL_TEXT 300
typedef struct { int32_t error; char text[LAR_OPENSSL_TEXT]; long long ctx; } LarTlsCtx;
typedef struct { int32_t error; char text[LAR_OPENSSL_TEXT]; bool open, eof; } LarOpenSslConn;
static LarTlsCtx* lar_tls_server_context(LarMemory* m, const char* cert, const char* key) {
    LarTlsCtx* c = (LarTlsCtx*)lar_memory_alloc(m, sizeof(LarTlsCtx), 0);
    memset(c, 0, sizeof *c);
    (void)cert; (void)key;
    c->error = 51;
    snprintf(c->text, LAR_OPENSSL_TEXT, "a TLS server is not available on Windows yet");
    return c;
}
static long long lar_tls_server_context_number(LarTlsCtx* c) { return c->ctx; }
static LarOpenSslConn* lar_tls_server_accept(LarMemory* m, long long ctx, SOCKET fd) {
    LarOpenSslConn* t = (LarOpenSslConn*)lar_memory_alloc(m, sizeof(LarOpenSslConn), 0);
    memset(t, 0, sizeof *t);
    (void)ctx; (void)fd;
    t->error = 51;
    return t;
}
static int32_t lar_openssl_read(LarOpenSslConn* t, uint8_t* items, int32_t len) { (void)t; (void)items; (void)len; return -1; }
static int32_t lar_openssl_write(LarOpenSslConn* t, const uint8_t* items, int32_t len) { (void)t; (void)items; (void)len; return -1; }
static void lar_openssl_close(LarOpenSslConn* t) { t->open = false; }
