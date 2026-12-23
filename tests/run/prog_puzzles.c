/* N queens, knight's tour, sudoku, permutations, Hanoi, game of life, matrices. */
#include <stdio.h>
#include <string.h>
static int queens(int n, unsigned cols, unsigned d1, unsigned d2) { unsigned all = (1u << n) - 1, free_ = all & ~(cols | d1 | d2); int c = 0; if (cols == all) return 1; while (free_) { unsigned bit = free_ & -free_; free_ ^= bit; c += queens(n, cols | bit, (d1 | bit) << 1, (d2 | bit) >> 1); } return c; }
static int board[8][8]; static const int dx[] = { 1, 2, 2, 1, -1, -2, -2, -1 }, dy[] = { -2, -1, 1, 2, 2, 1, -1, -2 };
#define OK(x, y) ((x) >= 0 && (x) < 8 && (y) >= 0 && (y) < 8 && !board[x][y])
static int degree(int x, int y) { int i, n = 0; for (i = 0; i < 8; i++) if (OK(x + dx[i], y + dy[i])) n++; return n; }
static int tour(int x, int y, int step)
{
    int i, best, k;
    board[x][y] = step;
    if (step == 64) return 1;
    for (;;) {
        best = 9; k = -1;
        for (i = 0; i < 8; i++) if (OK(x + dx[i], y + dy[i])) { int d = degree(x + dx[i], y + dy[i]); if (d < best) best = d, k = i; }
        if (k < 0) break;
        return tour(x + dx[k], y + dy[k], step + 1);
    }
    return 0;
}
static char grid[9][10] = { "530070000", "600195000", "098000060", "800060003", "400803001", "700020006", "060000280", "000419005", "000080079" };
static int fits(int r, int c, char v) { int i; for (i = 0; i < 9; i++) if (grid[r][i] == v || grid[i][c] == v || grid[r / 3 * 3 + i / 3][c / 3 * 3 + i % 3] == v) return 0; return 1; }
static int solve(int pos) { int r = pos / 9, c = pos % 9; char v; if (pos == 81) return 1; if (grid[r][c] != '0') return solve(pos + 1); for (v = '1'; v <= '9'; v++) if (fits(r, c, v)) { grid[r][c] = v; if (solve(pos + 1)) return 1; } grid[r][c] = '0'; return 0; }
static void perm(char *s, int k, int *count) { int i; if (!s[k]) { if ((*count)++ % 5 == 0) printf("%s ", s); return; } for (i = k; s[i]; i++) { char t = s[k]; s[k] = s[i]; s[i] = t; perm(s, k + 1, count); t = s[k]; s[k] = s[i]; s[i] = t; } }
static long hanoi(int n, int a, int b, int c) { static long sum; if (n) { hanoi(n - 1, a, c, b); sum = sum * 3 % 1000003 + a * 3 + b; hanoi(n - 1, c, b, a); } return sum; }
#define W 16
#define H 8
static void life(char g[H][W + 1], int gens) { char n[H][W + 1]; int y, x, i, j; while (gens-- > 0) { for (y = 0; y < H; y++) for (x = 0; x < W; x++) { int c = -(g[y][x] == '#'); for (i = -1; i <= 1; i++) for (j = -1; j <= 1; j++) c += g[(y + i + H) % H][(x + j + W) % W] == '#'; n[y][x] = c == 3 || (c == 2 && g[y][x] == '#') ? '#' : '.'; } for (y = 0; y < H; y++) { n[y][W] = 0; memcpy(g[y], n[y], sizeof n[y]); } } }
static double det(double m[4][4], int n) { double d = 1; int i, j, k; for (i = 0; i < n; i++) { int p = i; for (j = i + 1; j < n; j++) if ((m[j][i] < 0 ? -m[j][i] : m[j][i]) > (m[p][i] < 0 ? -m[p][i] : m[p][i])) p = j; if (m[p][i] == 0) return 0; if (p != i) { d = -d; for (k = 0; k < n; k++) { double t = m[i][k]; m[i][k] = m[p][k]; m[p][k] = t; } } d *= m[i][i]; for (j = i + 1; j < n; j++) { double f = m[j][i] / m[i][i]; for (k = i; k < n; k++) m[j][k] -= f * m[i][k]; } } return d; }
int main(void)
{
    char s[] = "abcd", g[H][W + 1] = { ".#..............", "..#.............", "###............." }; int i, j, n = 0; double m[4][4] = { { 2, -1, 0, 3 }, { 1, 4, 2 }, { 0, 5, -2, 1 }, { 3, 0, 1, 1 } };
    for (i = 4; i <= 9; i++) printf("%d ", queens(i, 0, 0, 0)); putchar('\n'); printf("%d\n", tour(0, 0, 1)); for (i = 0; i < 8; i++) { for (j = 0; j < 8; j++) printf("%3d", board[i][j]); putchar('\n'); }
    printf("%d\n", solve(0)); for (i = 0; i < 9; i++) puts(grid[i]); perm(s, 0, &n); printf("%d\n", n); printf("%ld\n", hanoi(12, 1, 2, 3)); for (i = 0; i < H; i++) for (j = 0; j < W; j++) if (!g[i][j]) g[i][j] = '.'; life(g, 20); for (i = 0; i < H; i++) puts(g[i]); printf("%.6f\n", det(m, 4));
    return 0;
}
