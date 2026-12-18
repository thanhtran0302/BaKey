#!/usr/bin/env python3
"""Checks accents.tsv through trisim (Engine/Driver): usage accents.py trisim"""
import subprocess, sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(HERE, 'accents.tsv'), encoding='utf-8') if l.strip() and not l.startswith('#')]
tmp = os.path.join(os.environ.get('TMPDIR', '/tmp'), 'tri_accents.txt')
open(tmp, 'w', encoding='utf-8').write(''.join(t + ' \n' for t, _ in rows))
out = subprocess.run([sys.argv[1], tmp, '--french', '--accents'], capture_output=True, text=True, encoding='utf-8').stdout.split('\n')
bad = [(t, e, g.rstrip(' ')) for (t, e), g in zip(rows, out) if g.rstrip(' ') != e]
for t, e, g in bad: print(f'  FAIL {t!r}: got {g!r}, want {e!r}')
print(f'accents: {len(rows) - len(bad)}/{len(rows)} ok')
sys.exit(1 if bad else 0)
