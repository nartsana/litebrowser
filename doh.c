/* DNS over HTTPS: the provider sees an encrypted connection to a public resolver, not the site name.
   No server name is sent in clear either; the certificate is still checked against it. */
#include "xpcompat.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mbedtls/ssl.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "roots.h"

const char *lb_roots(int *len) { *len = sizeof(ROOTS); return ROOTS; }
struct dohs { const char *ip, *name; int port; };
static struct dohs SV[] = {
    {"8.8.8.8", "dns.google", 443}, {"1.1.1.1", "cloudflare-dns.com", 443}, {"94.140.14.14", "dns.adguard-dns.com", 443},
    {"8.8.4.4", "dns.google", 443}, {"1.0.0.1", "cloudflare-dns.com", 443}, {"94.140.15.15", "dns.adguard-dns.com", 443},
};
static int NS = sizeof(SV) / sizeof(*SV);
static mbedtls_ssl_context ssl; static mbedtls_ssl_config conf; static mbedtls_x509_crt ca;
static mbedtls_entropy_context ent; static mbedtls_ctr_drbg_context rng;
static int ready, live, cur; static SOCKET fd = INVALID_SOCKET;
static DWORD t_end;

static int left(void) { int l = (int)(t_end - GetTickCount()); return l > 0 ? l : 0; }
static int waitfd(int wr)
{
    fd_set s; FD_ZERO(&s); FD_SET(fd, &s); int l = left();
    struct timeval tv = { l / 1000, l % 1000 * 1000 };
    return l && select(0, wr ? NULL : &s, wr ? &s : NULL, NULL, &tv) > 0;
}
static int tx(void *c, const unsigned char *b, size_t n)
{
    (void)c;
    for (;;) { int k = send(fd, (const char *)b, (int)n, 0); if (k >= 0) return k;
        if (WSAGetLastError() != WSAEWOULDBLOCK || !waitfd(1)) return -1; }
}
static int rx(void *c, unsigned char *b, size_t n)
{
    (void)c;
    if (!waitfd(0)) return -1;
    int k = recv(fd, (char *)b, (int)n, 0);
    return k < 0 ? -1 : k;
}
static void drop(void)
{
    if (live) mbedtls_ssl_session_reset(&ssl);
    if (fd != INVALID_SOCKET) closesocket(fd);
    fd = INVALID_SOCKET; live = 0;
}
static int setup(void)
{
    if (ready) return ready > 0 ? 0 : -1;
    ready = -1;
    mbedtls_ssl_init(&ssl); mbedtls_ssl_config_init(&conf); mbedtls_x509_crt_init(&ca);
    mbedtls_entropy_init(&ent); mbedtls_ctr_drbg_init(&rng);
    if (mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &ent, NULL, 0)) return -1;
    if (mbedtls_x509_crt_parse(&ca, (const unsigned char *)ROOTS, sizeof(ROOTS)) < 0) return -1;
    const char *t = getenv("LB_DOH"), *tc = getenv("LB_DOHCA"); /* ip:port and CA file, for tests */
    if (t) {
        static char ip[64]; SV[0].ip = ip; NS = 1;
        sscanf(t, "%63[^:]:%d", ip, &SV[0].port);
        FILE *f = tc ? fopen(tc, "rb") : NULL;
        if (f) { static unsigned char p[8000]; int n = fread(p, 1, 7999, f); fclose(f); p[n] = 0; mbedtls_x509_crt_parse(&ca, p, n + 1); }
    }
    if (mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT)) return -1;
    static const char *alpn[] = { "http/1.1", NULL };
    mbedtls_ssl_conf_alpn_protocols(&conf, alpn);
    mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_OPTIONAL); /* the real check is in handshake() */
    mbedtls_ssl_conf_ca_chain(&conf, &ca, NULL);
    mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &rng);
    if (mbedtls_ssl_setup(&ssl, &conf)) return -1;
    mbedtls_ssl_set_bio(&ssl, NULL, tx, rx, NULL);
    ready = 1;
    return 0;
}
static int handshake(int i)
{
    int r; uint32_t fl = 1;
    live = 1; cur = i;
    do r = mbedtls_ssl_handshake(&ssl); while (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE);
    mbedtls_x509_crt *peer = r ? NULL : (mbedtls_x509_crt *)mbedtls_ssl_get_peer_cert(&ssl);
    if (peer && !mbedtls_x509_crt_verify(peer, &ca, NULL, SV[i].name, &fl, NULL, NULL) && !fl) {
        if (getenv("LB_DEBUG")) fprintf(stderr, "doh: %s ok\n", SV[i].ip);
        return 0;
    }
    if (getenv("LB_DEBUG")) fprintf(stderr, "doh: %s failed, tls=-0x%x cert=0x%x\n", SV[i].ip, -r, (unsigned)fl);
    drop();
    return -1;
}
/* connect to all at once, use the first that proves who it is */
static int open_any(void)
{
    SOCKET s[8]; int n = 0;
    for (int i = 0; i < NS; i++) {
        struct sockaddr_in a = {0}; unsigned long nb = 1;
        a.sin_family = AF_INET; a.sin_port = htons(SV[i].port); a.sin_addr.s_addr = inet_addr(SV[i].ip);
        s[i] = socket(AF_INET, SOCK_STREAM, 0);
        if (s[i] == INVALID_SOCKET) continue;
        ioctlsocket(s[i], FIONBIO, &nb); connect(s[i], (struct sockaddr *)&a, sizeof(a)); n++;
    }
    int ok = -1; DWORD hard = t_end;
    while (n > 0 && ok) {
        fd_set w, e; FD_ZERO(&w); FD_ZERO(&e);
        for (int i = 0; i < NS; i++) if (s[i] != INVALID_SOCKET) { FD_SET(s[i], &w); FD_SET(s[i], &e); }
        t_end = hard; int l = left(); struct timeval tv = { l / 1000, l % 1000 * 1000 };
        if (!l || select(0, NULL, &w, &e, &tv) <= 0) break;
        for (int i = 0; i < NS && ok; i++) if (s[i] != INVALID_SOCKET) {
            if (FD_ISSET(s[i], &e)) { closesocket(s[i]); s[i] = INVALID_SOCKET; n--; }
            else if (FD_ISSET(s[i], &w)) {
                fd = s[i]; s[i] = INVALID_SOCKET; n--;
                t_end = GetTickCount() + 2000; if ((int)(hard - t_end) < 0) t_end = hard;
                ok = handshake(i);
            }
        }
    }
    for (int i = 0; i < NS; i++) if (s[i] != INVALID_SOCKET) closesocket(s[i]);
    t_end = hard;
    return ok;
}
static int http(const unsigned char *q, int qn, unsigned char *b, int bn)
{
    static char m[8192]; int n = snprintf(m, 600, "POST /dns-query HTTP/1.1\r\nHost: %s\r\nAccept: application/dns-message\r\n"
        "Content-Type: application/dns-message\r\nContent-Length: %d\r\n\r\n", SV[cur].name, qn);
    memcpy(m + n, q, qn); n += qn;
    for (int o = 0; o < n; ) { int k = mbedtls_ssl_write(&ssl, (unsigned char *)m + o, n - o); if (k <= 0) return -1; o += k; }
    int got = 0;
    for (;;) {
        int k = mbedtls_ssl_read(&ssl, (unsigned char *)m + got, sizeof(m) - 1 - got);
        if (k <= 0) return -1;
        got += k; m[got] = 0;
        char *body = strstr(m, "\r\n\r\n");
        if (!body) { if (got > 7000) return -1; continue; }
        body += 4;
        if (strncmp(m, "HTTP/1.1 200", 12)) return -1;
        int len = -1;
        for (char *p = m; p && p < body; p = strstr(p, "\r\n"), p = p ? p + 2 : p)
            if (!strnicmp(p, "content-length:", 15)) len = atoi(p + 15);
        if (len < 12 || len > bn || len > 6000) return -1;
        if (m + got - body < len) continue;
        memcpy(b, body, len);
        return len;
    }
}
int doh_query(const unsigned char *q, int qn, unsigned char *b, int bn)
{
    if (setup()) return -1;
    if (live) {
        t_end = GetTickCount() + 2000;
        int n = http(q, qn, b, bn);
        if (n > 0) return n;
        drop();
    }
    t_end = GetTickCount() + 6000;
    if (open_any()) return -1;
    int n = http(q, qn, b, bn);
    if (n <= 0) drop();
    return n;
}
