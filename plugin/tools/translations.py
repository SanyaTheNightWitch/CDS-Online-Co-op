# tools/translations.txt -> src/generated/translations.h (run it after changing a text). It refuses a row that can't work.
import re, sys, os, unicodedata
here = os.path.dirname(os.path.abspath(__file__))
LANGS = ('French', 'German', 'Spanish', 'Italian', 'Polish')
rows, fills, bad, seen = [], [], [], {}
for n, line in enumerate(open(os.path.join(here, 'translations.txt'), encoding='utf-8'), 1):
    line = line.rstrip('\r\n')
    if not line or line.startswith('#'): continue
    c = line.split('|')
    if line.startswith('pl:'):   # a text of the game itself that its Polish left in English
        if len(c) != 2: bad.append(f'{n}: two texts expected')
        fills.append((c[0][3:], c[1])); continue
    if len(c) != 6 or any(not x.strip() or x != x.strip() for x in c): bad.append(f'{n}: six texts expected: {line[:60]}'); continue
    if c[0] in seen: bad.append(f'{n}: "{c[0]}" is there twice (line {seen[c[0]]})')
    seen[c[0]] = n
    places = re.findall(r'%[dsw]', c[0])
    for i in range(1, 6):
        if c[i] == '=': c[i] = c[0]
        k = iter(range(1, 10))
        c[i] = re.sub(r'%[dsw]', lambda m: '%' + str(next(k)), c[i])
        if sorted(re.findall(r'%\d', c[i])) != ['%' + str(j + 1) for j in range(len(places))]: bad.append(f'{n}: places of {LANGS[i-1]}: {c[i]}')
        if '  ' in c[i] and '  ' not in c[0]: bad.append(f'{n}: two spaces in {LANGS[i-1]}')
    rows.append(c)
def plain(s):   # the game's font has no Polish letters: without their marks, as language.cpp does with the game's own texts
    s = s.replace('ł', 'l').replace('Ł', 'L')
    return ''.join(ch if ord(ch) < 256 else unicodedata.normalize('NFD', ch)[0] for ch in s)
english = {c[0]: c for c in rows}
for c in rows:   # a translated text can pass Tr() again: then it must not be another row's English
    for i in range(1, 6):
        for t in {c[i], plain(c[i])}:
            if t in english and english[t][i] != c[i]: bad.append(f'"{c[0]}" in {LANGS[i-1]} is "{t}", which again becomes "{english[t][i]}"')
if bad: sys.exit('\n'.join(bad))
def lit(s, enc):
    out = ''
    for b in s.encode(enc):
        out += '\\' + chr(b) if b in (34, 92) else chr(b) if 32 <= b < 127 else '\\%03o' % b
    return '"' + out.replace('??', '?\\?') + '"'
with open(os.path.join(here, '..', 'src', 'generated', 'translations.h'), 'w', encoding='ascii', newline='\r\n') as f:
    f.write('// Made by tools/translations.py from tools/translations.txt - change that one.\n// English, French, German, Spanish, Italian, Polish as the game shows it (Windows-1252), Polish with its own letters (UTF-8).\n'
            '#pragma once\nnamespace gen {\ninline constexpr int kLanguages = 5;\ninline constexpr const char* kTexts[][7] = {\n')
    for c in rows: f.write('    {' + ', '.join([lit(c[0], 'cp1252')] + [lit(plain(x) if i == 4 else x, 'cp1252') for i, x in enumerate(c[1:])] + [lit(c[5], 'utf-8')]) + '},\n')
    f.write('};\n// texts of the game that its own Polish data left in English: as the game shows it, and with the Polish letters (UTF-8)\ninline constexpr const char* kPolishGame[][3] = {\n')
    for e, p in fills: f.write('    {' + lit(e, 'cp1252') + ', ' + lit(plain(p), 'cp1252') + ', ' + lit(p, 'utf-8') + '},\n')
    f.write('};\n}  // namespace gen\n')
print(len(rows), 'texts,', len(fills), 'of the game in Polish')
if len(sys.argv) > 1:   # official.json: which letters the game's own texts use, per language
    import json
    game = {e for k, t in json.load(open(sys.argv[1], encoding='utf-8')).items() for e in t['English'].values()}
    for e, p in fills:
        if e not in game: print('not a text of the game:', e)
    T = json.load(open(sys.argv[1], encoding='utf-8'))
    for i, l in enumerate(LANGS[:4], 1):
        have = set(ch for k, t in T.items() if k != 'C' for v in t[l].values() for ch in v) | set(chr(x) for x in range(32, 127))
        for c in rows[:next(j for j, r in enumerate(rows) if r[0] == 'Enhancements')]:
            if miss := set(c[i]) - have: print(l, miss, c[i])
