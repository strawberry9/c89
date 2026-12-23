/* Hash table, binary tree, linked list and heap with generic callbacks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct node { struct node *left, *right; char *key; int count; } Node;
typedef struct entry { struct entry *next; unsigned hash; char key[1]; } Entry;
typedef struct { Entry **slots; unsigned size, used; } Table;
typedef void visitor(const Node *, void *);

static const char text[] =
    "it was the best of times it was the worst of times it was the age of wisdom "
    "it was the age of foolishness it was the epoch of belief it was the epoch of "
    "incredulity it was the season of light it was the season of darkness";

static char *dup(const char *s, size_t n)
{
    char *p = malloc(n + 1);
    if (!p) exit(EXIT_FAILURE);
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}

static Node *insert(Node *t, const char *s, size_t n)
{
    int c;
    if (t == NULL) {
        t = malloc(sizeof(Node));
        t->left = t->right = NULL;
        t->key = dup(s, n);
        t->count = 1;
        return t;
    }
    c = strncmp(s, t->key, n);
    if (c == 0 && t->key[n]) c = -1;
    if (c == 0) t->count++;
    else if (c < 0) t->left = insert(t->left, s, n);
    else t->right = insert(t->right, s, n);
    return t;
}

static void walk(const Node *t, visitor *fn, void *arg)
{
    if (!t) return;
    walk(t->left, fn, arg);
    (*fn)(t, arg);
    walk(t->right, fn, arg);
}

static void print(const Node *t, void *arg)
{
    int *col = arg;
    *col += printf("%s:%d ", t->key, t->count);
    if (*col > 60) { putchar('\n'); *col = 0; }
}

struct collect { const Node **v; int n, cap; };
static void collect(const Node *t, void *arg)
{
    struct collect *c = arg;
    if (c->n == c->cap) c->v = realloc((void *)c->v, (c->cap = c->cap ? c->cap * 2 : 4) * sizeof *c->v);
    c->v[c->n++] = t;
}

static int by_count(const void *a, const void *b)
{
    const Node *x = *(const Node *const *)a, *y = *(const Node *const *)b;
    if (x->count != y->count) return x->count < y->count ? 1 : -1;
    return strcmp(x->key, y->key);
}

static int height(const Node *t) { int l, r; if (!t) return 0; l = height(t->left); r = height(t->right); return 1 + (l > r ? l : r); }
static void destroy(Node *t) { if (t) { destroy(t->left); destroy(t->right); free(t->key); free(t); } }

static unsigned hash(const char *s) { unsigned h = 2166136261u; while (*s) h = (h ^ (unsigned char)*s++) * 16777619u; return h; }

static void grow(Table *t)
{
    Table n;
    unsigned i;
    n.size = t->size ? t->size * 2 : 4;
    n.used = t->used;
    n.slots = calloc(n.size, sizeof *n.slots);
    for (i = 0; i < t->size; i++) {
        Entry *e, *next;
        for (e = t->slots[i]; e; e = next) {
            next = e->next;
            e->next = n.slots[e->hash & n.size - 1];
            n.slots[e->hash & n.size - 1] = e;
        }
    }
    free(t->slots);
    *t = n;
}

static int add(Table *t, const char *s)
{
    unsigned h = hash(s);
    Entry *e;
    if (t->size)
        for (e = t->slots[h % t->size]; e; e = e->next)
            if (e->hash == h && !strcmp(e->key, s)) return 0;
    if (t->used >= t->size) grow(t);
    e = malloc(sizeof *e + strlen(s));
    memcpy((char *)e + ((char *)e->key - (char *)e), s, strlen(s) + 1);
    e->hash = h;
    e->next = t->slots[h % t->size];
    t->slots[h % t->size] = e;
    t->used++;
    return 1;
}

static void sift(int *h, int i, int n)
{
    for (;;) {
        int c = 2 * i + 1, t;
        if (c >= n) return;
        if (c + 1 < n && h[c + 1] < h[c]) c++;
        if (h[i] <= h[c]) return;
        t = h[i], h[i] = h[c], h[c] = t;
        i = c;
    }
}

int main(void)
{
    Node *root = NULL;
    Table tab = { 0 };
    struct collect c = { NULL };
    const char *p, *q;
    int i, col = 0, fresh = 0, heap[16];
    char word[32];
    unsigned chain = 0;
    for (p = text; *p; p = *q ? q + 1 : q) {
        for (q = p; *q && *q != ' '; q++) continue;
        root = insert(root, p, q - p);
        sprintf(word, "%.*s", (int)(q - p), p);
        fresh += add(&tab, word);
    }
    walk(root, print, &col);
    putchar('\n');
    walk(root, collect, &c);
    qsort((void *)c.v, c.n, sizeof *c.v, by_count);
    for (i = 0; i < 6; i++) printf("%d %s\n", c.v[i]->count, c.v[i]->key);
    printf("nodes %d height %d fresh %d used %u size %u\n", c.n, height(root), fresh, tab.used, tab.size);
    for (i = 0; i < (int)tab.size; i++) {
        Entry *e = tab.slots[i], *next;
        for (; e; e = next) { next = e->next; chain++; free(e); }
    }
    printf("chained %u\n", chain);
    free(tab.slots); free((void *)c.v); destroy(root);
    for (i = 0; i < 16; i++) heap[i] = i * 7919 % 101;
    for (i = 7; i >= 0; i--) sift(heap, i, 16);
    for (i = 16; i > 0; ) { printf("%d ", heap[0]); heap[0] = heap[--i]; sift(heap, 0, i); }
    putchar('\n');
    return 0;
}
