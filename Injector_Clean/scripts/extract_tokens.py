#!/usr/bin/env python3
import sys
import gzip
import json
import re
from collections import Counter

def extract_strings_from_obj(obj, out):
    if isinstance(obj, str):
        out.append(obj)
    elif isinstance(obj, dict):
        for v in obj.values():
            extract_strings_from_obj(v, out)
    elif isinstance(obj, list):
        for v in obj:
            extract_strings_from_obj(v, out)

word_re = re.compile(r"[A-Za-z][A-Za-z'\-]{3,}")
vowel_re = re.compile(r"[aeiouAEIOU]")

def tokens_from_line(line):
    tokens = []
    try:
        obj = json.loads(line)
        strs = []
        extract_strings_from_obj(obj, strs)
        for s in strs:
            for t in word_re.findall(s):
                if vowel_re.search(t) and len(t) >= 4:
                    tokens.append(t.lower())
    except Exception:
        for t in word_re.findall(line):
            if vowel_re.search(t) and len(t) >= 4:
                tokens.append(t.lower())
    return tokens

if __name__ == '__main__':
    if len(sys.argv) < 2:
        print('Usage: extract_tokens.py <file1.gz> [file2.gz ...]')
        sys.exit(1)
    c = Counter()
    total_lines = 0
    for path in sys.argv[1:]:
        try:
            fh = gzip.open(path, 'rt', errors='ignore') if path.endswith('.gz') else open(path, 'r', errors='ignore')
        except Exception as e:
            print(f'Cannot open {path}: {e}', file=sys.stderr)
            continue
        for line in fh:
            total_lines += 1
            for t in tokens_from_line(line):
                c[t] += 1
        fh.close()
    print(f'Processed lines: {total_lines}', file=sys.stderr)
    for tok, cnt in c.most_common(200):
        print(f'{cnt}\t{tok}')
