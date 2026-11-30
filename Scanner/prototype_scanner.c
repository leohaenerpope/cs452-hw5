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


void sc_init(Scanner *s, const char *seps, size_t n);
void sc_set_seps(Scanner *s, const char *seps, size_t n);
int  sc_set_data(Scanner *s, const char *d, size_t n);
long sc_read(Scanner *s, char *out, size_t count);
void sc_free(Scanner *s);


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

#define S(x) x, sizeof(x)-1

static int fails;

static void check(const char *name, const char *seps, size_t nseps,
                  const char *data, size_t dlen, size_t count,
                  const char *expect, size_t elen) {
    Scanner s;
    char out[4096], res[4096];
    size_t rl = 0;

    sc_init(&s, seps, nseps);
    if (sc_set_data(&s, data, dlen)) {
        printf("FAIL %s: set_data\n", name); fails++; return;
    }
    for (long r; rl + count < sizeof res && (r = sc_read(&s, out, count)) != -1;) {
        if (r == 0) res[rl++] = '|';
        else { memcpy(res + rl, out, r); rl += r; }
    }
    sc_free(&s);

    if (rl == elen && !memcmp(res, expect, elen)) printf("PASS %s\n", name);
    else {
        printf("FAIL %s: got '", name);
        for (size_t i = 0; i < rl; i++)
            printf(res[i] >= 32 && res[i] < 127 ? "%c" : "\\x%02x", (unsigned char)res[i]);
        printf("'\n");
        fails++;
    }
}

int main(void) {
    check("basic",          S(":"), S("a:bc"),   100, S("a|bc|"));
    check("tiny reads",     S(":"), S("a:bc"),     1, S("a|bc|"));
    check("no separators",  S(":"), S("abc"),    100, S("abc|"));
    check("no seps, 1-byte",S(":"), S("abc"),      1, S("abc|"));
    check("token == count", S(":"), S("abc"),      3, S("abc|"));
    check("token > count",  S(":"), S("abcde"),    2, S("abcde|"));
    check("empty data",     S(":"), S(""),       100, S(""));
    check("only sep",       S(":"), S(":"),      100, S("|"));
    check("two seps",       S(":"), S("::"),     100, S("||"));
    check("double sep",     S(":"), S("a::b"),   100, S("a||b|"));
    check("leading sep",    S(":"), S(":a"),     100, S("|a|"));
    check("trailing sep",   S(":"), S("a:"),     100, S("a|"));
    check("single char",    S(":"), S("a"),      100, S("a|"));
    check("multi seps", S(" :\t\n"), S("a b:c\td\ne"), 100, S("a|b|c|d|e|"));
    check("replaced defaults", S("x"), S("axb:c"),  100, S("a|b:c|"));
    check("NUL as sep",      S("\0"),   S("a\0b"),     100, S("a|b|"));
    check("NUL in data",     S(":"),    S("a\0b:c"),   100, S("a\0b|c|"));
    check("NUL in both",     S(":\0"),  S("a:b\0c\0"), 100, S("a|b|c|"));
    check("NUL data, 1-byte",S(":"),    S("a\0b"),       1, S("a\0b|"));
    check("all NUL data",    S(":"),    S("\0\0\0"),   100, S("\0\0\0|"));
    check("0xff sep",  S("\xff"), S("a\xff" "b"), 100, S("a|b|"));
    check("high data", S(":"),    S("\xe9:\xff"), 100, S("\xe9|\xff|"));

    printf("%d failure%s\n", fails, fails == 1 ? "" : "s");
    return fails != 0;
}
