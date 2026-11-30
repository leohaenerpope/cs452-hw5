#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <stdlib.h>

#define S(x) x, sizeof(x)-1

static int fails;

/* seps==NULL keeps the default separators. Result is built with an
   explicit length, so NUL bytes are safe. Zeros print as '|'. */
static void check(const char *name, const char *seps, size_t nseps, const char *data, size_t dlen, size_t count, const char *expect, size_t elen) {
    char res[4096], buf[4096];
    size_t rl = 0;
    int fd = open("/dev/Scanner", O_RDWR);
    if (fd < 0) { perror("open"); fails++; return; }

    if (seps && (ioctl(fd, 0, 0) || write(fd, seps, nseps) != (ssize_t)nseps)) {
        printf("FAIL %s: separator setup\n", name); fails++; close(fd); return;
    }
    if (write(fd, data, dlen) != (ssize_t)dlen) {
        printf("FAIL %s: data write\n", name); fails++; close(fd); return;
    }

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
}

// Other helpers for testing
static void report(const char *name, int ok) {
  printf("%s %s\n", ok ? "PASS" : "FAIL", name);
  if (!ok) fails++;
}
static int opens(void) { return open("/dev/Scanner", O_RDWR); }
static void setseps(int fd, const char *s, size_t n) {
  ioctl(fd, 0, 0);
  write(fd, s, n);
}
static int same(const char *got, size_t gl, const char *want, size_t wl) {
  return gl == wl && !memcmp(got, want, wl);
}

// quick scan for tests returning bytes in res
static size_t scan_all(int fd, size_t count, char *res, size_t cap) {
  char buf[4096];
  size_t rl = 0;
  long r;
  while (rl + count < cap && (r = read(fd, buf, count)) >= 0) {
    if (r == 0) res[rl++] = '|';
    else { memcpy(res + rl, buf, r); rl += r; }
  }
  return rl;
}



static void run_special_tests(void) {
  char res[4096], buf[64];
  size_t n;
  int fd, a, b;

  /* 1. default separators (space, tab, newline, colon) */
  fd = opens();
  write(fd, S("a b\tc\nd:e"));
  n = scan_all(fd, 100, res, sizeof res);
  report("default separators", same(res, n, S("a|b|c|d|e|")));
  close(fd);

  /* 2. two opens at once, interleaved, different separators and
        data containing the other scanner's separator */
  a = opens(); b = opens();
  setseps(a, S(":"));
  setseps(b, S(","));
  write(a, S("p,q:r"));
  write(b, S("p,q:r"));
  {
    char ra[64], rb[64];
    size_t la = 0, lb = 0;
    long x, y;
    int da = 0, db = 0;
    while (!da || !db) {
      if (!da) {
        x = read(a, buf, 100 > sizeof buf ? sizeof buf : 100);
        if (x < 0) da = 1; else if (x == 0) ra[la++] = '|';
        else { memcpy(ra + la, buf, x); la += x; }
      }
      if (!db) {
        y = read(b, buf, sizeof buf);
        if (y < 0) db = 1; else if (y == 0) rb[lb++] = '|';
        else { memcpy(rb + lb, buf, y); lb += y; }
      }
    }
    report("two opens: a splits on ':'", same(ra, la, S("p,q|r|")));
    report("two opens: b splits on ','", same(rb, lb, S("p|q:r|")));
  }
  close(a); close(b);

  /* 3. writes are not cumulative */
  fd = opens();
  write(fd, S("a:b"));
  write(fd, S("c:d"));
  n = scan_all(fd, 100, res, sizeof res);
  report("writes not cumulative", same(res, n, S("c|d|")));
  close(fd);

  /* 4. re-write mid-scan restarts on the new data */
  fd = opens();
  write(fd, S("abc:def"));
  read(fd, buf, 1);                      /* consume "a" */
  write(fd, S("x:y"));
  n = scan_all(fd, 100, res, sizeof res);
  report("rewrite mid-scan", same(res, n, S("x|y|")));
  close(fd);

  /* 5. read before any write: -1 with ENODATA, no crash */
  fd = opens();
  errno = 0;
  report("read before write",
         read(fd, buf, sizeof buf) == -1 && errno == ENODATA);
  close(fd);

  /* 6. invalid ioctl fails and changes nothing */
  fd = opens();
  errno = 0;
  int bad = ioctl(fd, 1, 0);
  int e = errno;
  write(fd, S("a:b"));                   /* must be treated as data */
  n = scan_all(fd, 100, res, sizeof res);
  report("invalid ioctl",
         bad == -1 && e == ENOTTY && same(res, n, S("a|b|")));
  close(fd);

  /* 7. zero-length read does not disturb state */
  fd = opens();
  write(fd, S("ab:c"));
  int z = read(fd, buf, 0);
  n = scan_all(fd, 100, res, sizeof res);
  report("zero-length read", z == 0 && same(res, n, S("ab|c|")));
  close(fd);

  /* 8. zero-length writes */
  fd = opens();
  int w1 = write(fd, "", 0);             /* empty data */
  report("zero-length data write",
         w1 == 0 && read(fd, buf, sizeof buf) == -1);
  ioctl(fd, 0, 0);
  int w2 = write(fd, "", 0);             /* empty separator set */
  write(fd, S("a:b"));
  n = scan_all(fd, 100, res, sizeof res);
  report("zero-length separator write (no separators)",
         w2 == 0 && same(res, n, S("a:b|")));
  close(fd);

  /* 9. separators persist across data writes */
  fd = opens();
  setseps(fd, S(","));
  write(fd, S("a,b"));
  n = scan_all(fd, 100, res, sizeof res);
  int ok1 = same(res, n, S("a|b|"));
  write(fd, S("c,d"));
  n = scan_all(fd, 100, res, sizeof res);
  report("separators persist", ok1 && same(res, n, S("c|d|")));
  close(fd);

  /* 10. large data: 10000 tokens of 9 bytes, 100000 bytes total */
  {
    size_t total = 100000, i, zeros = 0, bytes = 0;
    char *big = malloc(total), *out = malloc(2 * total);
    if (!big || !out) { report("large data (malloc)", 0); }
    else {
      for (i = 0; i < total; i++) big[i] = (i % 10 == 9) ? ':' : 'a' + i % 10;
      fd = opens();
      int wr = write(fd, big, total);
      n = scan_all(fd, 100, out, 2 * total);
      for (i = 0; i < n; i++) { if (out[i] == '|') zeros++; else bytes++; }
      report("large data (100 KB)",
             wr == (int)total && zeros == 10000 && bytes == 90000);
      close(fd);
    }
    free(big); free(out);
  }

  /* 11. repeated open/close (leak/crash check; see log and lsmod after) */
  {
    int ok = 1;
    for (int i = 0; i < 1000; i++) {
      fd = opens();
      if (fd < 0) { ok = 0; break; }
      write(fd, S("a:b"));
      read(fd, buf, sizeof buf);
      close(fd);
    }
    report("1000 open/close cycles", ok);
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

    run_special_tests();

    printf("%d failure%s\n", fails, fails == 1 ? "" : "s");
    return fails != 0;
}
