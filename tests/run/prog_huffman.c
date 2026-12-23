/* Huffman coding and LZ77 round trips over bit streams. */
#include <stdio.h>
#include <string.h>
typedef unsigned char byte;
typedef struct { byte *buf; size_t pos; unsigned acc : 16; unsigned n : 5; } Bits;
struct tree { unsigned long weight; short left, right; short sym; };
static struct tree t[512]; static struct { unsigned long code; byte len; } codes[256]; static byte in[6000], packed[9000], out[6001];
static void put(Bits *b, unsigned long v, int n) { while (n-- > 0) { b->acc = b->acc << 1 | (v >> n & 1); if (++b->n == 8) { b->buf[b->pos++] = (byte)b->acc; b->n = 0; } } }
static void flush(Bits *b) { while (b->n) put(b, 0ul, 1); }
static int get(Bits *b) { int r; if (!b->n) { b->acc = b->buf[b->pos++]; b->n = 8; } r = b->acc >> 7 & 1; b->acc <<= 1; b->n--; return r; }
static unsigned getn(Bits *b, int n) { unsigned v = 0; while (n--) v = v * 2 + get(b); return v; }
static void assign(int n, unsigned long code, int len) { if (t[n].sym >= 0) { codes[t[n].sym].code = code; codes[t[n].sym].len = len; } else { assign(t[n].left, code << 1, len + 1); assign(t[n].right, code << 1 | 1, len + 1); } }
static int build(const byte *p, size_t n)
{
    unsigned long freq[256] = { 0 }; int heap[256], hn = 0, used = 0, i, j;
    while (n--) freq[*p++]++;
    for (i = 0; i < 256; i++) if (freq[i]) { t[used].weight = freq[i]; t[used].sym = i; t[used].left = t[used].right = -1; heap[hn++] = used++; }
    while (hn > 1) {
        int m[2];
        for (j = 0; j < 2; j++) { int best = 0; for (i = 1; i < hn; i++) if (t[heap[i]].weight < t[heap[best]].weight || (t[heap[i]].weight == t[heap[best]].weight && heap[i] < heap[best])) best = i; m[j] = heap[best]; heap[best] = heap[--hn]; }
        t[used].weight = t[m[0]].weight + t[m[1]].weight; t[used].left = m[0]; t[used].right = m[1]; t[used].sym = -1; heap[hn++] = used++;
    }
    return heap[0];
}
static size_t huff(size_t n) { Bits w = { 0 }, r = { 0 }; int root = build(in, n); size_t i; memset(codes, 0, sizeof codes); assign(root, 0ul, 0); w.buf = r.buf = packed; for (i = 0; i < n; i++) put(&w, codes[in[i]].code, codes[in[i]].len); flush(&w); for (i = 0; i < n; i++) { int k = root; while (t[k].sym < 0) k = get(&r) ? t[k].right : t[k].left; out[i] = t[k].sym; } return w.pos; }
static size_t lz(size_t n)
{
    Bits w, r; size_t i, k; w.buf = r.buf = packed; w.pos = r.pos = 0; w.n = r.n = w.acc = r.acc = 0;
    for (i = 0; i < n; ) { size_t best = 0, off = 0, j; for (j = i > 1023 ? i - 1023 : 0; j < i; j++) { for (k = 0; k < 18 && i + k < n && in[j + k] == in[i + k]; k++) ; if (k > best) best = k, off = i - j; } if (best >= 3) { put(&w, 1ul, 1); put(&w, (unsigned long)off, 10); put(&w, best - 3ul, 4); i += best; } else { put(&w, 0ul, 1); put(&w, (unsigned long)in[i++], 8); } }
    flush(&w);
    for (i = 0; i < n; ) if (get(&r)) { size_t off = getn(&r, 10); for (k = getn(&r, 4) + 3; k--; i++) out[i] = out[i - off]; } else out[i++] = getn(&r, 8);
    return w.pos;
}
int main(void)
{
    static const char *const words[] = { "alpha ", "beta ", "gamma, ", "delta\n", "the ", "of " }; unsigned seed = 1; size_t n = 0, a, b; int round, i; unsigned long sum = 0;
    for (round = 0; round < 3; round++) {
        for (n = 0; n < 5000; ) { seed = seed * 1103515245u + 12345; if (round == 2) in[n++] = seed >> 16; else { const char *w = words[(seed >> 16) % (round ? 6 : 2)]; while (*w) in[n++] = *w++; } }
        memset(out, 0, sizeof out); a = huff(n); printf("huffman %d %d -> %d\n", memcmp(in, out, n), (int)n, (int)a); memset(out, 0, sizeof out); b = lz(n); printf("lz %d %d -> %d\n", memcmp(in, out, n), (int)n, (int)b); for (i = 0; i < (int)b; i++) sum = sum * 33 + packed[i]; printf("%lx\n", sum);
    }
    return 0;
}
