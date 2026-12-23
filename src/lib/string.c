/* string.c - <string.h>, except what is in mem.s and strerror.c */
#include <string.h>

char *strcpy(char *d, const char *s)
{
    memcpy(d, s, strlen(s) + 1);
    return d;
}

char *strncpy(char *d, const char *s, size_t n)
{
    size_t i;

    for (i = 0; i < n && s[i]; i++)
        d[i] = s[i];
    memset(d + i, 0, n - i);
    return d;
}

char *strcat(char *d, const char *s)
{
    strcpy(d + strlen(d), s);
    return d;
}

char *strncat(char *d, const char *s, size_t n)
{
    char *p;

    for (p = d + strlen(d); n > 0 && *s; n--)
        *p++ = *s++;
    *p = 0;
    return d;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *p, *q;

    p = a;
    q = b;
    /* skip equal words quickly */
    while (n >= 8 && *(const unsigned long *)p == *(const unsigned long *)q) {
        p += 8;
        q += 8;
        n -= 8;
    }
    for (; n > 0; n--, p++, q++)
        if (*p != *q)
            return *p - *q;
    return 0;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (; n > 0; n--, a++, b++)
        if (*a != *b || !*a)
            return (unsigned char)*a - (unsigned char)*b;
    return 0;
}

int strcoll(const char *a, const char *b)
{
    return strcmp(a, b);
}

size_t strxfrm(char *d, const char *s, size_t n)
{
    size_t len;

    len = strlen(s);
    if (len < n)
        memcpy(d, s, len + 1);
    return len;
}

void *memchr(const void *s, int c, size_t n)
{
    const unsigned char *p;

    for (p = s; n > 0; n--, p++)
        if (*p == (unsigned char)c)
            return (void *)p;
    return NULL;
}

char *strchr(const char *s, int c)
{
    for (; *s != (char)c; s++)
        if (!*s)
            return NULL;
    return (char *)s;
}

char *strrchr(const char *s, int c)
{
    const char *r;

    r = NULL;
    do
        if (*s == (char)c)
            r = s;
    while (*s++);
    return (char *)r;
}

/* Length of the prefix of s whose characters are (in = 1) or are not
 * (in = 0) in set. */
static size_t span(const char *s, const char *set, int in)
{
    char member[256];
    size_t n;

    memset(member, 0, sizeof member);
    for (; *set; set++)
        member[(unsigned char)*set] = 1;
    for (n = 0; s[n] && member[(unsigned char)s[n]] == in; n++)
        ;
    return n;
}

size_t strspn(const char *s, const char *set)
{
    return span(s, set, 1);
}

size_t strcspn(const char *s, const char *set)
{
    return span(s, set, 0);
}

char *strpbrk(const char *s, const char *set)
{
    s += span(s, set, 0);
    return *s ? (char *)s : NULL;
}

/* Knuth-Morris-Pratt would need memory; instead compare only where the
 * first character matches, giving up as soon as the text is too short. */
char *strstr(const char *s, const char *t)
{
    size_t n, left;

    n = strlen(t);
    if (n == 0)
        return (char *)s;
    left = strlen(s);
    for (; left >= n; s++, left--)
        if (*s == *t && memcmp(s, t, n) == 0)
            return (char *)s;
    return NULL;
}

char *strtok(char *s, const char *set)
{
    static char *next;

    if (!s)
        s = next;
    if (!s)
        return NULL;
    s += span(s, set, 1);
    if (!*s) {
        next = NULL;
        return NULL;
    }
    next = s + span(s, set, 0);
    if (*next)
        *next++ = 0;
    else
        next = NULL;
    return s;
}
