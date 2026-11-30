// gcc -o TestScanner TestScanner.c -g -Wall
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>

#define S(x) x, sizeof(x)-1

static int fails;

/* seps==NULL keeps the default separators. Result is built with an
   explicit length, so NUL bytes are safe. Zeros print as '|'. */
static void check(const char *name, const char *seps, size_t nseps, const char *data, size_t dlen, size_t count, const char *expect, size_t elen) {
    char res[4096], buf[4096];
    size_t rl = 0;
    int fd = open("/dev/Scanner", O_RDWR);
    if (fd < 0) { perror("open"); fails++; return; }
    if (seps) {
        ioctl(fd, 0, 0);
        write(fd, seps, nseps);
    }
    write(fd, data, dlen);
    for (long r; rl < sizeof res - 1 && (r = read(fd, buf, count)) >= 0;) {
        if (r == 0) res[rl++] = '|';
        else { memcpy(res + rl, buf, r); rl += r; }
    }
    close(fd);
    if (rl == elen && !memcmp(res, expect, elen)) printf("PASS %s\n", name);
    else {
        printf("FAIL %s: got '", name);
        for (size_t i = 0; i < rl; i++)
            printf(res[i] >= 32 && res[i] < 127 ? "%c" : "\\x%02x", (unsigned char)res[i]);
        printf("'\n");
        fails++;
    }
    if (seps && (ioctl(fd, 0, 0) || write(fd, seps, nseps) != (ssize_t)nseps)) {
        printf("FAIL %s: separator setup\n", name); fails++; close(fd); return;
    }
    if (write(fd, data, dlen) != (ssize_t)dlen) {
        printf("FAIL %s: data write\n", name); fails++; close(fd); return;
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
