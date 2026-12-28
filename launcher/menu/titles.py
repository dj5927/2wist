#!/usr/bin/env python3
# Make assets/titles.tsv, the titles of the discs by their number, from the emulator core's game list.
# python titles.py [GameIndex.yaml]      default: \\wsl$\Ubuntu-24.04\root\src\ps2\armsx2-p29cg\bin\resources\GameIndex.yaml
# A line: number TAB English title [TAB Korean title, for Korean discs]; sorted by number, so that the menu can look it up by halves.
# Origin: GameIndex.yaml of PCSX2 (GPL-3.0-or-later); its titles come from redump.org, serialstation.com, psxdatacenter.com and sonyindex.com.
import os, re, sys, unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = sys.argv[1] if len(sys.argv) > 1 else r'\\wsl$\Ubuntu-24.04\root\src\ps2\armsx2-p29cg\bin\resources\GameIndex.yaml'
MAKERS = re.compile(r'play ?station|\bsony\b|\bps ?2\b|\bsega\b|세가|nintendo|microsoft|\bxbox\b|\batari\b|\bsnk\b', re.I)


def clean(t):
    t = unicodedata.normalize('NFKC', t.replace('\uff0d', ' - ')).replace('\u30fb', '\u00b7').replace('\u301c', '~').replace('\uff5e', '~').replace('\t', ' ')
    t = re.sub(r'\\(.)', r'\1', t)
    disc = re.search(r'[\[(](?:disc|disk)\s*(\d)[^\])]*[\])]', t, re.I)
    t = re.sub(r'\s*\[[^\]]*\]', '', t)                    # [Limited Edition], [PlayStation 2 the Best] and the like
    t = re.sub(r'\s*\((?:disc|disk)[^)]*\)', '', t, flags=re.I)
    t = re.sub(r'\s+', ' ', t).strip(' -')
    return t + (' (Disc %s)' % disc.group(1) if disc and t else '')


def hangul(t):
    return re.search(r'[\uac00-\ud7a3]', t)


def plain(t):                                             # letters that Nunito or Pretendard have: no kana, no Chinese characters
    return t and not re.search(r'[\u3040-\u30ff\u3400-\u9fff\uf900-\ufaff]', t)


def main():
    out, number, e = {}, None, {}

    def done():
        if not number or not re.fullmatch(r'[A-Z]{4}-\d{5}', number):
            return
        name, en = clean(e.get('name', '')), clean(e.get('name-en', ''))
        ko = name if hangul(name) else ''
        en = en if plain(en) else name if plain(name) and not ko else ''
        if MAKERS.search(en):                             # titles with the name of a console's maker: shown by file name
            en = ''
        if MAKERS.search(ko):
            ko = ''
        if ko == en:
            ko = ''
        if en or ko:
            out[number] = (en, ko)
    for line in open(SRC, encoding='utf-8'):
        m = re.match(r'([A-Z]{4}-\d{5}):', line)
        if m or re.match(r'\S', line) and not line.startswith('#'):
            done()
            number, e = (m.group(1) if m else None), {}
            continue
        m = re.match(r'  (name|name-en): "((?:[^"\\]|\\.)*)"', line) or re.match(r"  (name|name-en): '((?:[^']|'')*)'", line) or re.match(r'  (name|name-en): ([^"\'#]+?)\s*(?:#.*)?$', line)
        if m and m.group(1) not in e:
            e[m.group(1)] = m.group(2)
    done()
    path = os.path.join(HERE, 'assets', 'titles.tsv')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        for n in sorted(out):
            en, ko = out[n]
            f.write('\t'.join([n, en] + ([ko] if ko else [])) + '\n')
    print(len(out), 'titles,', sum(1 for v in out.values() if v[1]), 'Korean,', os.path.getsize(path), 'bytes')


if __name__ == '__main__':
    main()
