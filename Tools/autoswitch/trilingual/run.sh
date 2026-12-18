#!/bin/sh
# BaKey: mixed French/Vietnamese/English typing through Engine/Driver, French off vs on.
set -e
cd "$(dirname "$0")"
E=../../../Engine
clang++ -std=c++17 -O2 -w -I$E -I$E/platforms -o trisim trisim.cpp $E/Driver.cpp $E/Engine.cpp $E/Vietnamese.cpp $E/SmartSwitchKey.cpp
T=${TMPDIR:-/tmp}
python3 tri_prep.py mixed_fr_vi_en.txt $T/tri_typed.txt $T/tri_exp.txt $T/tri_langs.txt
sed -i.bak 's/$/ /' $T/tri_typed.txt   # each message ends with a space: its last word gets a word break
echo "Vikey (French off):"; ./trisim $T/tri_typed.txt > $T/tri_off.txt; python3 score.py $T/tri_exp.txt $T/tri_langs.txt $T/tri_off.txt
echo "BaKey (French on):";  ./trisim $T/tri_typed.txt --french > $T/tri_on.txt; python3 score.py $T/tri_exp.txt $T/tri_langs.txt $T/tri_on.txt -v

# BaKey: French typed without accents (as Thanh types), accents put back at each word's end (vFrenchAccents)
python3 tri_prep.py mixed_fr_vi_en.txt $T/tri_plain.txt $T/tri_exp.txt $T/tri_langs.txt --plain
sed -i.bak 's/$/ /' $T/tri_plain.txt
echo "French without accents, accents off:"; ./trisim $T/tri_plain.txt --french > $T/tri_plain_off.txt; python3 score.py $T/tri_exp.txt $T/tri_langs.txt $T/tri_plain_off.txt
echo "French without accents, accents on:";  ./trisim $T/tri_plain.txt --french --accents > $T/tri_plain_on.txt; python3 score.py $T/tri_exp.txt $T/tri_langs.txt $T/tri_plain_on.txt -v
python3 accents.py ./trisim
