#include "xpcompat.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>

int xp_poll(struct pollfd *f, int n, int ms)
{
    static fd_set r, w, e;
    struct timeval tv = { ms / 1000, (ms % 1000) * 1000 };
    FD_ZERO(&r); FD_ZERO(&w); FD_ZERO(&e);
    /* add directly: FD_SET rescans the whole set each time */
    for (int i = 0; i < n && i < FD_SETSIZE; i++) {
        if (f[i].events & POLLIN)  r.fd_array[r.fd_count++] = f[i].fd;
        if (f[i].events & POLLOUT) w.fd_array[w.fd_count++] = f[i].fd;
        e.fd_array[e.fd_count++] = f[i].fd;
    }
    int k = select(0, &r, &w, &e, ms < 0 ? NULL : &tv);
    if (k <= 0) { for (int i = 0; i < n; i++) f[i].revents = 0; return k; }
    int c = 0;
    for (int i = 0; i < n; i++) {
        short v = 0;
        if ((f[i].events & POLLIN)  && FD_ISSET(f[i].fd, &r)) v |= POLLIN;
        if ((f[i].events & POLLOUT) && FD_ISSET(f[i].fd, &w)) v |= POLLOUT;
        if (FD_ISSET(f[i].fd, &e)) v |= POLLERR;
        f[i].revents = v;
        if (v) c++;
    }
    return c;
}

long xp_ms(void)
{
    static DWORD base; static int on;
    DWORD t = GetTickCount();
    if (!on) { base = t; on = 1; }
    return (long)(t - base) + 1;
}

int xp_pton(int af, const char *s, void *out)
{
    struct sockaddr_storage ss; int len = sizeof(ss); char tmp[80];
    if (strlen(s) >= sizeof(tmp)) return 0;
    strcpy(tmp, s);
    if (af == AF_INET) { int d = 0; for (const char *p = s; *p; p++) d += *p == '.'; if (d != 3) return 0; }
    ss.ss_family = af;
    if (WSAStringToAddressA(tmp, af, NULL, (struct sockaddr *)&ss, &len)) return 0;
    if (af == AF_INET) memcpy(out, &((struct sockaddr_in *)&ss)->sin_addr, 4);
    else memcpy(out, &((struct sockaddr_in6 *)&ss)->sin6_addr, 16);
    return 1;
}

const char *xp_ntop(int af, const void *in, char *out, size_t n)
{
    const unsigned char *b = in;
    if (af == AF_INET) snprintf(out, n, "%d.%d.%d.%d", b[0], b[1], b[2], b[3]);
    else { size_t p = 0; for (int i = 0; i < 16 && p + 6 < n; i += 2)
        p += snprintf(out + p, n - p, i ? ":%x" : "%x", b[i] << 8 | b[i+1]); }
    return out;
}

/* ---- own DNS: public resolvers, first on unusual ports ---- */
struct srv { const char *ip; int port; };
static const struct srv S1[] = {{"208.67.222.222",5353},{"208.67.220.220",443},{"9.9.9.9",9953},{"149.112.112.112",9953}};
static const struct srv S2[] = {{"8.8.8.8",53},{"1.1.1.1",53},{"77.88.8.8",53}};
#define CN 256
static struct { char h[128]; struct in_addr a; DWORD t; } cache[CN];
static int cpos;

static int build(unsigned char *q, const char *h, unsigned id)
{
    int p = 12;
    memset(q, 0, 12); q[0] = id >> 8; q[1] = id; q[2] = 1; q[5] = 1;
    while (*h) {
        const char *d = strchr(h, '.'); int l = d ? (int)(d - h) : (int)strlen(h);
        if (l < 1 || l > 63 || p + l > 300) return -1;
        q[p++] = l; memcpy(q + p, h, l); p += l; h += l; if (*h == '.') h++;
    }
    q[p++] = 0; q[p++] = 0; q[p++] = 1; q[p++] = 0; q[p++] = 1;
    return p;
}
static int skipname(const unsigned char *b, int n, int p)
{
    while (p < n) { if (b[p] >= 0xC0) return p + 2; if (!b[p]) return p + 1; p += b[p] + 1; }
    return -1;
}
static int parse(const unsigned char *b, int n, const unsigned char *q, int qn, struct in_addr *a)
{
    if (n < qn || b[0] != q[0] || b[1] != q[1] || !(b[2] & 0x80) || (b[3] & 15)) return -1;
    int an = b[6] << 8 | b[7], p = skipname(b, n, 12);
    if (p < 0) return -1;
    p += 4;
    while (an-- > 0) {
        p = skipname(b, n, p);
        if (p < 0 || p + 10 > n) return -1;
        int ty = b[p] << 8 | b[p+1], l = b[p+8] << 8 | b[p+9]; p += 10;
        if (p + l > n) return -1;
        if (ty == 1 && l == 4) {
            unsigned char x = b[p], y = b[p+1];
            if (!getenv("LB_DNS") && !getenv("LB_DOH")) if (x == 0 || x == 127 || x == 10 || x >= 224 || (x == 192 && y == 168) || (x == 172 && (y & 0xF0) == 16)) return -1;
            memcpy(a, b + p, 4); return 0;
        }
        p += l;
    }
    return -1;
}
static int ask(const struct srv *s, int n, const char *h, struct in_addr *a, int ms)
{
    unsigned char q[400], b[1500]; int qn = build(q, h, (GetTickCount() * 2654435761u) >> 16 & 0xFFFF);
    if (qn < 0) return -1;
    SOCKET fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == INVALID_SOCKET) return -1;
    for (int i = 0; i < n; i++) {
        struct sockaddr_in to = {0};
        to.sin_family = AF_INET; to.sin_port = htons(s[i].port); to.sin_addr.s_addr = inet_addr(s[i].ip);
        sendto(fd, (char *)q, qn, 0, (struct sockaddr *)&to, sizeof(to));
    }
    DWORD t0 = GetTickCount(); int res = -1;
    for (;;) {
        int left = ms - (int)(GetTickCount() - t0);
        if (left <= 0) break;
        fd_set r; FD_ZERO(&r); FD_SET(fd, &r);
        struct timeval tv = { left / 1000, (left % 1000) * 1000 };
        if (select(0, &r, NULL, NULL, &tv) <= 0) break;
        int k = recv(fd, (char *)b, sizeof(b), 0);
        if (k > 0 && !parse(b, k, q, qn, a)) { res = 0; break; }
        if (k < 0) Sleep(5);   /* ICMP "port unreachable" from one of them */
    }
    closesocket(fd);
    return res;
}
int lb_only_encrypted;
static int ask_doh(const char *h, struct in_addr *a)
{
    unsigned char q[400], b[4096]; int qn = build(q, h, 0), n;
    if (qn < 0) return -1;
    n = doh_query(q, qn, b, sizeof(b));
    return n > 0 ? parse(b, n, q, qn, a) : -1;
}
CRITICAL_SECTION lb_dns_lock;
static int resolve(const char *host, struct sockaddr_in *out);
int lb_resolve(const char *host, struct sockaddr_in *out)
{
    EnterCriticalSection(&lb_dns_lock);
    int r = resolve(host, out);
    LeaveCriticalSection(&lb_dns_lock);
    return r;
}
static int resolve(const char *host, struct sockaddr_in *out)
{
    static int first = 0; /* 0 = unusual ports, 1 = port 53, 2 = neither answers */
    struct in_addr a; int ok = -1;
    if (strlen(host) >= 128 || !strchr(host, '.')) return -1;
    if (!stricmp(host, "next.litebrowser.invalid")) { lb_next_way(); return -2; }
    int digits = 1; for (const char *p = host; *p; p++) if (!isdigit((unsigned char)*p) && *p != '.') digits = 0;
    if (digits) return -1;
    memset(out, 0, sizeof(*out)); out->sin_family = AF_INET;
    for (int i = 0; i < CN; i++) if (cache[i].h[0] && !stricmp(cache[i].h, host) && GetTickCount() - cache[i].t < 600000) {
        out->sin_addr = cache[i].a; return 0; }
    const char *t = getenv("LB_DNS");  /* ip:port, for tests */
    if (t) {
        char ip[64]; struct srv x = { ip, 53 };
        if (sscanf(t, "%63[^:]:%d", ip, &x.port) == 2) ok = ask(&x, 1, host, &a, 1000);
    } else {
        static DWORD down; /* encrypted lookup failed recently */
        if (!down || GetTickCount() - down > 60000) { ok = ask_doh(host, &a); down = ok ? GetTickCount() | 1 : 0; }
        if (ok && lb_only_encrypted) return -2;
        if (ok && first == 0 && (ok = ask(S1, 4, host, &a, 1500))) first = 1;
        if (ok && first == 1 && (ok = ask(S2, 3, host, &a, 1500))) first = 2;
    }
    if (ok) return -1;  /* the caller falls back to the system resolver */
    strcpy(cache[cpos].h, host); cache[cpos].a = a; cache[cpos].t = GetTickCount(); cpos = (cpos + 1) % CN;
    out->sin_addr = a;
    return 0;
}
