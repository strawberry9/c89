#!/usr/bin/env python3
"""Random generator of deterministic, UB-free, strictly conforming-syntax C89.

usage: gen.py SEED

How validity is ensured:
  * every integer/float expression carries a value interval; an operation is
    emitted only if the interval proves it defined, else operands get masked,
    reduced or cast to unsigned first.
  * floating values are multiples of 2**-q with bounded magnitude, so that all
    floating arithmetic is exact.
  * every expression carries the sets of objects it reads and writes (function
    calls included), so unsequenced conflicts are never emitted.
  * every pointer type carries its possible targets and the room around it.

Target assumptions (implementation-defined): x86-64 SysV, two's complement
wrapping narrowing conversions, arithmetic >>, / truncating toward 0, plain
char and plain int bit-fields signed.

The text contains invisible markers \\1id\\2...\\3 around deletable statements,
declarations and replaceable expressions; fuzz.py --reduce uses them.
"""
import random
import re
import sys
from fractions import Fraction as Fr

# ------------------------------------------------------------------ types


class IntT:
    def __init__(s, names, size, signed, rank):
        s.names = names
        s.name = names[0]
        s.size, s.signed, s.rank = size, signed, rank
        b = size * 8
        s.lo, s.hi = (-(1 << b - 1), (1 << b - 1) - 1) if signed else (0, (1 << b) - 1)


class FltT:
    """Variables hold multiples of 2**-q with |v| <= m; p = mantissa bits."""

    def __init__(s, name, p, m, q, suf, rank):
        s.names, s.name, s.p, s.m, s.q, s.suf, s.rank = [name], name, p, m, q, suf, rank


CHAR = IntT(["char"], 1, True, 0)
SCHAR = IntT(["signed char"], 1, True, 0)
UCHAR = IntT(["unsigned char"], 1, False, 0)
SHORT = IntT(["short", "short int", "signed short"], 2, True, 1)
USHORT = IntT(["unsigned short", "unsigned short int"], 2, False, 1)
INT = IntT(["int", "signed int", "signed"], 4, True, 2)
UINT = IntT(["unsigned int", "unsigned", "int unsigned"], 4, False, 2)
LONG = IntT(["long", "long int", "signed long"], 8, True, 3)
ULONG = IntT(["unsigned long", "unsigned long int", "long unsigned"], 8, False, 3)
FLOAT = FltT("float", 24, 1 << 10, 4, "f", 0)
DOUBLE = FltT("double", 53, 1 << 20, 8, "", 1)
LDBL = FltT("long double", 64, 1 << 30, 10, "L", 2)
INTS = [CHAR, SCHAR, UCHAR, SHORT, USHORT, INT, UINT, LONG, ULONG]
FLTS = [FLOAT, DOUBLE, LDBL]
SCALARS = INTS + [INT, UINT, LONG, ULONG] + FLTS


class ArrT:
    def __init__(s, el, n):
        s.el, s.n = el, n


class Field:
    def __init__(s, name, t, width=None, plain=False):
        s.name, s.t, s.width = name, t, width


class StructT:
    """kind: struct; union 'pun' (all members int-only, same full size: any
    member is readable at any time); union 'first' (first member active)."""

    def __init__(s, tag, fields, kind="struct"):
        s.tag, s.fields, s.kind = tag, fields, kind
        s.kw = "struct" if kind == "struct" else "union"
        s.td = None
        s.raw = None


class PtrT:
    """points at elements of `targets`; p[-back .. fwd] are valid.
    targets None: parameter pointer, may alias anything static."""

    def __init__(s, el, targets, back=0, fwd=0, const=False):
        s.el, s.targets, s.back, s.fwd, s.const = el, targets, back, fwd, const
        s.roots = frozenset(targets) if targets is not None else frozenset([STAR])


class Var:
    def __init__(s, name, t, static=False, const=False, rng=None, volatile=False, reg=False, fixed=False):
        s.name, s.t, s.static, s.const, s.rng = name, t, static, const, rng
        s.volatile, s.reg, s.fixed = volatile, reg, fixed


STAR = Var("*", None, static=True)
CRC = Var("crc", ULONG, static=True)
EMPTY = frozenset()


def isint(t):
    return isinstance(t, IntT)


def isflt(t):
    return isinstance(t, FltT)


def isarith(t):
    return isinstance(t, (IntT, FltT))


def same(a, b):
    if a is b:
        return True
    return isinstance(a, ArrT) and isinstance(b, ArrT) and a.n == b.n and same(a.el, b.el)


def has_ptr(t):
    if isinstance(t, PtrT):
        return True
    if isinstance(t, ArrT):
        return has_ptr(t.el)
    if isinstance(t, StructT):
        return any(has_ptr(f.t) for f in t.fields)
    return False


def nscalars(t):
    if isinstance(t, ArrT):
        return t.n * nscalars(t.el)
    if isinstance(t, StructT):
        if t.kind != "struct":
            return nscalars(t.fields[0].t)
        return sum(nscalars(f.t) for f in t.fields)
    return 1


def promote(t):
    return INT if t.rank < 2 else t


def common(a, b):
    if isflt(a) or isflt(b):
        if isflt(a) and isflt(b):
            return a if a.rank >= b.rank else b
        return a if isflt(a) else b
    a, b = promote(a), promote(b)
    if a.rank == b.rank:
        return a if not a.signed else b
    return a if a.rank > b.rank else b


def convr(lo, hi, t):
    if t.lo <= lo and hi <= t.hi:
        return lo, hi
    n = 1 << (t.size * 8)
    # a wholly shifted interval keeps its shape
    k = (lo - t.lo) // n
    if lo - k * n >= t.lo and hi - k * n <= t.hi:
        return lo - k * n, hi - k * n
    return t.lo, t.hi


def conflict(W, S):
    if not W or not S:
        return False
    if W & S:
        return True
    if STAR in W and any(v.static for v in S):
        return True
    return STAR in S and any(v.static for v in W)


# ------------------------------------------------------------------ markers

MARK = re.compile("\1\\d+\2|\3")


def strip(s):
    return MARK.sub("", s)


class E:
    __slots__ = ("s", "t", "lo", "hi", "q", "R", "W", "p", "nz", "bit")

    def __init__(e, s, t, lo, hi, p=15, q=0, R=EMPTY, W=EMPTY, nz=False, bit=False):
        e.s, e.t, e.lo, e.hi, e.p, e.q, e.R, e.W = s, t, lo, hi, p, q, R, W
        e.nz = nz or lo > 0 or hi < 0
        e.bit = bit

    def like(e, **kw):
        n = E(e.s, e.t, e.lo, e.hi, e.p, e.q, e.R, e.W, e.nz, e.bit)
        for k, v in kw.items():
            setattr(n, k, v)
        return n


class LV:
    """lvalue path; roots: objects written when it is assigned."""

    def __init__(s, txt, p, t, roots, R=EMPTY, W=EMPTY, const=False, width=None, rng=None, volatile=False, var=None):
        s.s, s.p, s.t, s.roots, s.R, s.W = txt, p, t, roots, R, W
        s.const, s.width, s.rng, s.volatile, s.var = const, width, rng, volatile, var

    def copy(s):
        n = LV.__new__(LV)
        n.__dict__.update(s.__dict__)
        return n


class Param:
    def __init__(s, name, t, rng=None):
        s.name, s.t, s.rng = name, t, rng


class Fn:
    def __init__(s, name, ret, params, kr=False):
        s.name, s.ret, s.params, s.kr = name, ret, params, kr
        s.R, s.W, s.cost = set(), set(), 1
        s.table = None  # (ftab text, n) when an indirect group


class Ctx:
    def __init__(s, fn=None, scope=(), const=False):
        s.fn = fn
        s.scope = list(scope)
        s.mult = 1
        s.loop = 0
        s.brk = False
        s.cont = False
        s.labels = []
        s.nest = 0
        s.pure = 0
        s.const = const
        s.noflt = False
        s.quiet = False
        s.hoist = None
        s.budget = 0


def sub_(a, b):  # C truncating division
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q


PREC = {"*": 13, "/": 13, "%": 13, "+": 12, "-": 12, "<<": 11, ">>": 11, "<": 10, ">": 10, "<=": 10,
        ">=": 10, "==": 9, "!=": 9, "&": 8, "^": 7, "|": 6, "&&": 5, "||": 4}


class Gen:
    def __init__(g, seed):
        g.r = random.Random(seed)
        g.seed = seed
        g.nm = 0
        g.lossy = g.f2i = False
        g.repl = {}  # marker id -> replacement text
        g.kind = {}
        g.enums = []
        g.structs = []
        g.globals = []
        g.fns = []
        g.ptrs = []
        g.out = []
        g.names = 0

    # -------- helpers
    def new(g, pre):
        g.names += 1
        return "%s%d" % (pre, g.names)

    def ch(g, p):
        return g.r.random() < p

    def mark(g, s, repl, kind):
        g.nm += 1
        g.repl[g.nm] = repl
        g.kind[g.nm] = kind
        return "\1%d\2%s\3" % (g.nm, s)

    def pick(g, pairs):
        tot = sum(w for w, _ in pairs)
        x = g.r.random() * tot
        for w, v in pairs:
            x -= w
            if x < 0:
                return v
        return pairs[-1][1]

    def par(g, e, need):
        """text of e usable where precedence >= need is required"""
        if e.p < need or (e.p < 15 and g.ch(0.12)):
            return "(" + e.s + ")"
        return e.s

    def tname(g, t):
        return g.r.choice(t.names) if g.ch(0.3) else t.name

    def base(g, t):
        if isinstance(t, StructT):
            if t.td and g.ch(0.5):
                return t.td
            return t.kw + " " + t.tag
        return g.tname(t)

    def decl(g, t, name):
        if isinstance(t, ArrT):
            return g.decl(t.el, "%s[%s]" % (name, "" if t.n is None else t.n))
        if isinstance(t, PtrT):
            inner = "*" + name
            if isinstance(t.el, ArrT):
                inner = "(" + inner + ")"
            return ("const " if t.const else "") + g.decl(t.el, inner)
        return g.base(t) + (" " + name if name else "")

    # -------- literals
    def lit(g, v, t=None, plain=False):
        """integer literal with value v; type t if given (int/uint/long/ulong),
        else whatever; returns E"""
        r = g.r
        if t is None:
            t = INT if INT.lo <= v <= INT.hi else LONG if v <= LONG.hi else ULONG
        a = abs(v)
        if v == t.lo and t.signed:
            suf = "L" if t is LONG else ""
            return E("(-%d%s - 1)" % (t.hi, suf), t, v, v)
        k = 0 if plain else r.randrange(8)
        if k == 1:
            s = "0x%x" % a
        elif k == 2:
            s = "0x%X" % a
        elif k == 3:
            s = "0%o" % a
        else:
            s = "%d" % a
        if t is INT:
            pass
        elif t is UINT:
            s += r.choice("uU")
        elif t is LONG:
            s += r.choice("lL") if a <= INT.hi or not k == 0 else ("" if a > UINT.hi else "L")
            if s[-1] == "l":
                s = s[:-1] + "L"
        else:
            s += r.choice(["ul", "UL", "Lu", "LU"])
        if v < 0:
            return E("-" + s, t, v, v, 14)
        return E(s, t, v, v)

    def flit(g, v, t, q):
        v = Fr(v)
        a = abs(v)
        ip = a.numerator // a.denominator
        frac = a - ip
        ds = ""
        while frac:
            frac *= 10
            d = frac.numerator // frac.denominator
            ds += str(d)
            frac -= d
        if not ds and ip and ip % 100 == 0 and g.ch(0.5):
            s = "%de%s2" % (ip // 100, g.r.choice(["", "+"]))
        elif ip == 0 and ds and g.ch(0.3):
            s = "." + ds
        else:
            s = "%d.%s" % (ip, ds if ds else g.r.choice(["", "0"]))
        s += {"": "", "f": "fF"[g.r.randrange(2)], "L": "L"}[t.suf]
        if v < 0:
            return E("-" + s, t, v, v, 14, q)
        return E(s, t, v, v, 15, q)

    def rand_int_value(g, t):
        r = g.r
        k = r.randrange(10)
        if k < 4:
            v = r.randint(0, 20)
        elif k < 5:
            v = -r.randint(1, 20)
        elif k < 6:
            v = r.choice([t.lo, t.hi, t.hi - 1, t.lo + 1])
        elif k < 8:
            v = r.choice([127, 128, 255, 256, 32767, 32768, 65535, 65536, 1 << 31, (1 << 31) - 1,
                          (1 << 32) - 1, 1 << 32, (1 << 62) + 3, -128, -129, -32768, -32769])
        else:
            v = r.getrandbits(r.randint(3, t.size * 8))
        return convr(v, v, t)[0]

    def literal(g, ctx):
        r = g.r
        if not ctx.noflt and g.ch(0.12):
            t = r.choice(FLTS)
            q = r.randint(0, t.q)
            m = r.choice([4, 100, t.m])
            v = Fr(r.randint(0, m << q), 1 << q)
            if g.ch(0.2):
                v = -v
            return g.flit(v, t, q)
        k = r.randrange(20)
        if k == 0:
            c = r.choice([("'a'", 97), ("'Z'", 90), ("'\\n'", 10), ("'\\0'", 0), ("'\\\\'", 92), ("'\\''", 39),
                          ("'\\377'", -1), ("'\\x7f'", 127), ("'\\x80'", -128), ("'\"'", 34), ("'\\t'", 9),
                          ("'\\101'", 65), ("'?'", 63), ("'\\v'", 11), ("'\\a'", 7)])
            return E(c[0], INT, c[1], c[1])
        if k == 1 and g.enums:
            c = r.choice(g.enums)
            return E(c[0], INT, c[1], c[1])
        t = r.choice([INT, INT, INT, UINT, LONG, ULONG])
        return g.lit(g.rand_int_value(t), t)

    def repl_text(g, e):
        """a literal expression of same type within e's interval"""
        v = 0 if e.lo <= 0 <= e.hi and not e.nz else None
        if v is None:
            for c in (1, -1):
                if e.lo <= c <= e.hi:
                    v = c
                    break
            else:
                v = e.lo
        if isflt(e.t):
            return "(" + g.flit(v, e.t, e.q).s + ")"
        if e.t.rank < 2:
            return "((%s)%d)" % (e.t.name, v)
        return "(" + g.lit(v, e.t, True).s + ")"

    # -------- expression combinators (return None when not provably defined)
    def rw(g, *es):
        R, W = EMPTY, EMPTY
        for e in es:
            R |= e.R
            W |= e.W
        return R, W

    def clash(g, a, b):
        return conflict(a.W, b.R | b.W) or conflict(b.W, a.R)

    def binr(g, op, a, b):
        """(type, lo, hi, q) of a op b on arithmetic operands or None"""
        if op in ("<<", ">>"):
            if isflt(a.t) or isflt(b.t):
                return None
            t = promote(a.t)
            al, ah = a.lo, a.hi
            if b.lo < 0 or b.hi >= t.size * 8:
                return None
            if op == ">>":
                c = [x >> y for x in (al, ah) for y in (b.lo, b.hi)]
                return t, min(c), max(c), 0
            if t.signed:
                if al < 0 or (ah << b.hi) > t.hi:
                    return None
                return t, al << b.lo, ah << b.hi, 0
            if (ah << b.hi) > t.hi:
                return t, 0, t.hi, 0
            return t, al << b.lo, ah << b.hi, 0
        t = common(a.t, b.t)
        if isflt(t):
            if not g.fexact(a, t) or not g.fexact(b, t):
                return None
            if op in ("<", ">", "<=", ">=", "==", "!="):
                return INT, 0, 1, 0
            if op == "+":
                lo, hi, q = a.lo + b.lo, a.hi + b.hi, max(a.q, b.q)
            elif op == "-":
                lo, hi, q = a.lo - b.hi, a.hi - b.lo, max(a.q, b.q)
            elif op == "*":
                c = [x * y for x in (a.lo, a.hi) for y in (b.lo, b.hi)]
                lo, hi, q = min(c), max(c), a.q + b.q
            elif op == "/":
                if b.lo != b.hi or b.lo <= 0:
                    return None
                n = Fr(b.lo)
                if n.denominator != 1 or n.numerator & (n.numerator - 1):
                    return None
                lo, hi, q = Fr(a.lo) / n, Fr(a.hi) / n, a.q + n.numerator.bit_length() - 1
            else:
                return None
            if q > 40 or not g.fbits(lo, hi, q, t):
                return None
            return t, lo, hi, q
        al, ah = convr(a.lo, a.hi, t)
        bl, bh = convr(b.lo, b.hi, t)
        if op in ("<", ">", "<=", ">=", "==", "!="):
            return INT, 0, 1, 0
        if op == "+":
            lo, hi = al + bl, ah + bh
        elif op == "-":
            lo, hi = al - bh, ah - bl
        elif op == "*":
            c = [x * y for x in (al, ah) for y in (bl, bh)]
            lo, hi = min(c), max(c)
        elif op in "/%":
            if not b.nz:
                return None
            if (bl, bh) != (b.lo, b.hi) and bl <= 0 <= bh and not (b.t.size == t.size):
                return None
            if t.signed and al == t.lo and bl <= -1 <= bh:
                return None
            bs = [y for y in (bl, bh, 1, -1) if bl <= y <= bh and y]
            if op == "/":
                c = [sub_(x, y) for x in (al, ah) for y in bs]
                if al <= 0 <= ah:
                    c.append(0)
                lo, hi = min(c), max(c)
            else:
                m = min(max(abs(y) for y in bs) - 1, max(abs(al), abs(ah)))
                lo, hi = (-m if al < 0 else 0), (m if ah > 0 else 0)
        elif op in "&|^":
            if op == "&" and (al >= 0 or bl >= 0):
                lo, hi = 0, min([x for x, l in ((ah, al), (bh, bl)) if l >= 0])
            else:
                n = max((x if x >= 0 else ~x).bit_length() for x in (al, ah, bl, bh))
                hi = (1 << n) - 1
                lo = 0 if al >= 0 and bl >= 0 else -(1 << n)
        else:
            raise ValueError(op)
        if lo < t.lo or hi > t.hi:
            if t.signed:
                return None
            lo, hi = t.lo, t.hi
        return t, lo, hi, 0

    def fbits(g, lo, hi, q, t):
        return max(abs(lo), abs(hi)) * (1 << q) <= (1 << t.p)

    def fexact(g, e, t):
        """conversion of e to floating t is exact"""
        return g.fbits(e.lo, e.hi, e.q, t)

    def bin(g, op, a, b):
        x = g.binr(op, a, b)
        if x is None or g.clash(a, b):
            return None
        t, lo, hi, q = x
        p = PREC[op]
        R, W = g.rw(a, b)
        sp = " " if g.ch(0.93) or b.s.lstrip("\1\2\0033210456789")[:1] in "+-&*" or op in "/&" \
            or strip(a.s)[-1:] in "eE" else ""
        nz = op == "|" and isint(t) and ((a.lo == a.hi and a.nz) or (b.lo == b.hi and b.nz)) \
            and a.t.size <= t.size and b.t.size <= t.size
        return E(g.par(a, p) + sp + op + sp + g.par(b, p + 1), t, lo, hi, p, q, R, W, nz)

    def un(g, op, a):
        s = g.par(a, 14)
        if strip(s)[:1] == op or op == "&":
            s = " " + s
        if op == "!":
            return E("!" + s, INT, 0, 1, 14, 0, a.R, a.W)
        if isflt(a.t):
            if op == "~":
                return None
            if op == "-":
                return E("-" + s, a.t, -a.hi, -a.lo, 14, a.q, a.R, a.W, a.nz)
            return E("+" + s, a.t, a.lo, a.hi, 14, a.q, a.R, a.W, a.nz)
        t = promote(a.t)
        if op == "+":
            return E("+" + s, t, a.lo, a.hi, 14, 0, a.R, a.W, a.nz)
        if op == "-":
            lo, hi = -a.hi, -a.lo
        else:
            lo, hi = ~a.hi, ~a.lo
        if t.signed:
            if hi > t.hi:
                return None
        else:
            lo, hi = convr(lo, hi, t)
        return E(op + s, t, lo, hi, 14, 0, a.R, a.W, op == "-" and a.nz)

    def castok(g, e, t):
        """(lo,hi,q,nz) after conversion of e to scalar type t or None"""
        if isflt(t):
            if not g.fexact(e, t):
                return None
            return e.lo, e.hi, e.q, e.nz
        if isflt(e.t):
            lo, hi = int(e.lo), int(e.hi)  # truncation
            if lo < t.lo or hi > t.hi:
                return None
            g.f2i |= lo < 0 or hi > 127
            return lo, hi, 0, False
        lo, hi = convr(e.lo, e.hi, t)
        g.lossy |= (lo, hi) != (e.lo, e.hi)
        return lo, hi, 0, e.nz and (e.t.size <= t.size)

    def cast(g, e, t):
        c = g.castok(e, t)
        if c is None:
            return None
        lo, hi, q, nz = c
        return E("(%s)%s" % (g.tname(t), g.par(e, 14)), t, lo, hi, 14, q, e.R, e.W, nz)

    def toint(g, e):
        """any arithmetic to integer type"""
        if isint(e.t):
            return e
        for t in (g.r.choice([INT, LONG, SHORT]), LONG):
            c = g.cast(e, t)
            if c:
                return c
        return g.lit(3)

    def coerce(g, e, lo, hi):
        """integer expression derived from e with interval inside [lo,hi]"""
        e = g.toint(e)
        if lo <= e.lo and e.hi <= hi:
            return e
        g.lossy = True
        r = g.r
        if lo <= 0 <= hi:
            opts = []
            m = (1 << (hi + 1).bit_length() - 1) - 1
            if m > 0:
                mt = common(e.t, INT)
                opts.append(lambda: g.bin("&", e, g.lit(m, r.choice([INT, mt]) if m <= INT.hi else ULONG if m > LONG.hi else LONG)))
                if hi + 1 <= INT.hi:
                    if e.lo >= 0 or -lo >= hi:
                        opts.append(lambda: g.bin("%", e, g.lit(hi + 1)))
                    ut = ULONG if e.t.size == 8 else UINT
                    opts.append(lambda: g.bin("%", g.cast(e, ut), g.lit(hi + 1, r.choice([INT, UINT]))))
            for _ in range(3):
                if not opts:
                    break
                x = r.choice(opts)()
                if x and lo <= x.lo and x.hi <= hi:
                    return x
            return g.lit(0)
        x = g.coerce(e, 0, hi - lo)
        if not x.t.signed and lo < 0:
            x = g.cast(x, LONG)
        k = g.lit(lo)
        y = g.bin("+", x, k) if g.ch(0.5) else g.bin("+", k, x)
        if y and lo <= y.lo and y.hi <= hi:
            return y
        return k

    def fcoerce(g, e, m, q, t):
        """arithmetic expression with |v|<=m, multiple of 2^-q, exact in t"""
        if e.q <= q and max(abs(e.lo), abs(e.hi)) <= m and g.fexact(e, t):
            return e
        k = min(m, 1 << min(t.p, 40)) - 1
        x = g.coerce(e, -k, k)
        if g.ch(0.4) and isint(x.t):
            y = g.bin("*", x, g.flit(Fr(1, 4), t, 2))
            if y and y.q <= q:
                return y
        return x

    def tovar(g, e, t, width=None):
        """e converted (implicitly on assignment) to a value storable in t"""
        if isflt(t):
            return g.fcoerce(e, t.m, t.q, t)
        if width is not None:
            return g.toint(e)
        if isflt(e.t) and g.castok(e, t) is None:
            return g.toint(e)
        return e

    def fix(g, op, a, b, lock_a=False):
        """force a op b to be defined by adjusting operands"""
        r = g.r
        x = g.bin(op, a, b)
        if x:
            return x
        for _ in range(4):
            a1, b1 = a, b
            t = common(a.t, b.t)
            if op in ("<<", ">>"):
                a1, b1 = (a if lock_a else g.toint(a)), g.toint(b)
                if isflt(a1.t):
                    return None
                n = promote(a1.t).size * 8
                b1 = g.coerce(b1, 0, n - 1)
                if op == "<<" and promote(a1.t).signed and not lock_a:
                    if g.ch(0.6):
                        a1 = g.cast(a1, ULONG if promote(a1.t) is LONG else UINT)
                    else:
                        c = r.randint(1, 15)
                        b1 = g.coerce(b, 0, c)
                        a1 = g.coerce(a1, 0, promote(a1.t).hi >> c)
            elif isflt(t):
                if op in "%&|^":
                    if lock_a and isflt(a.t):
                        return None
                    if not lock_a:
                        a1 = g.toint(a)
                    b1 = g.toint(b)
                    x = g.fix(op, a1, b1, lock_a)
                    return x
                if op == "/":
                    b1 = g.lit(1 << r.randint(0, 3)) if isflt(a.t) else g.flit(1 << r.randint(0, 3), t, 0)
                    if not lock_a:
                        a1 = g.fcoerce(a, 1 << 10, 4, t)
                else:
                    m, q = (1 << 9, 2) if t is FLOAT else (1 << 16, 6)
                    if not lock_a:
                        a1 = g.fcoerce(a, m, q, t)
                    b1 = g.fcoerce(b, m, q, t)
            else:
                k = r.randrange(5)
                if op in "/%":
                    if not b1.nz:
                        if g.ch(0.5):
                            b1 = g.bin("|", b1, g.lit(1))
                        elif len(strip(b.s)) < 14 and not b.W and g.ch(0.5):
                            z = g.lit(r.randint(1, 9))
                            h = common(b.t, INT)
                            lo, hi = convr(min(b.lo, 1), max(b.hi, 9), h)
                            b1 = E("(%s ? %s : %s)" % (g.par(b, 4), b.s, z.s), h, lo, hi, 15, 0, b.R, b.W, True)
                        else:
                            b1 = g.coerce(b, 1, r.choice([7, 16, 100, 1000]))
                        x = g.bin(op, a1, b1)
                        if x:
                            return x
                    if k < 2:
                        b1 = g.coerce(b1, 1, r.choice([7, 16, 100, 1000]))
                    elif k == 2 and not lock_a:
                        a1 = g.bin("/", a1, g.lit(2)) or a1
                    else:
                        b1 = g.cast(b1, ULONG if t.size == 8 else UINT)
                elif k < 2:
                    ut = ULONG if t.size == 8 else UINT
                    if not lock_a and g.ch(0.5):
                        a1 = g.cast(a, ut)
                    else:
                        b1 = g.cast(b, ut)
                elif k == 2 and t.size == 4 and op != "*":
                    b1 = g.cast(b, LONG)
                elif not lock_a:
                    m = r.choice([15, 100, 255, 30000 if op == "*" else 1 << 29])
                    a1, b1 = g.coerce(a, -m, m), g.coerce(b, -m, m)
                else:
                    b1 = g.cast(b, ULONG)
            if a1 is None or b1 is None:
                continue
            x = g.bin(op, a1, b1)
            if x:
                return x
        return None

    # -------- lvalues
    def step(g, ctx, lv, d):
        """one random step into an aggregate/pointer; None if stuck"""
        r, t = g.r, lv.t
        n = lv.copy()
        n.rng = None
        if isinstance(t, ArrT):
            i = g.index(ctx, 0, t.n - 1, d, lv.R | lv.roots)
            n.R, n.W = lv.R | i.R, lv.W | i.W
            is_ = strip(i.s)
            k = r.randrange(12)
            base = "(" + lv.s + ")" if lv.p < 15 else lv.s
            if k == 0:
                n.s, n.p = "*(%s + %s)" % (base, g.par(i, 13)), 14
            elif k == 1 and is_ == "0":
                n.s, n.p = "*" + base, 14
            elif k == 2:
                n.s, n.p = "(%s)[%s]" % (i.s, base), 15
            else:
                n.s, n.p = "%s[%s]" % (base, i.s), 15
            n.t = t.el
            return n
        if isinstance(t, StructT):
            f = t.fields[0] if t.kind == "first" else r.choice(t.fields)
            if lv.p == 14 and lv.s[0] == "*" and g.ch(0.8):
                n.s = lv.s[1:] + "->" + f.name
            else:
                n.s = ("(" + lv.s + ")" if lv.p < 15 else lv.s) + "." + f.name
            n.p, n.t, n.width = 15, f.t, f.width
            return n
        if isinstance(t, PtrT):
            n.R = lv.R | lv.roots
            n.roots, n.const = t.roots, t.const
            n.volatile = False
            n.t = t.el
            n.var = None
            base = "(" + lv.s + ")" if lv.p < 15 else lv.s
            if (t.back or t.fwd) and g.ch(0.75):
                i = g.index(ctx, -t.back, t.fwd, d, n.R | n.roots)
                n.R, n.W = n.R | i.R, lv.W | i.W
                if g.ch(0.3):
                    if i.lo == i.hi and i.lo < 0:
                        n.s = "*(%s - %d)" % (base, -i.lo)
                    else:
                        n.s = "*(%s + %s)" % (base, g.par(i, 13))
                    n.p = 14
                else:
                    n.s, n.p = "%s[%s]" % (base, i.s), 15
            else:
                n.s, n.p = "*" + base, 14
            return n
        return None

    def index(g, ctx, lo, hi, d, busy):
        r = g.r
        if lo == hi and g.ch(0.9):
            return g.lit(lo, INT, True)
        cs = [v for v in ctx.scope if v.rng and isint(v.t) and lo <= v.rng[0] and v.rng[1] <= hi]
        if cs and g.ch(0.6) and not ctx.const:
            v = r.choice(cs)
            g.touch(ctx, frozenset([v]), EMPTY)
            return E(v.name, v.t, v.rng[0], v.rng[1], 15, 0, frozenset([v]))
        if d > 0 and not ctx.const and g.ch(0.5):
            i = g.coerce(g.gen(ctx, d - 1), lo, hi)
            if not conflict(i.W, busy):
                return i
        return g.lit(r.randint(lo, hi), r.choice([INT, INT, INT, UINT, LONG]) if lo >= 0 else INT)

    def touch(g, ctx, R, W):
        if ctx.fn:
            ctx.fn.R |= R
            ctx.fn.W |= W

    def lvalue(g, ctx, pred, write=False, d=1, tries=25):
        """random access path whose type satisfies pred"""
        if not ctx.scope:
            return None
        for _ in range(tries):
            v = g.r.choice(ctx.scope)
            if g.ch(0.5):
                v = ctx.scope[-1 - int(len(ctx.scope) * g.r.random() ** 2)]
            lv = LV(v.name, 15, v.t, frozenset([v]), const=v.const, rng=v.rng, volatile=v.volatile, var=v)
            for _ in range(7):
                if pred(lv.t) and not (isinstance(lv.t, PtrT) and g.ch(0.3)):
                    break
                n = g.step(ctx, lv, d)
                if n is None:
                    break
                lv = n
            if not pred(lv.t):
                continue
            if write and (lv.const or lv.rng):
                continue
            if conflict(lv.W, lv.roots):
                continue
            g.touch(ctx, lv.R | (EMPTY if write else lv.roots), lv.W | (lv.roots if write else EMPTY))
            return lv
        return None

    def read(g, lv):
        R = lv.R | lv.roots
        t = lv.t
        if isflt(t):
            return E(lv.s, t, Fr(-t.m), Fr(t.m), lv.p, t.q, R, lv.W)
        if lv.width is not None:
            w = lv.width
            lo, hi = (-(1 << w - 1), (1 << w - 1) - 1) if t.signed else (0, (1 << w) - 1)
            return E(lv.s, UINT if hi > INT.hi else INT, lo, hi, lv.p, 0, R, lv.W, False, True)
        lo, hi = lv.rng or (t.lo, t.hi)
        return E(lv.s, t, lo, hi, lv.p, 0, R, lv.W)

    # -------- assignment expressions
    def assign(g, ctx, d, lv=None, op=None):
        r = g.r
        if lv is None:
            lv = g.lvalue(ctx, isarith, True, min(d, 1))
        if lv is None:
            return None
        t = lv.t
        cur = g.read(lv)
        if lv.volatile and op is None:
            op = "="
        if op is None:
            op = g.pick([(8, "="), (3, "++"), (10, "op")])
        if isflt(t) and op != "=":
            op = "="
        g.touch(ctx, lv.roots, lv.roots)
        need_cast = lv.width is not None
        full = E("", cur.t, cur.lo, cur.hi, 2, cur.q)

        def result(s, p, R, W):
            e = E(s, cur.t, full.lo, full.hi, p, full.q, R, W | lv.roots)
            if need_cast:
                e.s, e.p = "(%s)(%s)" % (cur.t.name, e.s), 14
            return e
        L = "(" + lv.s + ")" if lv.p < 14 else lv.s
        if op == "++":
            inc = r.random() < 0.5
            o = "++" if inc else "--"
            base = "(" + lv.s + ")" if lv.p < 15 else lv.s
            post = g.ch(0.5)
            txt = base + o if post else o + (base if g.ch(0.5) else L)
            wide = promote(cur.t if lv.width else t)
            w = lv.width or t.size * 8
            if wide.signed and w == wide.size * 8:
                if lv.W:
                    return None
                lim = g.lit(wide.hi if inc else wide.lo, wide)
                alt = base + ("--" if inc else "++")
                s = "%s %s %s ? %s : %s" % (lv.s, "<" if inc else ">", lim.s, txt, alt)
                e = result("(" + s + ")", 15, cur.R, cur.W)
                return e
            return result(txt, 14, cur.R, cur.W)
        rhs = g.gen(ctx, d)
        busy = lv.R | lv.roots
        if conflict(rhs.W, busy) or conflict(lv.W, rhs.R | rhs.W):
            rhs = g.literal(ctx)
        if op == "=":
            v = g.tovar(rhs, t, lv.width)
            if v.p < 2:
                v = v.like(s="(" + v.s + ")", p=15)
            return result("%s = %s" % (L, v.s), 2, cur.R | v.R, cur.W | v.W)
        o = r.choice(["+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>"])
        if lv.W:  # value read twice in ranges only; text used once, fine
            pass
        probe = cur.like(s="@", p=15, W=EMPTY)
        for _ in range(3):
            v = rhs
            x = g.bin(o, probe, v)
            if x is None:
                save = g.bin
                got = []

                def spy(op_, a_, b_):
                    z = save(op_, a_, b_)
                    if z is not None and a_ is probe:
                        got[:] = [b_]
                    return z
                g.bin = spy
                try:
                    x = g.fix(o, probe, v, True)
                finally:
                    del g.bin
                if x is None or not got:
                    o = r.choice(["^", "|", "&", "-", "+"])
                    continue
                v = got[0]
            c = E("", x.t, x.lo, x.hi, 15, x.q)
            if isflt(x.t) and (need_cast or g.castok(c, t) is None):
                rhs = g.toint(rhs)
                continue
            if v.p < 2:
                v = v.like(s="(" + v.s + ")", p=15)
            return result("%s %s= %s" % (L, o, v.s), 2, cur.R | v.R, cur.W | v.W)
        v = g.toint(rhs)
        return result("%s = %s" % (L, v.s if v.p >= 2 else "(" + v.s + ")"), 2, cur.R | v.R, cur.W | v.W)

    # -------- pointers
    def ptrval(g, ctx, pt, d=1):
        """value of type PtrT pt (same object identity) -> (text,prec,R,W)"""
        r = g.r
        opts = []
        for v in (pt.targets or ()):
            if v.reg or not (ctx.const or v in ctx.scope or v.fixed):
                continue
            if any(x.name == v.name and x is not v for x in ctx.scope):
                continue
            opts.append(v)
        res = None
        if not ctx.const and (not opts or g.ch(0.4)):
            lv = g.lvalue(ctx, lambda t: t is pt, False, d, 6)
            if lv:
                res = lv.s, lv.p, lv.R | lv.roots, lv.W
        if res is None:
            if not opts:
                return None
            v = r.choice(opts)
            if isinstance(v.t, ArrT) and same(v.t.el, pt.el):
                i = g.index(ctx, pt.back, v.t.n - 1 - pt.fwd, d, EMPTY)
                if strip(i.s) == "0" and g.ch(0.6):
                    res = v.name, 15, EMPTY, EMPTY
                elif g.ch(0.4):
                    res = "%s + %s" % (v.name, g.par(i, 13)), 12, i.R, i.W
                else:
                    res = "&%s[%s]" % (v.name, i.s), 14, i.R, i.W
            else:
                res = "&" + v.name, 14, EMPTY, EMPTY
        s, p, R, W = res
        if g.ch(0.06) and not isinstance(pt.el, (ArrT, PtrT)):
            c = "const " if pt.const else ""
            s = "(%s%s *)(%svoid *)%s" % (c, g.base(pt.el), c, s if p >= 14 else "(" + s + ")")
            p = 14
        return s, p, R, W

    def ptrexpr(g, ctx, d):
        """integer valued expression on pointers"""
        lv = g.lvalue(ctx, lambda t: isinstance(t, PtrT) and t.targets, False, 0, 10)
        if lv is None:
            return None
        pt = lv.t
        R, W = lv.R | lv.roots, lv.W
        s = lv.s if lv.p >= 14 else "(" + lv.s + ")"
        k = g.r.randrange(4)
        if k == 0:
            return E("%s %s 0" % (s, g.r.choice(["!=", "=="])), INT, 0, 1, 9, 0, R, W)
        if k == 1:
            return E("!" + s, INT, 0, 1, 14, 0, R, W)
        o = g.ptrval(ctx, pt, 0)
        if o is None or conflict(W, o[2]) or conflict(o[3], R):
            return None
        os = o[0] if o[1] >= 13 else "(" + o[0] + ")"
        if len(pt.targets) > 1 or k == 2:
            op = g.r.choice(["==", "!="] if len(pt.targets) > 1 else ["==", "!=", "<", ">", "<=", ">="])
            return E("%s %s %s" % (s, op, os), INT, 0, 1, PREC[op], 0, R | o[2], W | o[3])
        v = pt.targets[0]
        n = v.t.n - 1 if isinstance(v.t, ArrT) and same(v.t.el, pt.el) else 0
        return E("%s - %s" % (s, os), LONG, -n, n, 12, 0, R | o[2], W | o[3])

    # -------- calls
    def arg(g, ctx, p, d, promo):
        """argument text for parameter p -> (text, prec, R, W) or None"""
        t = p.t
        if isinstance(t, PtrT):
            return g.ptrarg(ctx, t, promo)
        if isinstance(t, StructT):
            e = g.sexpr(ctx, t, d)
            return e
        e = g.gen(ctx, d)
        if p.rng:
            e = g.coerce(e, *p.rng)
        else:
            e = g.tovar(e, t)
        if promo:
            pt = DOUBLE if t is FLOAT else t if isflt(t) else promote(t)
            x = g.cast(e, pt)
            if x is None:
                x = g.lit(1) if isint(pt) else g.flit(1, pt, 0)
                x = g.cast(x, pt)
            e = x
        return (e.s if e.p >= 2 else "(" + e.s + ")"), e.p, e.R, e.W

    def ptrarg(g, ctx, t, promo):
        need = t.fwd + 1
        c = []
        for v in ctx.scope:
            if v.volatile or v.reg or v.rng or (v.const and not t.const):
                continue
            if isinstance(v.t, ArrT) and same(v.t.el, t.el) and v.t.n >= need:
                c.append(v)
            elif need == 1 and same(v.t, t.el):
                c.append(v)
            elif isinstance(v.t, PtrT) and same(v.t.el, t.el) and v.t.fwd >= t.fwd and (t.const or not v.t.const):
                c.append(v)
        if not c:
            return None
        v = g.r.choice(c)
        R = EMPTY
        if isinstance(v.t, PtrT):
            s, R, roots = v.name, frozenset([v]), v.t.roots
        elif isinstance(v.t, ArrT) and same(v.t.el, t.el):
            k = g.r.randint(0, v.t.n - need)
            s, roots = (g.r.choice(["&%s[%d]", "%s + %d"]) % (v.name, k) if k else v.name), frozenset([v])
        else:
            s, roots = "&" + v.name, frozenset([v])
        if promo:
            s = "(%s)(%s)" % (g.decl(t, ""), s)
        g.touch(ctx, R | roots, EMPTY)
        return s, 2, R, EMPTY, roots

    def call(g, ctx, d, pred, stmt=False):
        c = [f for f in g.fns if pred(f.ret) and f.cost * ctx.mult < 20000
             and not (ctx.quiet and CRC in f.W)]
        if ctx.fn:
            c = [f for f in c if ctx.fn.cost + f.cost * ctx.mult < 60000]
        if not c or ctx.pure:
            return None
        f = g.r.choice(c)
        R, W, roots, args = EMPTY, EMPTY, EMPTY, []
        d = min(d, 2)
        for p in f.params:
            a = None
            for _ in range(3):
                a = g.arg(ctx, p, d if len(f.params) < 6 else min(d, 1), f.kr)
                if a is None:
                    return None
                if not (conflict(a[3], R | W) or conflict(W, a[2])):
                    break
                d = 0
            else:
                return None
            if len(a) > 4:
                roots |= a[4]
            R, W = R | a[2], W | a[3]
            args.append(a[0] if a[1] >= 2 else "(" + a[0] + ")")
        name = f.name
        if f.table:
            i = g.index(ctx, 0, f.table - 1, 0, EMPTY)
            if conflict(W, i.R):
                return None
            R |= i.R
            name = ("(*%s[%s])" if g.ch(0.5) else "%s[%s]") % (f.name, i.s)
        elif g.ch(0.05):
            name = "(*%s)" % name if g.ch(0.5) else "(%s)" % name
        fR, fW = frozenset(f.R), frozenset(f.W)
        if STAR in fR:
            fR = fR - {STAR} | roots
        if STAR in fW:
            fW = fW - {STAR} | roots
        g.touch(ctx, fR, fW)
        if ctx.fn:
            ctx.fn.cost += f.cost * ctx.mult
        # effects of the body are sequenced after the arguments
        return "%s(%s)" % (name, ", ".join(args)), f.ret, R | fR, W | fW

    def vcall(g, ctx, d):
        """variadic call; returns ulong"""
        r = g.r
        if ctx.pure or ctx.const:
            return None
        n = r.randint(1, 9 if g.ch(0.8) else 16)
        tags, args = "", []
        R, W = EMPTY, EMPTY
        for _ in range(n):
            k = r.choice("iiulmddLps" if g.vstruct else "iiulmddLp")
            if k == "p":
                v = r.choice(g.pointees_int)
                if any(x.name == v.name and x is not v for x in ctx.scope):
                    continue
                a = ("&%s[%d]" % (v.name, r.randrange(v.t.n)), 14, EMPTY, EMPTY)
                R |= frozenset([v])
                if conflict(W, R):
                    continue
                g.touch(ctx, frozenset([v]), EMPTY)
            elif k == "s":
                a = g.sexpr(ctx, g.vstruct, 0)
            else:
                t = {"i": INT, "u": UINT, "l": LONG, "m": ULONG, "d": DOUBLE, "L": LDBL}[k]
                e = g.cast(g.tovar(g.gen(ctx, min(d, 1)), t), t)
                if e is None:
                    continue
                a = e.s, e.p, e.R, e.W
            if conflict(a[3], R | W) or conflict(W, a[2]):
                continue
            R, W = R | a[2], W | a[3]
            tags += k
            args.append(a[0] if a[1] >= 2 else "(" + a[0] + ")")
        s = 'vsum(%s)' % ", ".join(['"%s"' % tags] + args)
        if ctx.fn:
            ctx.fn.cost += 10 * ctx.mult
        return E(s, ULONG, 0, ULONG.hi, 15, 0, R, W)

    # -------- struct-valued expressions -> (text, prec, R, W)
    def sexpr(g, ctx, t, d):
        r = g.r
        if d > 0 and not ctx.pure:
            k = r.randrange(8)
            if k < 3:
                c = g.call(ctx, d - 1, lambda x: x is t)
                if c:
                    return c[0], 15, c[2], c[3]
            elif k == 3:
                a, b = g.sexpr(ctx, t, d - 1), g.sexpr(ctx, t, d - 1)
                c = g.cond(ctx, d - 1)
                return ("(%s ? %s : %s)" % (g.par(c, 4), a[0], b[0] if b[1] >= 3 else "(" + b[0] + ")"), 15,
                        c.R | a[2] | b[2], c.W | a[3] | b[3])
            elif k == 4:
                lv = g.lvalue(ctx, lambda x: x is t, True, 0)
                if lv:
                    a = g.sexpr(ctx, t, d - 1)
                    if not conflict(a[3], lv.R | lv.roots) and not conflict(lv.W, a[2] | a[3]):
                        return ("(%s = %s)" % (lv.s, a[0]), 15, lv.R | a[2], lv.W | a[3] | lv.roots)
            elif k == 5:
                c = g.gen(ctx, 1)
                a = g.sexpr(ctx, t, d - 1)
                return "(%s, %s)" % (g.par(c, 2), a[0]), 15, c.R | a[2], c.W | a[3]
        lv = g.lvalue(ctx, lambda x: x is t, False, min(d, 1))
        if lv:
            return lv.s, lv.p, lv.R | lv.roots, lv.W
        v = t.home
        g.touch(ctx, frozenset([v]), EMPTY)
        return v.name, 15, frozenset([v]), EMPTY

    # -------- main arithmetic generator
    def cond(g, ctx, d):
        e = g.gen(ctx, d)
        return e

    def leaf(g, ctx):
        if ctx.const or g.ch(0.22):
            return g.literal(ctx)
        k = g.r.randrange(40)
        if k == 0:
            s = "".join(g.r.choice("abcxyzABC019 _+") for _ in range(8))
            i = g.index(ctx, 0, 8, 0, EMPTY)
            return E('"%s"[%s]' % (s, i.s), CHAR, 0, 127, 15, 0, i.R, i.W)
        if k == 1:
            v = g.r.choice(ctx.scope) if ctx.scope else None
            if v:
                return E("sizeof(%s)" % v.name if g.ch(0.5) else "sizeof %s" % v.name, ULONG, 1, 1 << 20, 14)
        lv = g.lvalue(ctx, isarith, False, 1)
        if lv is None:
            return g.literal(ctx)
        return g.read(lv)

    def gen(g, ctx, d):
        ctx.budget -= 1
        e = g.gen1(ctx, d) if ctx.budget > 0 else g.leaf(ctx)
        if e is None:
            e = g.leaf(ctx)
        if len(e.s) < 5 or e.bit:
            return e
        return e.like(s=g.mark(e.s, g.repl_text(e), "e"))

    def gen1(g, ctx, d):
        r = g.r
        if d <= 0:
            return g.leaf(ctx)
        c = ctx.const
        k = g.pick([(40, "bin"), (9, "cmp"), (7, "log"), (7, "cond"), (10, "un"), (13, "cast"), (6, "leaf"),
                    (2, "sizeof"), (0 if c else 9, "call"), (0 if c else 7, "asg"), (0 if c else 3, "comma"),
                    (0 if c else 3, "ptr"), (0 if c else 4, "guard"), (0 if c else 2, "smem"),
                    (0 if c else 2, "va"), (0 if c or ctx.noflt else 2, "big"), (3, "chain")])
        if k == "leaf":
            return g.leaf(ctx)
        if k in ("bin", "cmp"):
            a = g.gen(ctx, d - 1)
            b = g.gen(ctx, d - 1 if g.ch(0.7) else 0)
            if g.clash(a, b):
                b = g.literal(ctx)
            if k == "cmp":
                op = r.choice(["<", ">", "<=", ">=", "==", "!="])
            else:
                op = r.choice(["+", "-", "*", "+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>"])
            return g.fix(op, a, b)
        if k == "chain":
            e = g.gen(ctx, d - 1)
            for _ in range(r.randint(2, 7)):
                b = g.leaf(ctx)
                if g.clash(e, b):
                    continue
                op = r.choice(["+", "-", "*", "&", "|", "^", "/", "%", "<<", ">>", "<", "=="])
                x = g.fix(op, e, b) if g.ch(0.7) else g.fix(op, b, e)
                e = x or e
            return e
        if k == "log":
            a, b = g.cond(ctx, d - 1), g.cond(ctx, d - 1)
            op = r.choice(["&&", "||"])
            R, W = g.rw(a, b)
            p = PREC[op]
            return E("%s %s %s" % (g.par(a, p), op, g.par(b, p + 1)), INT, 0, 1, p, 0, R, W)
        if k == "cond":
            a, x, y = g.cond(ctx, d - 1), g.gen(ctx, d - 1), g.gen(ctx, d - 1)
            t = common(x.t, y.t)
            cx, cy = g.castok(x, t), g.castok(y, t)
            if cx is None or cy is None:
                x, y = g.toint(x), g.toint(y)
                t = common(x.t, y.t)
                cx, cy = g.castok(x, t), g.castok(y, t)
            R, W = g.rw(a, x, y)
            return E("%s ? %s : %s" % (g.par(a, 4), g.par(x, 2), g.par(y, 3)), t, min(cx[0], cy[0]),
                     max(cx[1], cy[1]), 3, max(cx[2], cy[2]), R, W, cx[3] and cy[3])
        if k == "un":
            a = g.gen(ctx, d - 1)
            op = r.choice("--~~!+")
            if op == "~":
                a = g.toint(a)
            e = g.un(op, a)
            if e is None:
                e = g.un(op, g.cast(a, UINT if a.t.size < 8 else ULONG))
            return e
        if k == "cast":
            e = g.gen(ctx, d - 1)
            for _ in range(1 if g.ch(0.7) else r.randint(2, 4)):
                t = r.choice(INTS if ctx.noflt else SCALARS)
                e = g.cast(e, t) or g.cast(g.coerce(e, 0, 1000), t)
            return e
        if k == "sizeof":
            if g.ch(0.5):
                a, b = g.gen(ctx, d - 1), g.gen(ctx, 0)
                n = common(a.t, b.t)
                op = r.choice("+-*") if g.ch(0.8) else "<<"
                if op == "<<":
                    if isflt(a.t) or isflt(b.t):
                        return None
                    n = promote(a.t)
                sz = n.size if isint(n) else {FLOAT: 4, DOUBLE: 8, LDBL: 16}[n]
                return E("sizeof(%s %s %s)" % (g.par(a, 13), op, g.par(b, 14)), ULONG, sz, sz, 14)
            t = r.choice(SCALARS + g.structs)
            sz = t.size if isint(t) else None
            return E("sizeof(%s)" % g.base(t), ULONG, sz or 1, sz or 1000, 14)
        if k == "call":
            c = g.call(ctx, d - 1, isarith)
            if c is None:
                return None
            s, t, R, W = c
            if isflt(t):
                return E(s, t, Fr(-t.m), Fr(t.m), 15, t.q, R, W)
            return E(s, t, t.lo, t.hi, 15, 0, R, W)
        if k == "asg":
            return None if ctx.pure else g.assign(ctx, d - 1)
        if k == "comma":
            a, b = g.gen(ctx, d - 1), g.gen(ctx, d - 1)
            if b.bit:
                b = g.un("+", b)
            R, W = g.rw(a, b)
            return E("(%s, %s)" % (g.par(a, 1), g.par(b, 2)), b.t, b.lo, b.hi, 15, b.q, R, W, b.nz)
        if k == "ptr":
            return g.ptrexpr(ctx, d)
        if k == "va":
            return g.vcall(ctx, d - 1)
        if k == "smem":
            t = r.choice(g.structs)
            if t.kind == "pun":
                return None
            fs = [f for f in t.fields if isarith(f.t)] if t.kind == "struct" else \
                [f for f in t.fields[:1] if isarith(f.t)]
            if not fs:
                return None
            c = g.call(ctx, d - 1, lambda x: x is t)
            if c is None:
                return None
            f = r.choice(fs)
            return g.read(LV("%s.%s" % (c[0], f.name), 15, f.t, EMPTY, c[2], c[3], width=f.width))
        if k == "big":
            # values above LONG_MAX through floating types
            t = r.choice([DOUBLE, LDBL, FLOAT])
            keep = {DOUBLE: 11, LDBL: 0, FLOAT: 40}[t]
            a = g.toint(g.gen(ctx, d - 1))
            a = g.cast(a, ULONG)
            if keep:
                a = g.bin("&", a, g.lit(ULONG.hi >> keep << keep, ULONG))
            f = g.cast(a, t)
            f = f or E("(%s)(%s)" % (t.name, a.s), t, 0, ULONG.hi, 14, 0, a.R, a.W)
            if g.ch(0.5):
                f = E("%s %s 0.5%s" % (f.s, r.choice("*"), t.suf), t, 0, Fr(ULONG.hi) / 2, 13, 1, a.R, a.W)
            # exact by construction although the interval check cannot see it
            hi = ULONG.hi if f.p == 14 else ULONG.hi // 2 + 1
            if hi != ULONG.hi and g.ch(0.3):
                return E("(unsigned long)(%s) >> 1" % f.s, ULONG, 0, LONG.hi, 11, 0, a.R, a.W)
            return E("(unsigned long)(%s)" % f.s, ULONG, 0, hi, 14, 0, a.R, a.W)
        if k == "guard":
            a = g.lvalue(ctx, lambda t: t in (INT, LONG), False, 0)
            if a is None:
                return None
            b = g.lvalue(ctx, lambda t: t is a.t, False, 0)
            if b is None or a.W or b.W or a.width or b.width or a.volatile or b.volatile:
                return None
            L = "" if a.t is INT else "L"
            M = "%d%s" % (a.t.hi, L)
            x, y = ("(%s)" % v.s if v.p < 15 else v.s for v in (a, b))
            R = a.R | a.roots | b.R | b.roots
            z = r.randrange(4)
            if z == 0:
                s = "((%s > 0 && %s > %s - %s) || (%s < 0 && %s < -%s - 1 - %s)) ? %s : %s + %s" % (
                    y, x, M, y, y, x, M, y, x, x, y)
            elif z == 1:
                s = "(%s ^ %s) < 0 ? %s + %s : %s" % (x, y, x, y, y)
            elif z == 2:
                o = r.choice("/%")
                s = "%s == 0 || (%s == -1 && %s < -%s) ? %s : %s %s %s" % (y, y, x, M, x, x, o, y)
            else:
                s = "%s >= 0 ? %s - (%s < 0 ? 0 : %s) : -(%s + 1)" % (x, x, y, y, x)
            return E("(%s)" % s, a.t, a.t.lo, a.t.hi, 15, 0, R)
        raise AssertionError(k)

    # -------- constants for initializers
    def constctx(g, noflt=False):
        c = Ctx(const=True)
        c.noflt = noflt
        c.budget = 12
        return c

    def initscalar(g, t, width=None):
        if isinstance(t, PtrT):
            return g.ptrval(g.constctx(), t, 0)[0]
        d = 0 if g.ch(0.7) else g.r.randint(1, 3)
        for noflt in (False, True):
            g.lossy = g.f2i = False
            e = g.gen(g.constctx(noflt), d)
            if width is not None:
                lo, hi = (-(1 << width - 1), (1 << width - 1) - 1) if t.signed else (0, (1 << width) - 1)
                e = g.coerce(e, lo, hi)
            elif isint(t) and g.ch(0.8):
                e = g.coerce(e, t.lo, t.hi)
            e = g.tovar(e, t)
            if isint(t) and isint(e.t) and width is None:
                g.lossy |= convr(e.lo, e.hi, t) != (e.lo, e.hi)
            # gcc -pedantic-errors calls a narrowing conversion of a constant
            # computed from floating operands an overflow (even one it creates
            # by moving casts over a mask); use integer operands only then
            x = strip(e.s)
            if not ((g.lossy or g.f2i and re.search(r"[&|^%*/<>?]", x)
                     or re.search(r"[&^%|]|<<|>>", re.sub(r"&&|\|\|", "", x))) and re.search(r"\.|\de|float|double", x)):
                break
        return e.s if e.p >= 2 else "(" + e.s + ")"

    def init(g, t, width=None):
        """fully or partially braced initializer for t"""
        if not isinstance(t, (ArrT, StructT)):
            s = g.initscalar(t, width)
            return "{%s}" % s if g.ch(0.03) else s
        if isinstance(t, ArrT) and t.el in (CHAR, UCHAR, SCHAR) and t.n and g.ch(0.4):
            s = g.string(g.r.randint(0, t.n))
            return s if g.ch(0.7) else "{" + s + "}"
        subs = g.subs(t)
        n = len(subs)
        if g.ch(0.3) and n > 1:
            n = g.r.randint(1, n)
            if any(has_ptr(x) for x, _ in subs[n:]):
                n = len(subs)
        items = []
        for x, w in subs[:n]:
            if isinstance(x, (ArrT, StructT)) and g.ch(0.35):
                items += g.flat(x)
            else:
                items.append(g.init(x, w))
        return "{%s%s}" % (", ".join(items), "," if g.ch(0.1) else "")

    def string(g, n):
        out = ""
        for _ in range(n):
            out += g.r.choice(list("abcdefgXYZ0189 _+") + ["\\n", "\\t", "\\\\", "\\\"", "\\001", "\\377", "\\x41\" \""])
        return '"' + out + '"'

    def subs(g, t):
        if isinstance(t, ArrT):
            return [(t.el, None)] * t.n
        if t.kind != "struct":
            return [(t.fields[0].t, t.fields[0].width)]
        return [(f.t, f.width) for f in t.fields]

    def flat(g, t):
        """complete list of initializers for t with the braces elided"""
        items = []
        for i, (x, w) in enumerate(g.subs(t)):
            # a leading brace would be taken as the one of t itself
            if isinstance(x, (ArrT, StructT)) and (i == 0 or g.ch(0.7)):
                items += g.flat(x)
            elif i == 0:
                items.append(g.initscalar(x, w))
            else:
                items.append(g.init(x, w))
        return items

    # -------- statements
    def ck(g, e):
        if isflt(e.t):
            e = g.fcoerce(e, 1 << 45, 40, LDBL)
        if isflt(e.t):
            return "ckd(%s);" % (e.s if e.p >= 2 else "(" + e.s + ")")
        return "ck(%s%s);" % ("(unsigned long)" if g.ch(0.5) else "", g.par(e, 14))

    def full(g, ctx, d=None):
        ctx.budget = 40
        if d is None:
            d = g.pick([(2, 1), (4, 2), (4, 3), (2, 4), (1, 5), (0.3, 7)])
        return g.gen(ctx, d)

    def st(g, s):
        return g.mark(s, ";", "s")

    def block(g, ctx, n, pre=(), ndecl=None):
        """{ declarations; statements } ; pre: leading statement texts"""
        r = g.r
        saved, sh, sl = ctx.scope, ctx.hoist, ctx.labels
        ctx.scope = list(saved)
        ctx.hoist = []
        ctx.nest += 1
        decls, after = [], []
        if ndecl is None:
            ndecl = r.choice([0, 0, 1, 2]) if ctx.nest > 1 else r.randint(2, 6)
        here = []
        late = []  # declared without initializer, visible once assigned
        for _ in range(ndecl):
            g.local(ctx, decls, after, here, late)
        ctx.scope += late
        stmts = [g.st(s) if s.startswith("\0") else s for s in pre] + after
        lab = None
        if ctx.nest <= 3 and n >= 3 and g.ch(0.2):
            lab, at = g.new("L"), r.randint(1, n - 1)
            ctx.labels = sl + [lab]
        for i in range(n):
            if lab and i == at:
                ctx.labels = sl
                stmts.append("%s: %s" % (lab, g.stmt(ctx)))
                continue
            stmts.append(g.stmt(ctx))
        decls += ctx.hoist
        ctx.scope, ctx.hoist, ctx.labels = saved, sh, sl
        ctx.nest -= 1
        return "{\n" + "\n".join(decls + stmts) + "\n}"

    def local(g, ctx, decls, after, here, late):
        r = g.r
        k = r.randrange(20)
        name = g.new("v")
        vis = [v for v in ctx.scope if not v.fixed and v not in here and not v.rng]
        hidden = None
        if vis and not after and g.ch(0.08):
            hidden = r.choice(vis)
            name = hidden.name

        def add(v):
            if hidden:
                ctx.scope = [x for x in ctx.scope if x.name != v.name]
            ctx.scope.append(v)
            here.append(v)
        if k < 11:
            t = r.choice(SCALARS)
            kind = r.randrange(10)
            if kind == 0:
                v = Var(name, t, static=True)
                add(v)
                decls.append(g.mark("static %s = %s;" % (g.decl(t, name), g.initscalar(t)), "", "d"))
                return
            v = Var(name, t, reg=kind == 1, const=kind == 2, volatile=kind == 3 and isint(t))
            q = "register " if v.reg else "const " if v.const else "volatile " if v.volatile else "auto " if kind == 4 else ""
            if hidden:
                add(v)
                ctx.scope.pop()
            e = g.tovar(g.full(ctx, r.randint(0, 3)), t)
            s = e.s if e.p >= 2 else "(" + e.s + ")"
            if g.ch(0.3) and not v.const:
                decls.append(g.mark("%s%s;" % (q, g.decl(t, name)), "", "d"))
                after.append("%s = %s;" % (name, s))
                if hidden:
                    ctx.scope = [x for x in ctx.scope if x.name != name]
                late.append(v)
                return
            else:
                decls.append(g.mark("%s%s = %s;" % (q, g.decl(t, name), s), "", "d"))
            if hidden:
                ctx.scope.append(v)
            else:
                add(v)
        elif k < 14:
            t = g.arrtype()
            v = Var(name, t, static=g.ch(0.15), const=g.ch(0.1))
            decls.append(g.mark("%s%s%s = %s;" % ("static " if v.static else "", "const " if v.const else "",
                                                   g.decl(t, name), g.braced(t)), "", "d"))
            add(v)
        elif k < 17:
            t = r.choice(g.structs)
            v = Var(name, t)
            if g.ch(0.5):
                if hidden:
                    add(v)
                    ctx.scope.pop()
                ctx.budget = 15
                i = g.sexpr(ctx, t, 2)[0]
                if hidden:
                    ctx.scope.append(v)
                    decls.append(g.mark("%s = %s;" % (g.decl(t, name), i), "", "d"))
                    return
            else:
                i = g.braced(t)
            decls.append(g.mark("%s = %s;" % (g.decl(t, name), i), "", "d"))
            add(v)
        else:
            # pointer to visible objects (or a shared global pointer type)
            name = g.new("p")
            hidden = None
            pt = r.choice(g.ptrs) if g.ch(0.3) else g.mkptr(ctx, [v for v in ctx.scope])
            if pt is None:
                return
            p = g.ptrval(ctx, pt, 0)
            if p is None:
                return
            decls.append(g.mark("%s = %s;" % (g.decl(pt, name), p[0]), "", "d"))
            add(Var(name, pt))

    def braced(g, t):
        s = g.init(t)
        return s if s[0] in '{"' else "{" + s + "}"

    def arrtype(g):
        r = g.r
        t = r.choice(SCALARS)
        if g.ch(0.15):
            t = r.choice(g.structs)
        if g.ch(0.3):
            return ArrT(ArrT(t, r.randint(1, 4)), r.randint(1, 4))
        return ArrT(t, r.choice([1, 2, 3, 4, 5, 7, 8]))

    def mkptr(g, ctx, vs, allow_pp=True):
        """new pointer type with random targets among vs"""
        r = g.r
        vs = [v for v in vs if not (v.reg or v.volatile or v.rng) and v.t]
        if not vs:
            return None
        v = r.choice(vs)
        el = v.t
        if isinstance(el, ArrT) and (not isinstance(el.el, ArrT) or g.ch(0.8)):
            el = el.el
        if isinstance(el, PtrT) and (not allow_pp or v.const):
            return None
        if isinstance(el, ArrT) and v.const:
            return None
        ts = [v]
        for w in vs:
            if w is not v and len(ts) < 3 and not (w.const and isinstance(el, (ArrT, PtrT))) and \
                    (same(w.t, el) or isinstance(w.t, ArrT) and same(w.t.el, el)) and g.ch(0.4):
                ts.append(w)
        n = min(w.t.n if isinstance(w.t, ArrT) and same(w.t.el, el) else 1 for w in ts)
        back = r.randint(0, min(2, n - 1))
        fwd = r.randint(0, n - 1 - back)
        const = any(w.const for w in ts) or (not isinstance(el, (ArrT, PtrT)) and g.ch(0.1))
        return PtrT(el, ts, back, fwd, const)

    def stmt(g, ctx):
        s = g.stmt1(ctx)
        if s is None:
            s = g.exprstmt(ctx)
        if ctx.fn:
            ctx.fn.cost += ctx.mult
        return g.st(s)

    def exprstmt(g, ctx):
        ctx.budget = 30
        e = g.assign(ctx, g.r.choice([1, 2, 2, 3, 4]))
        if e is None:
            if ctx.quiet:
                return ";"
            g.touch(ctx, EMPTY, frozenset([CRC]))
            return g.ck(g.full(ctx))
        return e.s + ";"

    def body(g, ctx, n):
        if ctx.nest > 3 or g.ch(0.15):
            return g.stmt(ctx) if ctx.nest <= 4 else g.st(g.exprstmt(ctx))
        return g.block(ctx, n)

    def stmt1(g, ctx):
        r = g.r
        deep = ctx.nest >= 4
        q = ctx.quiet
        k = g.pick([(30, "asg"), (0 if q else 14, "ck"), (0 if deep else 9, "if"), (0 if deep or ctx.loop > 2 else 10, "loop"),
                    (0 if deep else 5, "switch"), (4, "sasg"), (4, "pasg"), (0 if q else 4, "printf"), (5, "call"),
                    (0 if deep else 2, "block"), (3 if ctx.labels else 0, "goto"),
                    (4 if ctx.brk else 0, "brk"), (4 if ctx.cont else 0, "cont"), (2, "expr"), (3, "mem"),
                    (3, "fnorm"), (0 if deep or ctx.loop > 1 else 2, "back"), (3, "pwalk"),
                    (0 if deep else 1.5, "duff"), (1, "ret"), (1.5, "gotoin")])
        if k == "asg":
            return g.exprstmt(ctx)
        if k == "ck":
            g.touch(ctx, EMPTY, frozenset([CRC]))
            for _ in range(5):
                e = g.full(ctx)
                if not conflict(e.W, frozenset([CRC])) or True:
                    return g.ck(e)
        if k == "expr":
            e = g.full(ctx)
            return ("(void)" + g.par(e, 14) if g.ch(0.5) else e.s) + ";"
        if k == "if":
            c = g.full(ctx, r.choice([1, 2, 3]))
            s = "if (%s) %s" % (c.s, g.blk(ctx, r.randint(1, 3)))
            if g.ch(0.5):
                s += " else " + (g.body(ctx, r.randint(1, 3)))
            return s
        if k == "block":
            return g.block(ctx, r.randint(1, 4), ndecl=r.randint(1, 3))
        if k == "brk":
            return "if (%s) break;" % g.full(ctx, 1).s
        if k == "cont":
            return "if (%s) continue;" % g.full(ctx, 1).s
        if k == "goto":
            return "if (%s) goto %s;" % (g.full(ctx, 1).s, r.choice(ctx.labels))
        if k == "ret":
            if ctx.fn.name == "main" or ctx.nest < 2:
                return None
            return "if (%s) %s" % (g.full(ctx, 2).s, g.ret(ctx))
        if k == "loop":
            return g.loop(ctx)
        if k == "switch":
            return g.switch(ctx)
        if k == "sasg":
            t = r.choice(g.structs)
            lv = g.lvalue(ctx, lambda x: x is t, True, 1)
            if lv is None:
                return None
            ctx.budget = 20
            e = g.sexpr(ctx, t, r.randint(0, 3))
            if conflict(e[3], lv.R | lv.roots) or conflict(lv.W, e[2] | e[3]):
                return None
            # exact self/pointer overlap is fine, partial overlap cannot occur
            return "%s = %s;" % (lv.s, e[0])
        if k == "pasg":
            lv = g.lvalue(ctx, lambda x: isinstance(x, PtrT) and x.targets, True, 1)
            if lv is None or lv.roots & frozenset([STAR]):
                return None
            ctx.budget = 10
            e = g.ptrval(ctx, lv.t, 1)
            if e is None or conflict(e[3], lv.R | lv.roots) or conflict(lv.W, e[2] | e[3]):
                return None
            return "%s = %s;" % (lv.s, e[0])
        if k == "call":
            ctx.budget = 20
            c = g.call(ctx, 2, lambda t: True)
            return c and ("(void)" if g.ch(0.2) else "") + c[0] + ";"
        if k == "printf":
            return g.printf(ctx)
        if k == "mem":
            return g.mem(ctx)
        if k == "fnorm":
            lv = g.lvalue(ctx, isflt, True, 0)
            if lv is None or lv.W or lv.volatile:
                return None
            t = lv.t
            op = r.choice(["+", "-", "*", "/"])
            e = g.fcoerce(g.full(ctx, 2), 64, 2, t)
            if op == "/":
                e = g.lit(4)
            if conflict(e.W, lv.R | lv.roots) or g.binr(op, g.read(lv), e) is None:
                return None
            g.touch(ctx, lv.roots, lv.roots)
            L = lv.s if lv.p >= 14 else "(" + lv.s + ")"
            P = lv.s if lv.p >= 15 else "(" + lv.s + ")"
            if op in "+-" and g.ch(0.3):
                upd = r.choice([P + "++", P + "--", "++" + P, "--" + P])
            else:
                upd = "%s %s= %s" % (L, op, e.s if e.p >= 2 else "(" + e.s + ")")
            mid = "" if ctx.quiet else " ckd(%s);" % lv.s
            if mid:
                g.touch(ctx, EMPTY, frozenset([CRC]))
            return "{ %s;%s %s = (%s)((long)%s %% %d); }" % (upd, mid, L, t.name, L, t.m)
        if k == "back":
            c, l, n = g.new("c"), g.new("L"), r.randint(2, 5)
            ctx.hoist.append("int %s = 0;" % c)
            m, ctx.mult = ctx.mult, ctx.mult * n
            hs, ctx.loop = ctx.labels, ctx.loop + 1
            v = Var(c, INT, rng=(0, n - 1))
            ctx.scope.append(v)
            b = g.block(ctx, r.randint(1, 3))
            ctx.scope.remove(v)
            ctx.mult = m
            ctx.loop -= 1
            return "{ %s = 0;\n%s: %s\nif (++%s < %d) goto %s; }" % (c, l, b, c, n, l)
        if k == "pwalk":
            return g.pwalk(ctx)
        if k == "duff":
            if ctx.loop > 1:
                return None
            c, e, n = g.new("c"), g.coerce(g.full(ctx, 1), 1, 20), r.choice([2, 4])
            ctx.hoist.append("int %s, %sn;" % (c, c))
            m, ctx.mult = ctx.mult, ctx.mult * 20
            ctx.loop += 1
            sb, ctx.brk, sc, ctx.cont = ctx.brk, False, ctx.cont, False
            ss = [g.st(g.exprstmt(ctx)) for _ in range(n)]
            ctx.brk, ctx.cont = sb, sc
            ctx.loop -= 1
            ctx.mult = m
            s = "%s = %s; %sn = (%s + %d) / %d;\nswitch (%s %% %d) {\ncase 0: do { %s" % (c, e.s, c, c, n - 1, n, c, n, ss[0])
            for i in range(1, n):
                s += "\ncase %d: %s" % (n - i, ss[i])
            return "{ %s\n} while (--%sn > 0);\n}\n}" % (s, c)
        if k == "gotoin":
            l, x = g.new("L"), g.new("v")
            t = r.choice(INTS)
            e, f = g.tovar(g.full(ctx, 1), t), g.full(ctx, 1)
            lv = g.lvalue(ctx, isint, True, 0)
            if lv is None or lv.W or f.W:
                return None
            return "{ if (%s) goto %s;\nif (%s) { %s = 1; %s: %s = %s; %s = %s; } }" % (
                f.s, l, g.full(ctx, 1).s, g.decl(t, x), l, x, e.s if e.p > 1 else "(" + e.s + ")", lv.s, x)
        raise AssertionError(k)

    def blk(g, ctx, n):
        """statement safe before else (no dangling if)"""
        if ctx.nest > 3 or g.ch(0.1):
            return g.st(g.exprstmt(ctx))
        return g.block(ctx, n)

    def loop(g, ctx):
        r = g.r
        n = r.randint(1, 9 if ctx.mult < 30 else 3)
        t = r.choice(INTS + [INT] * 5)
        c = g.new("i")
        ctx.hoist.append("%s%s;" % ("register " if g.ch(0.1) else "", g.decl(t, c)))
        k = r.randrange(7)
        step = 1
        lo, hi = 0, n - 1
        ext = ""
        if g.ch(0.2):
            x = g.full(ctx, 1)
            ext = " && %s" % g.par(x, 6) if not x.W else ""
        if k == 0:
            step = r.randint(1, 3)
            h = "for (%s = 0; %s < %d%s; %s += %d) @" % (c, c, n, ext, c, step)
        elif k == 1:
            h = "for (%s = 0; %s < %d%s; %s) @" % (c, c, n, ext, r.choice([c + "++", "++" + c]))
        elif k == 2 and t.signed:
            h = "for (%s = %d; %s >= 0%s; %s--) @" % (c, n - 1, c, ext, c)
        elif k == 3:
            h = "%s = %d; while (%s-- > 0%s) @" % (c, n, c, ext)
        elif k == 4:
            h = "%s = 0; do @ while (++%s < %d%s);" % (c, c, n, ext)
        elif k == 5:
            lo, hi = 1, n
            h = "%s = 0; while (%s++ < %d%s) @" % (c, c, n, ext)
        else:
            h = "for (%s = 0; ; ++%s) { if (%s >= %d) break; @ }" % (c, c, c, n)
        v = Var(c, t, rng=(lo, hi))
        ctx.scope.append(v)
        sv = ctx.mult, ctx.brk, ctx.cont
        ctx.mult, ctx.brk, ctx.cont = ctx.mult * n, True, True
        ctx.loop += 1
        b = g.block(ctx, r.randint(1, 4)) if g.ch(0.85) or "do @" in h or "}" in h else g.st(g.exprstmt(ctx))
        ctx.loop -= 1
        ctx.mult, ctx.brk, ctx.cont = sv
        ctx.scope.remove(v)
        s = h.replace("@", b)
        return "{ " + s + " }" if h[0] == c[0] else s

    def switch(g, ctx):
        r = g.r
        e = g.toint(g.full(ctx, 2))
        n = r.randint(1, 6)
        if g.ch(0.8):
            m = r.choice([n, 7, 15])
            e = g.coerce(e, 0, m)
        else:
            m = None
        vals = set()
        t = promote(e.t)
        while len(vals) < n:
            v = r.randint(0, m + 1) if m is not None and g.ch(0.9) else g.rand_int_value(t)
            vals.add(convr(v, v, t)[0])
        vals = list(vals)
        dflt = r.randint(0, n) if g.ch(0.7) else -1
        out = []
        sv, ctx.brk = ctx.brk, True
        ctx.nest += 1
        ls, ctx.labels = ctx.labels, ctx.labels
        for i in range(n + 1):
            if i == dflt:
                out.append("default:")
                if g.ch(0.5):
                    out.append(g.stmt(ctx))
                    if g.ch(0.6):
                        out.append("break;")
            if i == n:
                break
            v = vals[i]
            c = g.lit(v)
            if g.ch(0.2) and INT.lo < v < INT.hi - 9:
                c.s = r.choice(["(%d + 3)" % (v - 3) if v > INT.lo + 9 else str(v), "%d - 2" % (v + 2),
                                "(int)%dL" % v if v >= 0 else "%d" % v, "1 ? %d : 0" % v])
            out.append("case %s:" % c.s)
            if g.ch(0.75):
                for _ in range(r.randint(1, 2)):
                    out.append(g.stmt(ctx))
                if g.ch(0.65):
                    out.append("break;")
        if out[-1].endswith(":"):
            out.append(";")
        ctx.nest -= 1
        ctx.brk, ctx.labels = sv, ls
        return "switch (%s) {\n%s\n}" % (e.s, "\n".join(out))

    def pwalk(g, ctx):
        r = g.r
        vs = [v for v in ctx.scope if isinstance(v.t, ArrT) and isarith(v.t.el) and not v.volatile and not v.reg]
        if not vs or ctx.mult > 100:
            return None
        v = r.choice(vs)
        el, n = v.t.el, v.t.n
        p = g.new("q")
        ctx.hoist.append("%s%s;" % ("const " if v.const else "", g.decl(el, "*" + p)))
        g.touch(ctx, frozenset([v]), EMPTY)
        acc = g.lvalue(ctx, lambda t: t in (ULONG, UINT), True, 0)
        if acc is None or acc.W or acc.width or acc.volatile:
            return None
        g.touch(ctx, acc.roots, acc.roots)
        A = acc.s if acc.p >= 14 else "(" + acc.s + ")"
        if v in acc.roots or STAR in acc.roots:
            return None
        ct = "(long)" if isflt(el) else "(unsigned long)" if el is LONG else ""
        # integer conversion of the values is always in range
        up = "%s %s= %s" % (A, r.choice("+^-"), ct)
        k = r.randrange(5)
        if ctx.fn:
            ctx.fn.cost += n * ctx.mult
        if k == 0:
            return "for (%s = %s; %s < %s + %d; %s++) %s*%s;" % (p, v.name, p, v.name, n, p, up, p)
        if k == 1:
            return "{ %s = %s + %d; while (%s > %s) %s*--%s; }" % (p, v.name, n, p, v.name, up, p)
        if k == 2:
            return "{ %s = &%s[0]; do %s*%s++; while (%s != &%s[%d]); }" % (p, v.name, up, p, p, v.name, n)
        if k == 3 or v.const or isflt(el):
            return "{ %s = %s; %s += %d; %s -= %d; %s*%s; %s(%s - %s); }" % (
                p, v.name, p, n, p, r.randint(1, n), up, p, "%s += " % A, p, v.name)
        g.touch(ctx, EMPTY, frozenset([v]))
        if not promote(el).signed or el.size < 4:
            return "for (%s = %s; %s != %s + %d; ) %s;" % (
                p, v.name, p, v.name, n, r.choice(["(*%s++)++", "*%s++ += 3", "--*%s++", "*%s++ ^= 0x55"]) % p)
        return "for (%s = %s; %s != %s + %d; ) *%s++ ^= 0x55;" % (p, v.name, p, v.name, n, p)

    def mem(g, ctx):
        r = g.r
        vs = [v for v in ctx.scope if isinstance(v.t, ArrT) and isint(v.t.el) and not v.const and not v.volatile]
        if not vs:
            return None
        v = r.choice(vs)
        ws = [w for w in ctx.scope if w is not v and isinstance(w.t, ArrT) and w.t.el is v.t.el and not w.volatile]
        if ws and g.ch(0.5):
            w = r.choice(ws)
            g.touch(ctx, frozenset([w]), frozenset([v]))
            n = min(v.t.n, w.t.n)
            return "memcpy(%s, %s, %s);" % (v.name, w.name, "%d * sizeof(%s)" % (n, v.t.el.name) if n != w.t.n
                                            else "sizeof %s" % w.name)
        g.touch(ctx, frozenset([v]), frozenset([v]))
        if g.ch(0.3) and v.t.n > 1:
            return "memmove(%s + 1, %s, %d * sizeof *%s);" % (v.name, v.name, v.t.n - 1, v.name)
        return "memset(%s, %d, sizeof %s);" % (v.name, r.choice([0, 0, 1, 255, -1]), v.name)

    def printf(g, ctx):
        r = g.r
        if ctx.mult > 60:
            return None
        F = {INT: ["%d", "%5d", "%-6d", "%+d", "%05d", "%c"], UINT: ["%u", "%x", "%#o", "%X"], LONG: ["%ld", "%12ld"],
             ULONG: ["%lu", "%lx", "%#lx"], DOUBLE: ["%.8f", "%g", "%.3e", "%10.2f"], LDBL: ["%.10Lf", "%Lg"]}
        fmt, args, R, W = [], [], EMPTY, EMPTY
        ctx.budget = 30
        for _ in range(r.randint(1, 5 if g.ch(0.8) else 11)):
            t = r.choice(list(F))
            f = r.choice(F[t])
            e = g.gen(ctx, r.randint(0, 2))
            if f == "%c":
                e = g.coerce(e, 65, 90)
            e = g.cast(g.tovar(e, t), t)
            if e is None or conflict(e.W, R | W) or conflict(W, e.R):
                continue
            R, W = R | e.R, W | e.W
            fmt.append(f)
            args.append(e.s)
        if not args or conflict(W, frozenset([CRC])) and False:
            return None
        g.touch(ctx, EMPTY, frozenset([CRC]))
        return 'printf("%s\\n", %s);' % (" ".join(fmt), ", ".join(args))

    # -------- functions
    def ret(g, ctx):
        t = ctx.fn.ret
        if t is None:
            return "return;"
        ctx.budget = 25
        if isinstance(t, StructT):
            s = g.sexpr(ctx, t, 2)[0]
        else:
            s = g.tovar(g.gen(ctx, 3), t).s
        return "return %s;" % s if g.ch(0.7) else "return (%s);" % s

    def signature(g):
        r = g.r
        ret = g.pick([(8, None), (30, "int"), (12, "s"), (5, "f")])
        ret = {"int": r.choice(INTS), "s": r.choice(g.structs), "f": r.choice(FLTS), None: None}[ret]
        n = r.choice([0, 1, 2, 2, 3, 3, 4, 5, 6]) if g.ch(0.82) else r.randint(7, 15)
        ps = []
        for _ in range(n):
            k = r.randrange(20)
            if k < 13:
                t = r.choice(SCALARS)
                rng = (0, r.choice([1, 3, 7])) if isint(t) and g.ch(0.1) else None
                ps.append(Param(None, t, rng))
            elif k < 16:
                ps.append(Param(None, r.choice(g.structs)))
            else:
                w = r.random()
                if w < 0.6:
                    ps.append(Param(None, PtrT(r.choice([v.t.el for v in g.pointees]), None, 0, r.choice([0, 0, 1, 2, 3]), g.ch(0.3))))
                elif w < 0.85:
                    ps.append(Param(None, PtrT(r.choice(g.structs), None, 0, 0, g.ch(0.3))))
                else:
                    ps.append(Param(None, PtrT(g.mat.t.el, None, 0, g.mat.t.n - 1)))
        return ret, ps

    def rett(g, t, inner):
        return "void " + inner if t is None else g.decl(t, inner)

    def params_text(g, ps, names=True):
        if not ps:
            return "void"
        out = []
        for p in ps:
            nm = p.name if names else ""
            if isinstance(p.t, PtrT) and isarith(p.t.el) and names and g.ch(0.3):
                out.append(("const " if p.t.const else "") + g.decl(p.t.el, "%s[%s]" % (nm, g.r.choice(["", str(p.t.fwd + 1)]))))
            else:
                out.append(g.decl(p.t, nm))
        return ", ".join(out)

    def function(g, sig=None, protos=None):
        r = g.r
        ret, ps = sig or g.signature()
        ps = [Param(g.new("a"), p.t, p.rng) for p in ps]
        f = Fn(g.new("f"), ret, ps, kr=bool(ps) and sig is None and g.ch(0.25))
        scope = list(g.globals)
        for p in ps:
            if f.kr and p.rng and p.t.size < 4:
                p.rng = None
            scope.append(Var(p.name, p.t, rng=p.rng))
        ctx = Ctx(f, scope)
        ctx.quiet = g.ch(0.45)
        body = g.block(ctx, r.randint(3, 9))
        tail = ""
        if ret is not None or g.ch(0.2):
            tail = g.ret(ctx) + "\n"
        assert body.endswith("}")
        # the final return sits outside the block, seeing params and globals
        st = "static " if g.ch(0.8) else ""
        body = "{\n%s\n%s}" % (body, tail)
        if f.kr:
            head = g.rett(ret, "%s(%s)" % (f.name, ", ".join(p.name for p in ps)))
            head = "%s%s\n%s" % (st, head, "".join("%s;\n" % g.decl(p.t, p.name) for p in ps))
            proto = None  # "int f();" is valid C89 but clang -pedantic-errors rejects it
        else:
            head = "%s%s\n" % (st, g.rett(ret, "%s(%s)" % (f.name, g.params_text(ps))))
            proto = "%s%s;" % (st, g.rett(ret, "%s(%s)" % (f.name, g.params_text(ps, g.ch(0.3))))) if g.ch(0.4) else None
        if proto:
            g.protos.append(g.mark(proto, "", "d"))
        g.out.append(g.mark(head + body, "", "f"))
        f.R = {v for v in f.R if v.static}
        f.W = {v for v in f.W if v.static}
        f.cost += 3
        return f

    def group(g):
        """functions sharing a signature, called through a table"""
        r = g.r
        sig = g.signature()
        n = r.randint(2, 4)
        fs = [g.function(sig) for _ in range(n)]
        t = Fn(g.new("ftab"), sig[0], fs[0].params)
        for f in fs:
            t.R |= f.R
            t.W |= f.W
        t.cost = max(f.cost for f in fs) + 2
        t.table = n
        pt = g.params_text(sig[1], False)
        inits = ", ".join(("&" if g.ch(0.3) else "") + f.name for f in fs)
        if g.ch(0.4):
            td = g.new("fn_t")
            g.out.append(g.mark("typedef %s;\nstatic %s%s[%d] = {%s};" % (
                g.rett(sig[0], "(*%s)(%s)" % (td, pt)), td + " ", t.name, n, inits), "", "d"))
        else:
            g.out.append(g.mark("static %s = {%s};" % (g.rett(sig[0], "(*%s[%d])(%s)" % (t.name, n, pt)), inits), "", "d"))
        g.fns += fs[:1] + [t, t]
        if g.ch(0.5):  # call through a function pointer parameter
            ps = [Param(g.new("a"), p.t, p.rng) for p in sig[1]]
            a = Fn(g.new("ap"), sig[0], ps)
            a.R, a.W, a.cost = set(t.R), set(t.W), t.cost + 2
            call = "%s(%s)" % (r.choice(["fp", "(*fp)", "(**fp)"]), ", ".join(p.name for p in ps))
            g.out.append(g.mark("static %s\n{\n%s%s;\n}" % (
                g.rett(sig[0], "%sx(%s)" % (a.name, ", ".join([g.rett(sig[0], "(*fp)(%s)" % pt)] + (
                    [g.params_text(ps)] if ps else [])))), "return " if sig[0] else "", call), "", "f"))
            g.out.append(g.mark("static %s\n{\n%s%sx(%s);\n}" % (
                g.rett(sig[0], "%s(%s)" % (a.name, g.params_text(ps))), "return " if sig[0] else "", a.name,
                ", ".join([r.choice(fs).name] + [p.name for p in ps])), "", "f"))
            g.fns.append(a)

    # -------- templates
    def templates(g):
        r = g.r
        P = Param

        def add(f, txt, R=(), W=(), cost=20):
            f.R, f.W, f.cost = set(R), set(W), cost
            g.out.append(g.mark(txt, "", "f"))
            g.fns.append(f)
        # recursion, with a struct travelling through the frames
        if g.ch(0.6):
            t = r.choice(g.structs)
            n = g.new("rec")
            T = r.choice(INTS)
            fs = [f for f in t.fields if isint(f.t) and f.width is None] if t.kind == "struct" else []
            use = "(unsigned long)s.%s" % r.choice(fs).name if fs else "2ul"
            upd = "s.%s ^= (n & 15);" % r.choice(fs).name if fs else ""
            f = Fn(n, ULONG, [P("n", T, (0, 12)), P("s", t), P("k", ULONG)])
            add(f, "static unsigned long %s(%s n, %s, unsigned long k)\n{\nunsigned long a[3];\na[0] = k; a[1] = %s; a[2] = n;\n"
                "%s\nif (n <= 0) return a[0] * 3 + a[1];\nreturn %s(n - 1, s, k * 5 + 1) + a[n %% 3] + (n > 6 ? %s(n - %d, s, a[1]) : 0);\n}"
                % (n, T.name, g.decl(t, "s"), use, upd, n, n, r.randint(4, 7)), cost=80)
        # list / tree on static nodes
        if g.ch(0.4):
            n, N, T = g.new("node"), r.randint(3, 9), r.choice(SCALARS)
            f = Fn("f" + n, LONG, [P("a", INT), P("b", UINT)])
            c = "(long)" if isflt(T) else ""
            add(f, "struct %s { %s; struct %s *next, *kid[2]; };\nstatic long f%s(int a, unsigned b)\n{\n"
                "struct %s pool[%d], *head = NULL, **pp, *q;\nint i; long s = 0;\n"
                "for (i = 0; i < %d; i++) {\nq = pool + i; q->v = %s((a >> i) & 63); q->kid[0] = q->kid[1] = 0;\n"
                "for (pp = &head; *pp && (*pp)->v < q->v; pp = &(*pp)->next) ;\nq->next = *pp; *pp = q;\n"
                "if (i) { struct %s *t = pool; while (t->kid[(b >> i) & 1]) t = t->kid[(b >> i) & 1]; t->kid[(b >> i) & 1] = q; }\n}\n"
                "for (q = head; q; q = q->next) s = (s * 7 + %sq->v) %% 1000003;\n"
                "for (q = pool; q != NULL; q = q->kid[b & 1], b >>= 1) s += %sq->v * (q - pool);\nreturn s;\n}"
                % (n, g.decl(T, "v"), n, n, n, N, N, "(%s)" % T.name, n, c, c if not isflt(T) else "(long)"), cost=150)
        # strings
        if g.ch(0.5):
            n = g.new("str")
            f = Fn(n, INT, [P("a", INT, (0, 25)), P("b", UINT)])
            w = "".join(r.choice("abcdefghijklmnopqrstuvwxyz") for _ in range(26))
            add(f, 'static int %s(int a, unsigned b)\n{\nstatic const char *const tab[] = {"%s", "%s", "x" "yz\\0hidden", ""};\n'
                'char buf[64]; const char *s; char *d = buf;\nint n = 0;\nfor (s = tab[0] + a; (*d = *s) != \'\\0\'; ++s, ++d) ;\n'
                'strcat(buf, tab[b %% 4]);\nfor (s = buf; *s; s++) switch (*s) { case \'a\': case \'e\': n += 3; case \'i\': n++; break; '
                'default: n ^= *s; }\nreturn n * 100 + (int)strlen(buf) + (strcmp(tab[1], buf) > 0) + (int)(sizeof tab / sizeof *tab) + (int)sizeof("%s");\n}'
                % (n, w, w[::-1][:r.randint(1, 26)], w[:r.randint(1, 9)]), cost=80)
        # unsized arrays and address constants
        if g.ch(0.5):
            n, k = g.new("tab"), r.randint(2, 9)
            T = r.choice(INTS)
            f = Fn(n, LONG, [P("a", UINT)])
            add(f, "static %s %s_a[] = {%s};\nstatic %s *const %s_e = %s_a + sizeof %s_a / sizeof %s_a[0];\n"
                "static long %s(unsigned a)\n{\n%s *p = %s_a + a %% %d;\nlong n = %s_e - p;\nwhile (p < %s_e) n = (n ^ (long)*p++) >> 1;\nreturn n;\n}"
                % (T.name, n, ", ".join(g.initscalar(T) for _ in range(k)), T.name, n, n, n, n, n, T.name, n, k, n, n), cost=30)
        # bubble sort with callback, generic through void *
        if g.ch(0.35):
            n, T = g.new("srt"), r.choice(SCALARS)
            f = Fn(n, ULONG, [P("a", ULONG)])
            add(f, "static int %s_c(const void *a, const void *b)\n{\nconst %s *x = a, *y = b;\nreturn *x < *y ? -1 : *x > *y;\n}\n"
                "static void %s_s(void *b, size_t n, size_t w, int (*cmp)(const void *, const void *))\n{\n"
                "unsigned char *p = b, t; size_t i, j, k;\nfor (i = 0; i < n; i++) for (j = 0; j + 1 < n - i; j++)\n"
                "if (cmp(p + j * w, p + (j + 1) * w) > 0)\nfor (k = 0; k < w; k++) { t = p[j * w + k]; p[j * w + k] = p[(j + 1) * w + k]; p[(j + 1) * w + k] = t; }\n}\n"
                "static unsigned long %s(unsigned long a)\n{\n%s v[9]; int i; unsigned long s = 0;\n"
                "for (i = 0; i < 9; i++) v[i] = (%s)((long)((a >> (i * 7)) & 127) - 64);\n%s_s(v, 9, sizeof v[0], %s_c);\n"
                "for (i = 0; i < 9; i++) s = s * 131 + (unsigned long)(long)v[i];\nreturn s;\n}"
                % (n, T.name, n, n, T.name, T.name, n, n), cost=1500)

    def varargs(g):
        t = g.vstruct
        body = """switch (*tags) {
case 'i': r += (unsigned long)va_arg(ap, int); break;
case 'u': r ^= va_arg(ap, unsigned); break;
case 'l': r += (unsigned long)va_arg(ap, long); break;
case 'm': r -= va_arg(ap, unsigned long); break;
case 'd': r += (unsigned long)(long)(va_arg(ap, double) * 256.0); break;
case 'L': r ^= (unsigned long)(long)(va_arg(ap, long double) * 1024.0L); break;
case 'p': r += (unsigned long)*va_arg(ap, int *); break;
"""
        if t:
            body += "case 's': { %s; s = va_arg(ap, %s); r += h_%s(&s); break; }\n" % (g.decl(t, "s"), g.base(t), t.tag)
        body += "}\n"
        if g.ch(0.5):
            return ("static unsigned long vsum2(const char *tags, va_list ap)\n{\nunsigned long r = 7;\n"
                    "while (*tags) {\nr = r * 33;\n" + body + "tags++;\n}\nreturn r;\n}\n"
                    "static unsigned long vsum(const char *tags, ...)\n{\nva_list ap; unsigned long r;\n"
                    "va_start(ap, tags);\nr = vsum2(tags, ap);\nva_end(ap);\nreturn r;\n}")
        return ("static unsigned long vsum(const char *tags, ...)\n{\nva_list ap; unsigned long r = 5;\nva_start(ap, tags);\n"
                "for (; *tags; ++tags) {\nr = r * 31;\n" + body + "}\nva_end(ap);\nreturn r;\n}")

    # -------- hashing of whole objects
    def hashstmts(g, s, t, depth=0):
        """statements folding object s into h"""
        if isint(t):
            return ["h = h * 31 + (unsigned long)%s;" % s]
        if isflt(t):
            return ["h = h * 31 + (unsigned long)(long)(%s * 1024);" % s]
        if isinstance(t, PtrT):
            if isarith(t.el):
                return ["h = h * 31 + (unsigned long)%s*%s;" % ("(long)" if isflt(t.el) else "", s)]
            return ["h = h * 31 + (%s != 0);" % s]
        if isinstance(t, StructT):
            return ["h = h * 31 + h_%s(&%s);" % (t.tag, s)]
        i = "ijk"[depth]
        b = g.hashstmts("%s[%s]" % (s, i), t.el, depth + 1)
        return ["for (%s = 0; %s < %d; %s++) %s" % (i, i, t.n, i, b[0])]

    # -------- type construction
    def bitfields(g, total=None):
        r = g.r
        out = []
        left = total
        for _ in range(100):
            w = r.choice([1, 2, 3, 5, 7, 8, 9, 13, 15, 16, 17, 24, 31, 32])
            if total:
                w = min(w, left)
                left -= w
            t = r.choice([INT, UINT, UINT])
            out.append(Field(g.new("b"), t, w))
            if total and not left or not total and (len(out) > 6 or g.ch(0.3)):
                break
        return out

    def mkstruct(g):
        r = g.r
        k = r.random()
        if k < 0.15:
            size = r.choice([4, 8])

            def sub():
                z = [ArrT(t, size // t.size) if size > t.size else t for t in INTS if t.size <= size]
                q = r.randrange(6)
                if q == 0:
                    return "bits"
                if q == 1 and size == 8:
                    return "mix"
                return r.choice(z)
            fs = []
            for _ in range(r.randint(2, 5)):
                t = sub()
                if t == "bits":
                    t = StructT(g.new("B"), g.bitfields(32) + (g.bitfields(32) if size == 8 else []))
                    g.structdef(t)
                elif t == "mix":
                    t = StructT(g.new("M"), [Field(g.new("m"), x) for x in r.choice(
                        [[USHORT, SHORT, INT], [INT, CHAR, UCHAR, SHORT], [ArrT(CHAR, 4), UINT], [UCHAR, SCHAR, USHORT, ArrT(SHORT, 2)]])])
                    g.structdef(t)
                fs.append(Field(g.new("u"), t))
            return StructT(g.new("U"), fs, "pun")
        if k < 0.23:
            fs = [Field(g.new("u"), r.choice(SCALARS + [ArrT(CHAR, 5), ArrT(FLOAT, 3)])) for _ in range(r.randint(1, 4))]
            return StructT(g.new("U"), fs, "first")
        fs = []
        small = g.ch(0.35)
        for _ in range(r.randint(1, 3) if small else r.randint(2, 7)):
            q = r.randrange(20)
            if q < 10:
                fs.append(Field(g.new("m"), r.choice(SCALARS)))
            elif q < 13:
                fs += g.bitfields()
            elif q < 16:
                a = ArrT(r.choice(SCALARS), r.randint(1, 3 if small else 5))
                if g.ch(0.2):
                    a = ArrT(a, r.randint(1, 3))
                fs.append(Field(g.new("m"), a))
            elif q < 18 and g.structs and not small:
                t = r.choice(g.structs)
                if nscalars(t) < 25:
                    fs.append(Field(g.new("m"), ArrT(t, r.randint(1, 3)) if g.ch(0.25) else t))
            elif g.ptrs:
                fs.append(Field(g.new("m"), r.choice(g.ptrs)))
        if not fs:
            fs.append(Field(g.new("m"), r.choice(SCALARS)))
        return StructT(g.new("S"), fs)

    def structdef(g, t):
        r = g.r
        lines = []
        for f in t.fields:
            if f.width is not None:
                nm = r.choice(["int", "signed int", "signed"]) if f.t.signed else r.choice(["unsigned", "unsigned int"])
                lines.append("%s %s : %d;" % (nm, f.name, f.width))
                if t.kind == "struct" and t.tag[0] == "S" and g.ch(0.08):
                    lines.append(r.choice(["int : 0;", "unsigned : 3;", "int : 11;"]))
            else:
                lines.append(g.decl(f.t, f.name) + ";")
        d = "%s %s {\n%s\n}" % (t.kw, t.tag, "\n".join(lines))
        if g.ch(0.3):
            t.td = t.tag + "_t"
            d = "typedef " + d + " " + t.td
        g.out.append(g.mark(d + ";", "", "d"))
        b = []
        fs = t.fields[:1] if t.kind == "first" else t.fields
        for f in fs:
            b += g.hashstmts("p->" + f.name, f.t)
        x = "\n".join(map(g.st, b))
        ds = "".join("int %s; " % i for i in "ijk" if "; %s++" % i in x)
        g.out.append(g.mark("static unsigned long h_%s(const %s *p)\n{\n%sunsigned long h = %d;\n%s\nreturn h;\n}" % (
            t.tag, t.kw + " " + t.tag, ds, r.randint(1, 99), x), "", "f"))

    def globalvar(g, t, const=False, volatile=False, fixed=False, name=None):
        v = Var(name or g.new("g"), t, True, const, None, volatile, False, fixed)
        q = ("static " if g.ch(0.7) else "") + ("const " if const else "") + ("volatile " if volatile else "")
        if not const and not has_ptr(t) and g.ch(0.15):
            g.out.append(g.mark("%s%s;" % (q, g.decl(t, v.name)), "", "d"))
        else:
            i = g.braced(t) if isinstance(t, (ArrT, StructT)) else g.initscalar(t)
            g.out.append(g.mark("%s%s = %s;" % (q, g.decl(t, v.name), i), "", "d"))
        g.globals.append(v)
        return v

    def program(g):
        r = g.r
        g.protos = []
        g.out = ["""static unsigned long crc = 1;
static void ck(unsigned long v)
{
crc = (crc << 5 | crc >> 59) ^ (v + 0x9e37UL);
}
static void ckd(long double v)
{
ck((unsigned long)(long)(v * 1024.0L));
}"""]
        for _ in range(r.randint(0, 2)):
            v, items = 0, []
            for _ in range(r.randint(1, 5)):
                n = g.new("E")
                if g.ch(0.4):
                    c = g.constctx(True)
                    e = g.toint(g.gen(c, 2))
                    e = g.coerce(e, -1000, 1000)
                    if e.lo != e.hi:
                        e = g.lit(r.randint(-50, 50))
                    v = e.lo
                    items.append("%s = %s" % (n, e.s if e.p >= 3 else "(" + e.s + ")"))
                else:
                    items.append(n)
                g.enums.append((n, v))
                v += 1
            g.out.append("enum %s { %s };" % (g.new("En"), ", ".join(items)))
        # arrays that pointers in structures refer to
        g.pointees = []
        g.pointees_int = [g.globalvar(ArrT(INT, r.randint(4, 8)), fixed=True)]
        g.pointees += g.pointees_int
        for _ in range(r.randint(1, 3)):
            g.pointees.append(g.globalvar(ArrT(r.choice(SCALARS), r.randint(3, 8))))
        g.mat = g.globalvar(ArrT(ArrT(r.choice(SCALARS), r.randint(2, 4)), r.randint(2, 4)), fixed=True)
        for v in g.pointees:
            v.fixed = True  # never shadowed: struct pointer fields refer to them
        for _ in range(r.randint(2, 3)):
            p = g.mkptr(None, g.pointees)
            if p:
                g.ptrs.append(p)
        for _ in range(r.randint(2, 6)):
            t = g.mkstruct()
            g.structdef(t)
            g.structs.append(t)
            t.home = g.globalvar(t, fixed=True)
        c = [t for t in g.structs]
        g.vstruct = r.choice(c) if g.ch(0.7) else None
        g.out.append(g.mark(g.varargs(), "", "f"))
        for _ in range(r.randint(3, 9)):
            k = r.randrange(12)
            if k < 5:
                t = r.choice(SCALARS)
                g.globalvar(t, const=g.ch(0.1), volatile=isint(t) and g.ch(0.12))
            elif k < 8:
                g.globalvar(g.arrtype(), const=g.ch(0.15))
            elif k < 10:
                g.globalvar(r.choice(g.structs))
            else:
                p = r.choice(g.ptrs) if g.ch(0.5) and g.ptrs else g.mkptr(None, g.globals)
                if p:
                    if g.ch(0.25):
                        g.globalvar(ArrT(p, r.randint(1, 4)))
                    else:
                        g.globalvar(p, fixed=True)
        g.templates()
        for _ in range(r.randint(2, 6)):
            if g.ch(0.2):
                g.group()
            else:
                g.fns.append(g.function())
        mn = Fn("main", INT, [])
        ctx = Ctx(mn, g.globals)
        body = []
        for f in list(dict.fromkeys(g.fns)):
            c = Ctx(mn, g.globals)
            for _ in range(r.randint(1, 3)):
                c.budget = 25
                save, g.fns = g.fns, [f]
                x = g.call(c, 2, lambda t: True)
                g.fns = save
                if x is None:
                    continue
                s, t, _, W = x
                if t is None:
                    body.append(g.st(s + ";"))
                elif isinstance(t, StructT):
                    body.append(g.st("{ %s; t = %s; ck(h_%s(&t)); }" % (g.decl(t, "t"), s, t.tag)))
                else:
                    body.append(g.st("ck%s(%s);" % ("d" if isflt(t) else "", s)))
            body.append(g.st('printf("%s %%lu\\n", crc);' % f.name))
        b = g.block(ctx, r.randint(3, 8))
        body.append(g.mark(b, ";", "s"))
        fin = []
        for v in g.globals:
            hs = g.hashstmts(v.name, v.t)
            fin.append(g.st('{ %sunsigned long h = 0; %s printf("%s %%lu\\n", h); ck(h); }' % (
                "".join("int %s; " % i for i in "ijk" if "; %s++" % i in hs[0]), " ".join(hs), v.name)))
        for t in g.structs:
            fs = [f for f in t.fields if f.width is None]
            s = 'printf("%s %%lu' % t.tag + " %lu" * len(fs) + '\\n", (unsigned long)sizeof(%s)' % g.base(t)
            for f in fs:
                s += ", (unsigned long)offsetof(%s, %s)" % (g.base(t), f.name)
            fin.append(g.st(s + ");"))
        g.out.append("int main(void)\n{\n%s\n%s\nprintf(\"crc %%lu\\n\", crc);\nreturn (int)(crc & 63);\n}" % (
            "\n".join(body), "\n".join(fin)))
        head = "#include <stdio.h>\n#include <string.h>\n#include <stddef.h>\n#include <stdarg.h>\n"
        # prototypes go after types: just before the first function using them
        i = next(i for i, s in enumerate(g.out) if "vsum(" in s)
        return "/* seed %d */\n" % g.seed + head + "\n".join(g.out[:i + 1] + g.protos + g.out[i + 1:]) + "\n"


def indent(src):
    out, d = [], 0
    for ln in src.split("\n"):
        ln = ln.strip()
        if not ln or ln == ";":
            if ln:
                out.append("    " * d + ln)
            continue
        code = re.sub(r"\"(\\.|[^\"\\])*\"|'(\\.|[^'\\])*'", "", ln)
        lead = len(code) - len(code.lstrip("}"))
        out.append("    " * max(0, d - lead) + ln)
        d += code.count("{") - code.count("}")
    return "\n".join(out) + "\n"


def generate(seed):
    """-> (marked text, {id: replacement}, {id: kind})"""
    g = Gen(seed)
    s = g.program()
    return s, g.repl, g.kind


def render(marked):
    return indent(strip(marked))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: gen.py SEED")
    sys.setrecursionlimit(10000)
    sys.stdout.write(render(generate(int(sys.argv[1]))[0]))
