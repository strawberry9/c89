#!/usr/bin/env python3
"""Differential fuzzer: gcc -O0 against the tested compiler.

  fuzz.py [--cc PATH] [--start N] [--count N] [-j 4] [--out DIR]
  fuzz.py [--cc PATH] --reduce SEED [--out DIR]

Exit status 0 when no seed fails, 1 otherwise.
"""
import argparse
import os
import re
import shlex
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen  # noqa: E402

STD = ["-std=c89", "-pedantic-errors"]
REF = ["gcc", "-O0"] + STD
O2 = ["gcc", "-O2"] + STD
SAN = ["gcc", "-O1", "-fsanitize=undefined,address", "-fno-sanitize-recover=all"] + STD


def rm(p):
    try:
        os.remove(p)
    except OSError:
        pass


def compile_(cc, src, exe, timeout=60):
    """None on success, else a message"""
    rm(exe)
    try:
        p = subprocess.run(cc + ["-o", exe, src], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=timeout)
    except subprocess.TimeoutExpired:
        return "compiler timeout"
    except OSError as e:
        return "cannot run compiler: %s" % e
    if p.returncode or not os.path.exists(exe):
        ls = [x for x in p.stdout.decode("latin-1").split("\n") if x.strip()]
        ls = [x for x in ls if "error" in x] or ls
        return "compile failed (%d): %s" % (p.returncode, " | ".join(ls[:2])[:300])
    return None


def run(exe, timeout):
    """(status, stdout, stderr); status None on timeout"""
    try:
        p = subprocess.run(["sh", "-c", 'ulimit -c 0; ulimit -f 40000; exec "$0"', exe], stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout)
        return p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired:
        return None, b"", b""


def check(cc, src, tmp, tref=5, ttest=20):
    """-> (kind, detail, expected, actual); kind: ok skip ref compile timeout crash status output"""
    a, b = os.path.join(tmp, "ref"), os.path.join(tmp, "tst")
    m = compile_(REF, src, a)
    if m:
        return "ref", "reference: " + m, b"", b""
    ra = run(a, tref)
    if ra[0] is None:
        return "skip", "reference timeout", b"", b""
    if ra[0] < 0:
        return "ref", "reference died with signal %d" % -ra[0], b"", b""
    m = compile_(cc, src, b)
    if m:
        return "compile", m, ra[1], b""
    rb = run(b, ttest)
    if rb[0] is None:
        return "timeout", "timeout", ra[1], b""
    if rb[0] < 0:
        return "crash", "killed by signal %d" % -rb[0], ra[1], rb[1]
    if rb[1] != ra[1]:
        for n, (x, y) in enumerate(zip(ra[1].split(b"\n"), rb[1].split(b"\n")), 1):
            if x != y:
                break
        return "output", "output line %d: expected %r, got %r" % (n, x[:100].decode("latin-1"),
                                                                 y[:100].decode("latin-1")), ra[1], rb[1]
    if rb[0] != ra[0]:
        return "status", "exit status %d, expected %d" % (rb[0], ra[0]), ra[1], rb[1]
    return "ok", "", b"", b""


def write(path, data):
    with open(path, "wb") as f:
        f.write(data if isinstance(data, bytes) else data.encode("latin-1"))


def one(job):
    cc, seed, out = job
    try:
        text = gen.render(gen.generate(seed)[0])
    except Exception as e:  # generator bug: report it, keep fuzzing
        return seed, "ref", "generator: %r" % e
    with tempfile.TemporaryDirectory(prefix="c89fuzz") as tmp:
        src = os.path.join(tmp, "t.c")
        write(src, text)
        kind, why, exp, act = check(cc, src, tmp)
        if kind not in ("ok", "skip"):
            base = os.path.join(out, str(seed))
            write(base + ".c", text)
            write(base + ".why", why + "\n")
            if exp or act:
                write(base + ".expected", exp)
                write(base + ".actual", act)
    return seed, kind, why


# ---------------------------------------------------------------- reducer

TOK = re.compile("\1(\\d+)\2|(\3)")


def cut(marked, repl, gone):
    """apply the deletions in `gone`; -> (still marked text, ids present in order, with sizes)"""
    out, ids, stack = [], [], []
    pos, skip = 0, 0
    for m in TOK.finditer(marked):
        if not skip:
            out.append(marked[pos:m.start()])
        pos = m.end()
        if m.group(1):
            i = int(m.group(1))
            if skip:
                skip += 1
            elif i in gone:
                out.append(repl[i])
                skip = 1
            else:
                out.append(m.group(0))
                ids.append(i)
        elif skip:
            skip -= 1
        else:
            out.append("\3")
    out.append(marked[pos:])
    return "".join(out), list(dict.fromkeys(ids))


def tidy(text):
    ls = []
    for x in text.split("\n"):
        if x.strip() == ";" and ls and ls[-1].rstrip()[-1:] in (";", "{", "}"):
            continue
        ls.append(x)
    return "\n".join(ls)


def reduce_(cc, seed, out, budget):
    marked, repl, kinds = gen.generate(seed)
    end = time.time() + budget
    stats = [0]
    with tempfile.TemporaryDirectory(prefix="c89fuzz") as tmp:
        src, exe = os.path.join(tmp, "t.c"), os.path.join(tmp, "x")

        def bad(text, want):
            stats[0] += 1
            write(src, text)
            r = check(cc, src, tmp, 5, 8)
            if r[0] != want[0]:
                return None
            if want[0] == "compile" and sig(r[1]) != sig(want[1]):
                return None
            if want[0] == "ref":
                return r
            # the reduced program must still be free of undefined behaviour
            for c in (SAN, O2):
                if compile_(c, src, exe):
                    return None
                q = run(exe, 20)
                if q[0] is None or q[0] < 0 or q[1] != r[2] or q[2]:
                    return None
            return r

        def sig(why):
            """compiler message without positions, names and numbers"""
            why = re.sub(r"'[^']*'|\"[^\"]*\"|\S*t\.c\S*", "", why)
            return re.sub(r"[A-Za-z_]*\d+|\W", "", why)

        write(src, gen.render(marked))
        want = check(cc, src, tmp)
        if want[0] in ("ok", "skip"):
            print("seed %d does not fail (%s)" % (seed, want[0]))
            return 0
        print("seed %d: %s" % (seed, want[1]))
        last = bad(gen.render(marked), want)
        if not last:
            print("failure is not reproducible or the program is not UB-free")
            return 1
        cur = marked
        changed = True
        while changed and time.time() < end:
            changed = False
            for kind in ("s", "f", "s", "d", "fd", "e"):
                _, ids = cut(cur, repl, ())
                ids = [i for i in ids if kinds[i] in kind]
                n = max(1, len(ids) // 2)
                while ids and time.time() < end:
                    k = 0
                    while k < len(ids) and time.time() < end:
                        t, left = cut(cur, repl, set(ids[k:k + n]))
                        r = t != cur and bad(gen.render(t), want)
                        if r:
                            cur, last, changed = t, r, True
                            left = set(left)
                            ids = ids[:k] + [i for i in ids[k + n:] if i in left]
                        else:
                            k += n
                    if n == 1:
                        break
                    n = max(1, n // 2)
                print("  pass %s: %d lines, %d tests" % (kind, gen.render(cur).count("\n"), stats[0]), flush=True)
        text = gen.render(cur)
        t = tidy(text)
        r = bad(t, want)
        if r:
            text, last = t, r
    p = os.path.join(out, "%d.reduced.c" % seed)
    write(p, text)
    print("%s\n%s" % (last[1], p))
    return 1


def main():
    ap = argparse.ArgumentParser()
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument("--cc", default=os.path.join(root, "build", "c89"), help="tested compiler (may include options)")
    ap.add_argument("--start", type=int, default=0)
    ap.add_argument("--count", type=int, default=100)
    ap.add_argument("-j", type=int, default=4)
    ap.add_argument("--out", help="directory for failures (default: a new temporary one)")
    ap.add_argument("--reduce", type=int, metavar="SEED")
    ap.add_argument("--reduce-time", type=int, default=600, metavar="SEC")
    a = ap.parse_args()
    sys.setrecursionlimit(10000)
    cc = shlex.split(a.cc)
    out = a.out or tempfile.mkdtemp(prefix="c89fuzz-out")
    os.makedirs(out, exist_ok=True)
    if a.reduce is not None:
        return reduce_(cc, a.reduce, out, a.reduce_time)
    fails, skipped = [], 0
    with ProcessPoolExecutor(a.j) as ex:
        for seed, kind, why in ex.map(one, [(cc, s, out) for s in range(a.start, a.start + a.count)]):
            if kind == "skip":
                skipped += 1
            elif kind != "ok":
                fails.append(seed)
                print("FAIL %d %s: %s" % (seed, kind, why), flush=True)
    print("%d seeds, %d failed, %d skipped" % (a.count, len(fails), skipped))
    if fails:
        print("failures saved in %s" % out)
        print("seeds: " + " ".join(map(str, fails)))
    elif not a.out:
        os.rmdir(out)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
