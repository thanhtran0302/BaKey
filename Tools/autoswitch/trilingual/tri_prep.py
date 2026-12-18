#!/usr/bin/env python3
"""Turns mixed French/Vietnamese/English text into what a US-International typist presses (for trisim.cpp).

usage: tri_prep.py corpus.txt typed.txt expected.txt langs.txt [--plain]
  --plain: French typed without accents, as Thanh does ("tres" for "très"; BaKey puts them back, vFrenchAccents).
  typed.txt: one line per corpus line; ASCII = keys, any other character = a letter composed from a dead key
  (Driver::pressAccented). Vietnamese words are typed in Telex (sim/prep.py's telex()).
  langs.txt: the language of each word (vi, fr, raw) for scoring.
French words: their accented form is in the French list and not in the Vietnamese one (là, à: by their neighbours).
"""
import os, re, sys, unicodedata
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'sim'))
sys.argv, args = sys.argv[:1], sys.argv[1:]
import importlib.util
spec = importlib.util.spec_from_file_location('prep', os.path.join(HERE, '..', 'sim', 'prep.py'))
src = open(spec.origin, encoding='utf-8').read().split('VN_CHARS =')[0]   # telex() only, not the main loop
ns = {}; exec(src, ns); telex = ns['telex']
dsrc = open(os.path.join(HERE, '..', 'build_dict.py'), encoding='utf-8').read().split('def load(')[0]
ns_dict = {'__file__': os.path.join(HERE, '..', 'build_dict.py')}; exec(dsrc, ns_dict)
fr = {l.split()[0] for l in open(os.path.join(HERE, '..', 'fr_50k.txt'), encoding='utf-8')}
vi = {l.split()[0] for l in open(os.path.join(HERE, '..', 'vi_50k.txt'), encoding='utf-8')}
FR_ONLY_CHARS = set('çœæëïüûîÿ')
vn_key, SYL = ns_dict['vn_key'], ns_dict['SYL']
def lang(tok):
    low = tok.lower()
    if low.isascii(): return 'raw'
    if set(low) & FR_ONLY_CHARS: return 'fr'
    k = vn_key(low)
    if not k or not SYL.match(k): return 'fr'     # not one Vietnamese syllable (café, déjà, problème)
    if low in fr and low not in vi: return 'fr'
    if low in vi and low not in fr: return 'vi'
    return None   # both: decided by neighbours
plain = '--plain' in args; args = [a for a in args if a != '--plain']
def fold(w):
    w = w.replace('œ', 'oe').replace('Œ', 'Oe').replace('æ', 'ae')
    return ''.join(c for c in unicodedata.normalize('NFD', w) if unicodedata.category(c) != 'Mn')
corpus, typed, expected, langs = args
out_t, out_e, out_l = open(typed, 'w'), open(expected, 'w'), open(langs, 'w')
for line in open(corpus, encoding='utf-8'):
    line = unicodedata.normalize('NFC', line.strip())
    if not line: continue
    toks = re.findall(r"[^\W\d_]+|[^\w]|\d", line)
    words = [i for i, t in enumerate(toks) if t[0].isalpha()]
    L = {i: lang(toks[i]) for i in words}
    for n, i in enumerate(words):
        if L[i] is None:
            def side(j):   # a plain neighbour counts as French when only French has it
                t = toks[words[j]].lower(); x = L[words[j]]
                return 'fr' if x == 'raw' and t in fr and t not in vi else x
            near = [side(j) for j in (n - 1, n + 1) if 0 <= j < len(words) and side(j) in ('fr', 'vi')]
            L[i] = 'fr' if 'fr' in near and 'vi' not in near else 'vi'
    keys = []
    for i, t in enumerate(toks):
        if i in L and L[i] == 'vi': keys.append(telex(t))
        elif i in L and L[i] == 'fr': keys.append(fold(t) if plain else t)   # accented letters: dead keys (œ: AltGr+K on US-International)
        else: keys.append(t)
    out_t.write(''.join(keys) + '\n'); out_e.write(line + '\n'); out_l.write(' '.join(L[i] for i in words) + '\n')
