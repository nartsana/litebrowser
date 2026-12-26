/* Replacements for calls that Windows XP does not have. */
#ifndef XPCOMPAT_H
#define XPCOMPAT_H
#include <winsock2.h>
#include <ws2tcpip.h>
int xp_poll(struct pollfd *f, int n, int ms);
long xp_ms(void);
int xp_pton(int af, const char *s, void *out);
const char *xp_ntop(int af, const void *in, char *out, size_t n);
int lb_resolve(const char *host, struct sockaddr_in *out);
extern int lb_only_encrypted;
int doh_query(const unsigned char *q, int qn, unsigned char *b, int bn);
void lb_next_way(void);
void lb_best_group(int id);
#undef inet_pton
#undef inet_ntop
#define inet_pton xp_pton
#define inet_ntop(a,b,c,d) xp_ntop(a,b,c,d)
#endif
