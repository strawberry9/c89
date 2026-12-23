/* Numerical code: FFT, LU, Simpson, Runge-Kutta, Newton, Mandelbrot, float and long double loops. */
#include <stdio.h>
#include <math.h>
#include <string.h>
typedef struct { double re, im; } cplx; typedef double (*fun)(double);
static const double PI = 3.14159265358979323846;
static cplx cadd(cplx a, cplx b) { a.re += b.re; a.im += b.im; return a; } static cplx csub(cplx a, cplx b) { a.re -= b.re; a.im -= b.im; return a; } static cplx cmul(cplx a, cplx b) { cplx r; r.re = a.re * b.re - a.im * b.im; r.im = a.re * b.im + a.im * b.re; return r; }
static void fft(cplx *a, int n, int inv) { int i, j, len; for (i = 1, j = 0; i < n; i++) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { cplx t = a[i]; a[i] = a[j]; a[j] = t; } } for (len = 2; len <= n; len <<= 1) { double ang = 2 * PI / len * (inv ? -1 : 1); cplx wl; wl.re = cos(ang); wl.im = sin(ang); for (i = 0; i < n; i += len) { cplx w = { 1, 0 }; for (j = 0; j < len / 2; j++) { cplx u = a[i + j], v = cmul(a[i + j + len / 2], w); a[i + j] = cadd(u, v); a[i + j + len / 2] = csub(u, v); w = cmul(w, wl); } } } if (inv) for (i = 0; i < n; i++) a[i].re /= n, a[i].im /= n; }
static double simpson(fun f, double a, double b, int n) { double h = (b - a) / n, s = f(a) + f(b); int i; for (i = 1; i < n; i++) s += f(a + i * h) * (i % 2 ? 4 : 2); return s * h / 3; }
static double newton(fun f, double x) { int i; for (i = 0; i < 50; i++) { double h = 1e-6, d = (f(x + h) - f(x - h)) / (2 * h), n = x - f(x) / d; if (fabs(n - x) < 1e-13) break; x = n; } return x; }
static double cube2(double x) { return x * x * x - 2; } static double gauss(double x) { return exp(-x * x); }
static void rk4(double y[2], double h, int n) { while (n--) { double k[4][2], t[2]; static const double c[4] = { 0, .5, .5, 1 }; int s, i; for (s = 0; s < 4; s++) { for (i = 0; i < 2; i++) t[i] = y[i] + (s ? h * c[s] * k[s - 1][i] : 0); k[s][0] = t[1]; k[s][1] = -t[0]; } for (i = 0; i < 2; i++) y[i] += h / 6 * (k[0][i] + 2 * k[1][i] + 2 * k[2][i] + k[3][i]); } }
#define N 6
static double lu(void) { double a[N][N], b[N], x[N], err = 0; int i, j, k; for (i = 0; i < N; i++) for (b[i] = 0, j = 0; j < N; j++) { a[i][j] = 1.0 / (i + j + 1) + (i == j); b[i] += a[i][j] * (j + 1); } for (k = 0; k < N; k++) for (i = k + 1; i < N; i++) { double m = a[i][k] /= a[k][k]; for (j = k + 1; j < N; j++) a[i][j] -= m * a[k][j]; b[i] -= m * b[k]; } for (i = N - 1; i >= 0; i--) { x[i] = b[i]; for (j = i + 1; j < N; j++) x[i] -= a[i][j] * x[j]; x[i] /= a[i][i]; } for (i = 0; i < N; i++) err += fabs(x[i] - (i + 1)); return err; }
int main(void)
{
    cplx a[32]; double e = 0, y[2] = { 1, 0 }; int i, j; float fs = 0, fp = 1; long double ls = 0, term = 1;
    for (i = 0; i < 32; i++) { a[i].re = i % 5; a[i].im = 0; } fft(a, 32, 0); printf("%.6f %.6f %.6f\n", a[0].re, a[1].re, a[1].im); fft(a, 32, 1); for (i = 0; i < 32; i++) e += fabs(a[i].re - i % 5) + fabs(a[i].im); printf("%d\n", e < 1e-12);
    printf("%.10f %.10f %.12f\n", simpson(sin, 0, PI, 100), simpson(gauss, -3, 3, 200), newton(cube2, 1)); rk4(y, 0.01, 314); printf("%.8f %.8f\n", y[0], y[1]); printf("%d\n", lu() < 1e-10);
    for (i = -8; i <= 8; i++) { char line[48]; for (j = 0; j < 47; j++) { cplx z = { 0 }, c; int k = 0; c.re = j / 16.0 - 2.2; c.im = i / 7.0; for (; k < 60 && z.re * z.re + z.im * z.im < 4; k++) z = cadd(cmul(z, z), c); line[j] = " .:-=+*#%@"[k == 60 ? 9 : k % 9]; } line[47] = 0; puts(line); }
    for (i = 1; i < 30; i++) { fs += fp; fp *= 0.7f; ls += term; term /= i; } printf("%.6f %.6g %.17Lf\n", fs, fp, ls); printf("%.15Lg\n", (long double)sqrt(2.0) * 1.5L - 1 / 3.0L);
    return 0;
}
