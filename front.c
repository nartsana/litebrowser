/* Video servers under another name.
   The provider's filter drops connections whose first packet names "...googlevideo.com", while the servers themselves do not
   care about that name. A browser cannot change it, so the connection is made here: browser <-TLS-> this program <-TLS-> server.
   The key for the browser side is made on this computer and never leaves it; the server's certificate is checked as usual
   against the real name. */
#include "xpcompat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mbedtls/ssl.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/sha256.h"
#include "mbedtls/base64.h"

int front_mode;
static int plain; static unsigned char key[300], crt[1200]; static int keyn, crtn;
static mbedtls_x509_crt roots; static CRITICAL_SECTION chk; static int dbg;

struct rnd { mbedtls_entropy_context e; mbedtls_ctr_drbg_context r; };
static int rnd_init(struct rnd *x)
{
    mbedtls_entropy_init(&x->e); mbedtls_ctr_drbg_init(&x->r);
    return mbedtls_ctr_drbg_seed(&x->r, mbedtls_entropy_func, &x->e, NULL, 0);
}
static void rnd_free(struct rnd *x) { mbedtls_ctr_drbg_free(&x->r); mbedtls_entropy_free(&x->e); }

int front_key(const wchar_t *file, char pin[64])
{
    static struct rnd x; mbedtls_pk_context k; unsigned char b[300], h[32]; size_t n; DWORD w = 0; int r = -1;
    mbedtls_pk_init(&k);
    if (rnd_init(&x)) goto end;
    HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { ReadFile(f, b, sizeof(b), &w, NULL); CloseHandle(f); }
    if (!w || mbedtls_pk_parse_key(&k, b, w, NULL, 0)) {
        mbedtls_pk_free(&k); mbedtls_pk_init(&k);
        if (mbedtls_pk_setup(&k, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) ||
            mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(k), mbedtls_ctr_drbg_random, &x.r)) goto end;
        int m = mbedtls_pk_write_key_der(&k, b, sizeof(b));
        if (m <= 0) goto end;
        f = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) goto end;
        WriteFile(f, b + sizeof(b) - m, m, &w, NULL); CloseHandle(f);
        if ((int)w != m) goto end;
    }
    int m = mbedtls_pk_write_pubkey_der(&k, b, sizeof(b));
    if (m <= 0 || mbedtls_sha256_ret(b + sizeof(b) - m, m, h, 0) || mbedtls_base64_encode((unsigned char *)pin, 64, &n, h, 32)) goto end;
    r = 0;
end:
    mbedtls_pk_free(&k); rnd_free(&x);
    return r;
}

static int make_cert(struct rnd *x)
{
    mbedtls_pk_context k; mbedtls_x509write_cert c; mbedtls_mpi s; int r = -1;
    static const unsigned char san[] = "\x30\x13\x82\x11*.googlevideo.com";
    mbedtls_pk_init(&k); mbedtls_x509write_crt_init(&c); mbedtls_mpi_init(&s);
    if (!mbedtls_pk_parse_key(&k, key, keyn, NULL, 0) && !mbedtls_mpi_fill_random(&s, 8, mbedtls_ctr_drbg_random, &x->r)) {
        mbedtls_x509write_crt_set_version(&c, MBEDTLS_X509_CRT_VERSION_3);
        mbedtls_x509write_crt_set_md_alg(&c, MBEDTLS_MD_SHA256);
        mbedtls_x509write_crt_set_subject_key(&c, &k); mbedtls_x509write_crt_set_issuer_key(&c, &k);
        mbedtls_x509write_crt_set_serial(&c, &s);
        if (!mbedtls_x509write_crt_set_subject_name(&c, "CN=LiteBrowser video") && !mbedtls_x509write_crt_set_issuer_name(&c, "CN=LiteBrowser video") &&
            !mbedtls_x509write_crt_set_validity(&c, "20010101000000", "20491231235959") &&
            !mbedtls_x509write_crt_set_extension(&c, "\x55\x1d\x11", 3, 0, san, sizeof(san) - 1)) {
            int m = mbedtls_x509write_crt_der(&c, crt, sizeof(crt), mbedtls_ctr_drbg_random, &x->r);
            if (m > 0) { memmove(crt, crt + sizeof(crt) - m, m); crtn = m; r = 0; }
        }
    }
    mbedtls_mpi_free(&s); mbedtls_x509write_crt_free(&c); mbedtls_pk_free(&k);
    return r;
}

/* ---- sockets: always non-blocking, waits have a limit ---- */
static int ready(SOCKET s, int wr, int ms)
{
    fd_set f, e; struct timeval tv = { ms / 1000, ms % 1000 * 1000 };
    FD_ZERO(&f); FD_ZERO(&e); FD_SET(s, &f); FD_SET(s, &e);
    return select(0, wr ? NULL : &f, wr ? &f : NULL, &e, &tv) > 0 && FD_ISSET(s, &f);
}
static int tx(void *c, const unsigned char *b, size_t n)
{
    SOCKET s = *(SOCKET *)c;
    for (;;) { int k = send(s, (const char *)b, (int)n, 0); if (k >= 0) return k;
        if (WSAGetLastError() != WSAEWOULDBLOCK || !ready(s, 1, 60000)) return -1; }
}
static int rx(void *c, unsigned char *b, size_t n)
{
    int k = recv(*(SOCKET *)c, (char *)b, (int)n, 0);
    return k >= 0 ? k : WSAGetLastError() == WSAEWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_READ : -1;
}
static int get(SOCKET s, void *b, int n)
{
    for (int o = 0; o < n; ) { if (!ready(s, 0, 10000)) return -1; int k = recv(s, (char *)b + o, n - o, 0); if (k <= 0) return -1; o += k; }
    return 0;
}
static SOCKET dial(struct sockaddr_in *a, int ms)
{
    unsigned long nb = 1; int one = 1; SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) return s;
    ioctlsocket(s, FIONBIO, &nb); setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&one, sizeof(one));
    connect(s, (struct sockaddr *)a, sizeof(*a));
    if (ready(s, 1, ms)) return s;
    closesocket(s); return INVALID_SOCKET;
}
static int shake(mbedtls_ssl_context *t, SOCKET s, int ms)
{
    DWORD end = GetTickCount() + ms;
    for (;;) {
        int r = mbedtls_ssl_handshake(t);
        if (r != MBEDTLS_ERR_SSL_WANT_READ) return r;
        int l = (int)(end - GetTickCount());
        if (l <= 0 || !ready(s, 0, l)) return MBEDTLS_ERR_SSL_TIMEOUT;
    }
}
static int put(mbedtls_ssl_context *t, const unsigned char *b, int n)
{
    for (int o = 0; o < n; ) { int k = mbedtls_ssl_write(t, b + o, n - o); if (k <= 0) return -1; o += k; }
    return 0;
}

struct conn { SOCKET c, u; struct rnd x; mbedtls_ssl_context ct, ut; mbedtls_ssl_config cc, uc; mbedtls_x509_crt crt; mbedtls_pk_context pk; unsigned char b[16384]; };

/* bytes as they are, through the other ways */
static void relay(struct conn *z, const unsigned char *req, int n)
{
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_port = htons(plain); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if ((z->u = dial(&a, 5000)) == INVALID_SOCKET) return;
    if (tx(&z->u, (const unsigned char *)"\5\1\0", 3) != 3 || get(z->u, z->b, 2) || tx(&z->u, req, n) != n) return;
    for (;;) {
        fd_set r; struct timeval tv = { 300, 0 };
        FD_ZERO(&r); FD_SET(z->c, &r); FD_SET(z->u, &r);
        if (select(0, &r, NULL, NULL, &tv) <= 0) return;
        for (int i = 0; i < 2; i++) {
            SOCKET s = i ? z->u : z->c, d = i ? z->c : z->u;
            if (!FD_ISSET(s, &r)) continue;
            int k = recv(s, (char *)z->b, sizeof(z->b), 0);
            if (k <= 0) return;
            for (int o = 0; o < k; ) { int w = tx(&d, z->b + o, k - o); if (w <= 0) return; o += w; }
        }
    }
}

static void renamed(struct conn *z, const char *host, int port)
{
    static const char *alpn[] = { "http/1.1", NULL };
    struct sockaddr_in a; uint32_t fl = 1; int r;
    if (lb_resolve(host, &a)) {
        struct hostent *h = gethostbyname(host);
        if (lb_only_encrypted || !h) return;
        memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; memcpy(&a.sin_addr, h->h_addr_list[0], 4);
    }
    a.sin_port = htons(port);
    if (rnd_init(&z->x) || (z->u = dial(&a, 8000)) == INVALID_SOCKET) { if (dbg) fprintf(stderr, "front: %s no connection\n", host); return; }
    /* the server first: if it does not answer, the browser sees a failed connection and not a broken one */
    if (mbedtls_ssl_config_defaults(&z->uc, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT)) return;
    mbedtls_ssl_conf_rng(&z->uc, mbedtls_ctr_drbg_random, &z->x.r);
    mbedtls_ssl_conf_authmode(&z->uc, MBEDTLS_SSL_VERIFY_NONE);     /* checked just below, against the real name */
    mbedtls_ssl_conf_alpn_protocols(&z->uc, alpn);
    if (mbedtls_ssl_setup(&z->ut, &z->uc) || (front_mode == 1 && mbedtls_ssl_set_hostname(&z->ut, "www.google.com"))) return;
    mbedtls_ssl_set_bio(&z->ut, &z->u, tx, rx, NULL);
    r = shake(&z->ut, z->u, 8000);
    mbedtls_x509_crt *peer = r ? NULL : (mbedtls_x509_crt *)mbedtls_ssl_get_peer_cert(&z->ut);
    if (peer) { EnterCriticalSection(&chk); r = mbedtls_x509_crt_verify(peer, &roots, NULL, host, &fl, NULL, NULL); LeaveCriticalSection(&chk); }
    if (dbg) fprintf(stderr, "front: %s mode %d tls=-0x%x cert=0x%x\n", host, front_mode, -r, (unsigned)fl);
    if (r || fl) return;

    if (mbedtls_x509_crt_parse_der(&z->crt, crt, crtn) || mbedtls_pk_parse_key(&z->pk, key, keyn, NULL, 0) ||
        mbedtls_ssl_config_defaults(&z->cc, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT)) return;
    mbedtls_ssl_conf_rng(&z->cc, mbedtls_ctr_drbg_random, &z->x.r);
    mbedtls_ssl_conf_alpn_protocols(&z->cc, alpn);
    if (mbedtls_ssl_conf_own_cert(&z->cc, &z->crt, &z->pk) || mbedtls_ssl_setup(&z->ct, &z->cc)) return;
    mbedtls_ssl_set_bio(&z->ct, &z->c, tx, rx, NULL);
    if ((r = shake(&z->ct, z->c, 10000))) { if (dbg) fprintf(stderr, "front: browser side -0x%x\n", -r); return; }
    for (;;) {
        fd_set f; struct timeval tv = { 300, 0 }; int more = 0;
        for (int i = 0; i < 2; i++) {
            mbedtls_ssl_context *s = i ? &z->ut : &z->ct, *d = i ? &z->ct : &z->ut;
            int k = mbedtls_ssl_read(s, z->b, sizeof(z->b));
            if (k == MBEDTLS_ERR_SSL_WANT_READ) continue;
            if (k <= 0 || put(d, z->b, k)) { mbedtls_ssl_close_notify(d); return; }
            more = 1;
        }
        if (more) continue;
        FD_ZERO(&f); FD_SET(z->c, &f); FD_SET(z->u, &f);
        if (select(0, &f, NULL, NULL, &tv) <= 0) return;
    }
}

/* Requests of our own pages: "http://ask.litebrowser.invalid/update" with the new files, "/restart".
   The browser itself writes the Origin line, so no web site can pass for our extension. */
static void ask(struct conn *z)
{
    static const char own[] = "\r\norigin: chrome-extension://phnolnmegmagbfgnmieefcjohbdldoij\r\n"; static LONG busy;
    char *h = (char *)z->b, *e = NULL; int n = 0, len = -1; const char *ans = "bad";
    while (!e && n < 8000) {
        if (!ready(z->c, 0, 10000)) return;
        int k = recv(z->c, h + n, 8000 - n, 0); if (k <= 0) return;
        n += k; h[n] = 0; e = strstr(h, "\r\n\r\n");
    }
    if (!e) return;
    int head = (int)(e - h) + 4; char low[8001]; memcpy(low, h, head); low[head] = 0; strlwr(low);
    char *l = strstr(low, "\r\ncontent-length:"); if (l) len = atoi(l + 17);
    if (strstr(low, own) && !strncmp(h, "POST /", 6)) {
        if (!strncmp(h, "POST /restart ", 14)) ans = update_flag(L"restart") ? "bad" : "ok";
        else if (!strncmp(h, "POST /hello ", 12)) ans = "ok";
        else if (!strncmp(h, "POST /update ", 13) && len > 0 && len <= 20000000 && !InterlockedExchange(&busy, 1)) {
            unsigned char *b = malloc(len); int o = n - head; if (o > len) o = len;
            if (b) { memcpy(b, h + head, o); if (!get(z->c, b + o, len - o) && !update_unpack(b, len)) ans = "ok"; free(b); }
            InterlockedExchange(&busy, 0);
        }
    }
    char r[200]; int m = snprintf(r, sizeof(r), "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %d\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n%s", (int)strlen(ans), ans);
    tx(&z->c, (unsigned char *)r, m); shutdown(z->c, SD_SEND); Sleep(200);
}

static DWORD WINAPI serve(void *p)
{
    struct conn *z = p; unsigned char q[300]; char host[256]; int n;
    if (get(z->c, q, 2) || q[0] != 5 || get(z->c, q + 2, q[1]) || tx(&z->c, (const unsigned char *)"\5\0", 2) != 2 ||
        get(z->c, q, 5) || q[1] != 1 || q[3] != 3 || get(z->c, q + 5, q[4] + 2)) goto end;    /* only "connect to this name" */
    n = q[4]; memcpy(host, q + 5, n); host[n] = 0;
    int port = q[5 + n] << 8 | q[6 + n];
    if (!stricmp(host, "ask.litebrowser.invalid")) { if (tx(&z->c, (const unsigned char *)"\5\0\0\1\0\0\0\0\0\0", 10) == 10) ask(z); goto end; }
    if (!front_mode) { relay(z, q, n + 7); goto end; }
    if (n < 16 || stricmp(host + n - 16, ".googlevideo.com") || port != 443) { relay(z, q, n + 7); goto end; }
    if (tx(&z->c, (const unsigned char *)"\5\0\0\1\0\0\0\0\0\0", 10) == 10) renamed(z, host, port);
end:
    mbedtls_ssl_free(&z->ct); mbedtls_ssl_free(&z->ut); mbedtls_ssl_config_free(&z->cc); mbedtls_ssl_config_free(&z->uc);
    mbedtls_x509_crt_free(&z->crt); mbedtls_pk_free(&z->pk); rnd_free(&z->x);
    closesocket(z->c); if (z->u != INVALID_SOCKET) closesocket(z->u);
    free(z);
    return 0;
}
static DWORD WINAPI listener(void *p)
{
    SOCKET l = (SOCKET)(UINT_PTR)p;
    for (;;) {
        SOCKET c = accept(l, NULL, NULL); unsigned long nb = 1; int one = 1;
        if (c == INVALID_SOCKET) { Sleep(50); continue; }
        struct conn *z = calloc(1, sizeof(*z));
        if (!z) { closesocket(c); continue; }
        ioctlsocket(c, FIONBIO, &nb); setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (char *)&one, sizeof(one));
        z->c = c; z->u = INVALID_SOCKET;
        mbedtls_ssl_init(&z->ct); mbedtls_ssl_init(&z->ut); mbedtls_ssl_config_init(&z->cc); mbedtls_ssl_config_init(&z->uc);
        mbedtls_x509_crt_init(&z->crt); mbedtls_pk_init(&z->pk); mbedtls_entropy_init(&z->x.e); mbedtls_ctr_drbg_init(&z->x.r);
        HANDLE t = CreateThread(NULL, 262144, serve, z, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
        if (t) CloseHandle(t); else { closesocket(c); free(z); }
    }
    return 0;
}
int front_start(int port, int plain_port, const wchar_t *file)
{
    static struct rnd x; DWORD w = 0; int n, one = 1; const char *r = lb_roots(&n), *ca = getenv("LB_DOHCA");
    plain = plain_port; dbg = getenv("LB_DEBUG") != NULL; InitializeCriticalSection(&chk);
    HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { ReadFile(f, key, sizeof(key), &w, NULL); CloseHandle(f); }
    keyn = w;
    mbedtls_x509_crt_init(&roots);
    if (!w || rnd_init(&x) || make_cert(&x) || mbedtls_x509_crt_parse(&roots, (const unsigned char *)r, n) < 0) front_mode = 0;
    if (ca) { FILE *t = fopen(ca, "rb"); static unsigned char p[8000]; if (t) { int k = fread(p, 1, 7999, t); fclose(t); mbedtls_x509_crt_parse(&roots, p, k + 1); } }   /* tests */
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(l, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&one, sizeof(one));
    if (bind(l, (struct sockaddr *)&a, sizeof(a)) || listen(l, 50)) return -1;
    HANDLE t = CreateThread(NULL, 0, listener, (void *)(UINT_PTR)l, 0, NULL);
    if (t) CloseHandle(t);
    return t ? 0 : -1;
}
