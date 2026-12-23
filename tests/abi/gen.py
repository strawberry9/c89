#!/usr/bin/env python3
"""Generates the gen_*_[ab].c pairs (and their headers) next to this file.
The output is checked in; the runner does not need this script."""
import os, random
here = os.path.dirname(os.path.abspath(__file__))
R = random.Random(19901215)
SC = ['char', 'unsigned char', 'short', 'unsigned short', 'int', 'unsigned', 'long',
      'unsigned long', 'float', 'double', 'long double', 'char *']
# name: (kind, [(type, member, array length or 0)]); for a union the first member is used
T = {}
def st(n, *m): T[n] = ('struct', m)
def un(n, *m): T[n] = ('union', m)
c, s, i, l, f, d, L, p = 'char', 'short', 'int', 'long', 'float', 'double', 'long double', 'char *'
st('S_c', (c,'a',0)); st('S_c3', (c,'a',3)); st('S_c5', (c,'a',5)); st('S_c8', (c,'a',8)); st('S_c9', (c,'a',9)); st('S_c15', (c,'a',15)); st('S_c16', (c,'a',16)); st('S_c17', (c,'a',17))
st('S_s', (s,'a',0)); st('S_cs', (c,'a',0), (s,'b',0)); st('S_sss', (s,'a',3)); st('S_i', (i,'a',0)); st('S_ii', (i,'a',0), (i,'b',0)); st('S_iii', (i,'a',3)); st('S_ci', (c,'a',0), (i,'b',0))
st('S_l', (l,'a',0)); st('S_ll', (l,'a',0), (l,'b',0)); st('S_lll', (l,'a',3)); st('S_lc', (l,'a',0), (c,'b',0)); st('S_p', (p,'a',0), (i,'b',0))
st('S_f', (f,'a',0)); st('S_ff', (f,'a',0), (f,'b',0)); st('S_f3', (f,'a',3)); st('S_f4', (f,'a',4)); st('S_f5', (f,'a',5)); st('S_d', (d,'a',0)); st('S_dd', (d,'a',0), (d,'b',0)); st('S_ddd', (d,'a',3)); st('S_df', (d,'a',0), (f,'b',0)); st('S_fd', (f,'a',0), (d,'b',0))
st('S_ld', (l,'a',0), (d,'b',0)); st('S_dl', (d,'a',0), (l,'b',0)); st('S_if', (i,'a',0), (f,'b',0)); st('S_fi', (f,'a',0), (i,'b',0)); st('S_ffi', (f,'a',2), (i,'b',0)); st('S_iff', (i,'a',0), (f,'b',2)); st('S_iffi', (i,'a',0), (f,'b',2), (i,'c',0)); st('S_cd', (c,'a',0), (d,'b',0)); st('S_dc', (d,'a',0), (c,'b',5)); st('S_fff_i', (f,'a',3), (i,'b',0))
st('S_L', (L,'a',0)); st('S_LL', (L,'a',0), (L,'b',0)); st('S_iL', (i,'a',0), (L,'b',0)); st('S_big', (i,'a',20), (d,'b',0)); st('S_ldl', (l,'a',0), (d,'b',0), (l,'c',0))
st('N_f', ('struct S_f','a',0), (f,'b',0)); st('N_ci', ('struct S_c3','a',0), ('struct S_ci','b',0)); st('N_deep', ('struct N_f','a',0), ('struct S_ci','b',0)); st('N_arr', ('struct S_ff','a',2)); st('N_cs', ('struct S_cs','a',3)); st('N_ld', ('struct S_l','a',0), ('struct S_d','b',0)); st('N_d1', (d,'a',1), (c,'b',1))
un('U_if', (i,'a',0), (f,'b',0)); un('U_fi', (f,'a',0), (i,'b',0)); un('U_ld', (l,'a',0), (d,'b',0)); un('U_dd', (d,'a',2), (f,'b',0)); un('U_dl', (d,'a',2), (l,'b',0)); un('U_L', (L,'a',0), (i,'b',0)); un('U_c', (c,'a',12), (s,'b',0)); un('U_st', ('struct S_ld','a',0), (c,'b',3)); un('U_ff', (f,'a',3), ('struct S_ff','b',0))
st('N_u', ('union U_fi','a',0), (f,'b',0)); st('N_u2', (c,'a',0), ('union U_ld','b',0))
AGG = ['%s %s' % (T[n][0], n) for n in T]

def leaves(t, path):
    if t in SC: return [(t, path)]
    kind, mem = T[t.split()[1]]
    out = []
    for mt, mn, k in mem:
        for q in (['%s.%s' % (path, mn)] if not k else ['%s.%s[%d]' % (path, mn, j) for j in range(k)]):
            out += leaves(mt, q)
        if kind == 'union': break
    return out
def val(t, n):
    if t == 'char *': return '"p%d" + s %% 3' % n
    if t in ('char', 'short', 'int', 'long'): return 'leaf(s, %d) - 50' % n
    if t in ('float', 'double', 'long double'): return 'leaf(s, %d) * 0.25%s' % (n, {'float': 'f', 'double': '', 'long double': 'L'}[t])
    return 'leaf(s, %d)' % n
def tag(t): return t.replace(' ', '_').replace('*', 'p')
def ident(t): return t.split()[1] if t in AGG else tag(t)
def helper_defs(types):
    # static, so that each half builds and checks its values without any call crossing over
    o = []
    for t in types:
        o.append('static %s mk_%s(int s)\n{\n    %s v;' % (t, ident(t), t))
        ls = leaves(t, 'v')
        for n, (lt, q) in enumerate(ls): o.append('    %s = %s;' % (q, val(lt, n)))
        o.append('    return v;\n}\nstatic int eq_%s(%s const *p, int s)\n{\n    %s v;\n    v = mk_%s(s);' % (ident(t), t, t, ident(t)))
        cond = []
        for n, (lt, q) in enumerate(ls):
            cond.append(('strcmp(%s, %s) == 0' if lt == 'char *' else '%s == %s') % ('(*p)' + q[1:], q))
        o.append('    return %s;\n}' % ('\n        && '.join(cond)))
    return '\n'.join(o) + '\n'
def decl(t, name): return t + name if t.endswith('*') else t + ' ' + name

PRE = '#include <stdio.h>\n#include <string.h>\n#define CHECK(c, what) do { if (!(c)) { printf("bad %s\\n", what); failures++; } } while (0)\nstatic int leaf(int s, int n)\n{\n    return (s * 7 + n * 13) % 100;\n}\n'
def closure(types):
    seen = []
    def go(t):
        if t in SC or t in seen: return
        for mt, _, _ in T[t.split()[1]][1]: go(mt)
        seen.append(t)
    for t in types: go(t)
    return seen
def typedefs(types):
    o = []
    for t in closure(types):
        o.append('%s { %s };' % (t, ' '.join(decl(mt, mn + ('[%d]' % k if k else '')) + ';' for mt, mn, k in T[t.split()[1]][1])))
    return '\n'.join(o) + '\n'
def emit(name, sigs, variadic):
    """sigs: (return type or None, named parameter types, variadic types)"""
    used = sorted({t for r, a, v in sigs for t in [r] + a + v if t})
    H = '/* generated by gen.py */\n' + PRE + typedefs(t for t in used if t in AGG) + 'extern int failures;\n'
    A, B = [], []
    proto = []
    for n, (r, a, v) in enumerate(sigs):
        ps = ['int s'] + [decl(t, 'p%d' % k) for k, t in enumerate(a)]
        h = '%s(%s%s)' % (decl(r or 'void', 'f%d' % n), ', '.join(ps), ', ...' if variadic else '')
        proto.append(h + ';')
        b = [h, '{']
        if variadic:
            b.append('    va_list ap;')
            for t in dict.fromkeys(v): b.append('    ' + decl(t, 'v_%s;' % ident(t)))
        for k, t in enumerate(a): b.append('    CHECK(eq_%s(&p%d, s + %d), "f%d argument %d: %s");' % (ident(t), k, k, n, k + 1, t))
        if variadic:
            b.append('    va_start(ap, %s);' % ('p%d' % (len(a) - 1) if a else 's'))
            for k, t in enumerate(v):
                b.append('    v_%s = va_arg(ap, %s);' % (ident(t), t))
                b.append('    CHECK(eq_%s(&v_%s, s + %d), "f%d variable argument %d: %s");' % (ident(t), ident(t), len(a) + k, n, k + 1, t))
            b.append('    va_end(ap);')
        if r: b.append('    return mk_%s(s + 77);' % ident(r))
        b.append('}')
        B.append('\n'.join(b))
        call = 'f%d(%s)' % (n, ', '.join(['s'] + ['mk_%s(s + %d)' % (ident(t), k) for k, t in enumerate(a + v)]))
        q = ['static void t%d(int s)' % n, '{']
        if r: q += ['    %s;' % decl(r, 'r'), '    r = %s;' % call, '    CHECK(eq_%s(&r, s + 77), "f%d return value: %s");' % (ident(r), n, r)]
        else: q.append('    %s;' % call)
        q.append('}')
        A.append('\n'.join(q))
    defs = helper_defs(used)
    inc = '#include "%s.h"\n' % name + ('#include <stdarg.h>\n' if variadic else '')
    open(os.path.join(here, name + '.h'), 'w').write(H + '\n'.join(proto) + '\n' + defs)
    open(os.path.join(here, name + '_b.c'), 'w').write('/* generated by gen.py: callees */\n' + inc + 'int failures;\n' + '\n'.join(B) + '\n')
    open(os.path.join(here, name + '_a.c'), 'w').write('/* generated by gen.py: callers */\n' + inc + '\n'.join(A)
        + '\nint main(void)\n{\n    int s;\n    for (s = 1; s < 4; s++) {\n' + ''.join('        t%d(s);\n' % n for n in range(len(sigs))) + '    }\n    return failures != 0;\n}\n')

def some(pool, lo, hi): return [R.choice(pool) for _ in range(R.randint(lo, hi))]
# every aggregate: alone, returned, and at every state of register exhaustion
sigs = [(t, [t], []) for t in AGG]
emit('gen_each', sigs, False)
sigs = []
for t in AGG:
    sigs.append((t, ['long'] * R.randint(3, 5) + ['double'] * R.randint(5, 8) + [t, 'int', 'double', t, 'char'], []))
emit('gen_exhaust', sigs, False)
for k in range(1, 4):
    emit('gen_mix%d' % k, [(R.choice(AGG + SC + [None]), some(AGG * 2 + SC * 4, 1, 12), []) for _ in range(40)], False)
emit('gen_scalars', [(R.choice(SC), some(SC, 4, 22), []) for _ in range(40)], False)
VSC = [t for t in SC if t not in ('char', 'unsigned char', 'short', 'unsigned short', 'float')]
emit('gen_va_each', [('int', ['int'] * R.randint(0, 5) + ['double'] * R.randint(0, 8), ['int', t, 'double', t, 'long']) for t in AGG], True)
for k in range(1, 3):
    emit('gen_va_mix%d' % k, [(R.choice(AGG + SC), some(AGG + SC * 3, 0, 5), some(AGG * 2 + VSC * 8, 1, 14)) for _ in range(35)], True)
