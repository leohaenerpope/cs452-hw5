#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

typedef struct {
  unsigned char sep[256];  /* sep[c] != 0 means c is a separator */
  char *data;              /* NOT a C string: use len, never strlen */
  size_t len;
  size_t pos;              /* next unread byte in data */
  int owe_end;             /* last token hit end of data; still owe a 0 */  
} Scanner;

void sc_init(Scanner *s, const char *seps, size_t n) { /* default seps */
    memset(s, 0, sizeof(*s));
    sc_set_seps(s, seps, n);
}
void sc_set_seps(Scanner *s, const char *seps, size_t n) {
    memset(s->sep, 0, sizeof(s->sep));
    for (size_t i = 0; i < n; i++) {
        s->sep[(unsigned char) seps[i]] = 1;
    }
}
int  sc_set_data(Scanner *s, const char *d, size_t n) { /* 0 ok, -1 alloc fail */
    char *p = NULL;
    if (n > 0) {
        p = malloc(n);
        if (!p) return -1;
        memcpy(p, d, n);
    }
    free(s->data);
    s->data = p;
    s->len = n;
    s->pos = 0;
    s->owe_end = 0;
    return 0;
} 
long sc_read(Scanner *s, char *out, size_t count) { /* >0, 0, or -1 */
    if (count == 0) return 0;
    if (s->pos == s->len && !s->owe_end) return -1;
    size_t n = 0;
    while (s->pos < s->len && n < count && !s->sep[(unsigned char)s->data[s->pos]])
        out[n++] = s->data[s->pos++];
    if (n > 0) {
        if (s->pos == s->len) s->owe_end = 1;
        return n;
    }
    if (s->pos < s->len) {
        s->pos++;
        return 0;
    }
    s->owe_end = 0;
    return 0;
}      
void sc_free(Scanner *s) {
    free(s->data);
    s->data = NULL;
    s->len = s->pos = 0;
}
