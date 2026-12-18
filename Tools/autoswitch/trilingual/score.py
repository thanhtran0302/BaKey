#!/usr/bin/env python3
"""Compares trisim's screen with the expected text, word by word, per language. usage: score.py expected langs screen"""
import re, sys, collections
exp = open(sys.argv[1], encoding='utf-8').read().splitlines()
langs = open(sys.argv[2]).read().splitlines()
got = open(sys.argv[3], encoding='utf-8').read().splitlines()
tot, bad, ex = collections.Counter(), collections.Counter(), []
W = lambda s: re.findall(r"[^\W\d_]+", s)
for e, l, g in zip(exp, langs, got):
    ew, gw, ls = W(e), W(g), l.split()
    if len(ew) != len(gw):
        for x in ls: tot[x] += 1; bad[x] += 1
        ex.append(('LINE', e, g)); continue
    for a, b, x in zip(ew, gw, ls):
        tot[x] += 1
        if a != b: bad[x] += 1; ex.append((x, a, b))
for x in ('vi', 'fr', 'raw'):
    print(f'  {x:3}: {bad[x]:3} faux / {tot[x]:4} mots ({100*bad[x]/max(1,tot[x]):.1f}%)')
print('  total: %d faux / %d (%.1f%%)' % (sum(bad.values()), sum(tot.values()), 100*sum(bad.values())/sum(tot.values())))
if '-v' in sys.argv:
    for e in ex: print('   ', e)
