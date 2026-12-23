/* signal, raise, longjmp out of a handler, abort, assert. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#undef NDEBUG
#include <assert.h>
static volatile sig_atomic_t seen, count; static jmp_buf env; static void h(int s) { seen = s; count++; } static void j(int s) { longjmp(env, s); } static void ab(int s) { (void)s; printf("SIGABRT handler\n"); exit(0); } static int evaluated;
static int child(const char *how) { if (!strcmp(how, "abort")) { signal(SIGABRT, ab); abort(); } if (!strcmp(how, "assert")) { int x = 41; freopen("assert.tmp", "w", stderr); assert(x++ == 41);
#line 777 "assert_file.c"
 assert(x == 100 && "message"); puts("not reached"); return 0; } if (!strcmp(how, "assert2")) { signal(SIGABRT, ab); freopen("assert.tmp", "w", stderr); assert(!"stop"); return 1; } if (!strcmp(how, "default")) { signal(SIGTERM, h); signal(SIGTERM, SIG_DFL); raise(SIGTERM); puts("not reached"); return 0; } if (!strcmp(how, "returns")) { signal(SIGABRT, h); abort(); } return 9; }
#line 12 "signal_assert.c"
int main(int argc, char **argv)
{
    static const int sigs[] = { SIGABRT, SIGFPE, SIGILL, SIGINT, SIGSEGV, SIGTERM }; static const char *const kids[] = { "abort", "assert", "assert2", "default", "returns" }; int i, k; char cmd[600], b[200]; FILE *f;
    if (argc > 1) return child(argv[1]);
    for (i = 0; i < 6; i++) { void (*old)(int) = signal(sigs[i], h); printf("%d ", old == SIG_DFL); printf("%d ", raise(sigs[i])); printf("%d ", seen == sigs[i]); signal(sigs[i], h); printf("%d ", signal(sigs[i], SIG_IGN) == h); printf("%d ", raise(sigs[i])); printf("%d ", signal(sigs[i], SIG_DFL) == SIG_IGN); for (k = 0; k < 6; k++) if (k != i && sigs[k] == sigs[i]) printf("same number! "); } printf("%d\n", (int)count);
    printf("%d\n", signal(-5, h) == SIG_ERR); count = 0; for (i = 0; i < 5; i++) { signal(SIGINT, j); if ((k = setjmp(env)) == 0) raise(SIGINT); else { if (k == SIGINT) count++; signal(SIGINT, SIG_DFL); break; } } printf("%d\n", (int)count);
    for (i = 0; i < 5; i++) { fflush(stdout); sprintf(cmd, "'%s' %s 2>/dev/null", argv[0], kids[i]); printf("%s: ", kids[i]); fflush(stdout); k = system(cmd); printf("%s\n", k ? "failed" : "ok"); if (!strncmp(kids[i], "assert", 6)) { f = fopen("assert.tmp", "r"); b[0] = 0; if (f) { fgets(b, 200, f); fclose(f); } printf("%d %d %d\n", strstr(b, i == 1 ? "x == 100 && \"message\"" : "!\"stop\"") != NULL, strstr(b, i == 1 ? "777" : "") != NULL, strstr(b, i == 1 ? "assert_file.c" : "") != NULL); } } remove("assert.tmp");
#define NDEBUG
#include <assert.h>
    assert(evaluated++); assert(this is not even parsed);
#undef NDEBUG
#include <assert.h>
    assert(++evaluated); evaluated > 0 ? assert(1) : assert(0); printf("%d\n", evaluated); { const char *p = "x"; assert(p); assert(0.5); }
    return 0;
}
