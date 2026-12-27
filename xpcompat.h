/* Replacements for calls that Windows XP does not have. */
#ifndef XPCOMPAT_H
#define XPCOMPAT_H
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
int xp_poll(struct pollfd *f, int n, int ms);
long xp_ms(void);
int xp_pton(int af, const char *s, void *out);
const char *xp_ntop(int af, const void *in, char *out, size_t n);
int lb_resolve(const char *host, struct sockaddr_in *out);
extern int lb_only_encrypted;
int doh_query(const unsigned char *q, int qn, unsigned char *b, int bn);
void lb_next_way(void);
/* front.c */
int front_key(const wchar_t *file, char pin[64]);           /* makes the key if there is none, gives its fingerprint */
int front_start(int port, int plain_port, const wchar_t *file);
extern const wchar_t *lb_update_dir;                         /* data\\update */
int update_unpack(const unsigned char *b, int n);            /* update.c */
int update_flag(const wchar_t *name);
extern int front_mode;                                      /* 0 = pass on, 1 = another name, 2 = no name */
const char *lb_roots(int *len);
extern CRITICAL_SECTION lb_dns_lock;
void lb_best_group(int id);
#undef inet_pton
#undef inet_ntop
#define inet_pton xp_pton
#define inet_ntop(a,b,c,d) xp_ntop(a,b,c,d)
#endif
