/* CRC-32, Adler-32, MD5, SHA-1 and a xorshift generator: 32-bit unsigned arithmetic. */
#include <stdio.h>
#include <string.h>
#include <math.h>
typedef unsigned int u32; typedef unsigned char u8;
#define ROL(x, n) ((x) << (n) | (x) >> (32 - (n)))
static u32 crc_table[256];
static void crc_init(void) { u32 i, j, c; for (i = 0; i < 256; i++) { for (c = i, j = 0; j < 8; j++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; crc_table[i] = c; } }
static u32 crc(const u8 *p, size_t n) { u32 c = ~0u; while (n--) c = crc_table[(c ^ *p++) & 0xff] ^ c >> 8; return ~c; }
static u32 adler(const u8 *p, size_t n) { u32 a = 1, b = 0; while (n-- != 0) { a = (a + *p++) % 65521; b = (b + a) % 65521u; } return b << 16 | a; }
static size_t pad(u8 *buf, const void *msg, size_t n, int big)
{
    size_t total = (n + 8) / 64 * 64 + 64; int i;
    memset(buf, 0, total); memcpy(buf, msg, n); buf[n] = 0x80;
    for (i = 0; i < 8; i++) buf[total - (big ? 1 + i : 8 - i)] = (u8)((unsigned long)n * 8 >> 8 * i);
    return total;
}
static void md5(const char *msg, char *out)
{
    static const int s[4][4] = { { 7, 12, 17, 22 }, { 5, 9, 14, 20 }, { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };
    u32 h[4], w[16]; u8 buf[256]; size_t n = pad(buf, msg, strlen(msg), 0), off; int i;
    h[0] = 0x67452301; h[1] = 0xefcdab89; h[2] = 0x98badcfe; h[3] = 0x10325476;
    for (off = 0; off < n; off += 64) {
        u32 a = h[0], b = h[1], c = h[2], d = h[3], f, t; int g;
        for (i = 0; i < 16; i++) w[i] = buf[off + i * 4] | buf[off + i * 4 + 1] << 8 | buf[off + i * 4 + 2] << 16 | (u32)buf[off + i * 4 + 3] << 24;
        for (i = 0; i < 64; i++) {
            switch (i / 16) { case 0: f = (b & c) | (~b & d); g = i; break; case 1: f = (d & b) | (~d & c); g = (5 * i + 1) % 16; break; case 2: f = b ^ c ^ d; g = (3 * i + 5) % 16; break; default: f = c ^ (b | ~d); g = 7 * i % 16; }
            t = d; d = c; c = b; a += f + (u32)floor(fabs(sin(i + 1.0)) * 4294967296.0) + w[g]; b += ROL(a, s[i / 16][i % 4]); a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    }
    for (i = 0; i < 16; i++) sprintf(out + 2 * i, "%02x", h[i / 4] >> i % 4 * 8 & 255);
}
static void sha1(const char *msg, char *out)
{
    u32 h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 }, w[80]; u8 buf[256]; size_t n = pad(buf, msg, strlen(msg), 1), off; int i;
    for (off = 0; off < n; off += 64) {
        u32 a, b, c, d, e, f, k, t;
        for (i = 0; i < 16; i++) { const u8 *p = &buf[off + 4 * i]; w[i] = (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
        for (; i < 80; i++) { t = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]; w[i] = ROL(t, 1); }
        a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (i = 0; i < 80; i++) {
            if (i < 20) f = (b & c) | (~b & d), k = 0x5A827999; else if (i < 40) f = b ^ c ^ d, k = 0x6ED9EBA1; else if (i < 60) f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDC; else f = b ^ c ^ d, k = 0xCA62C1D6;
            t = ROL(a, 5) + f + e + k + w[i]; e = d; d = c; c = ROL(b, 30); b = a; a = t;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    }
    for (i = 0; i < 5; i++) sprintf(out + 8 * i, "%08x", h[i]);
}
static unsigned long xs(unsigned long *s) { unsigned long x = *s; x ^= x << 13; x ^= x >> 7; x ^= x << 17; return *s = x; }
int main(void)
{
    static const char *const m[] = { "", "abc", "The quick brown fox jumps over the lazy dog", "12345678901234567890123456789012345678901234567890123456789012345678901234567890" };
    char out[41]; int i; unsigned long s = 88172645463325252ul;
    crc_init();
    for (i = 0; i < 4; i++) { printf("%08x %08x ", crc((const u8 *)m[i], strlen(m[i])), adler((const u8 *)m[i], strlen(m[i]))); md5(m[i], out); printf("%s ", out); sha1(m[i], out); printf("%s\n", out); }
    for (i = 0; i < 1000; i++) xs(&s);
    printf("%lu\n", s);
    return 0;
}
