#!/usr/bin/env python3
"""
Summarize string-like values in a memory events NDJSON (gz or plain).
Heuristics: strings containing backslash, forward slash, '.exe', 'assets', or length >= min_len.
Prints top N strings and top path tokens to use in include_substrings.
"""
import argparse, gzip, json, re
from collections import Counter

p = argparse.ArgumentParser()
p.add_argument('--in', dest='infile', required=True)
p.add_argument('--top', type=int, default=50)
p.add_argument('--min-len', type=int, default=8)
args = p.parse_args()

infile = args.infile
is_gz = infile.endswith('.gz')
openf = gzip.open if is_gz else open

str_counts = Counter()
token_counts = Counter()

path_re = re.compile(r"\\\\|/|\.exe|assets", re.IGNORECASE)

with openf(infile, 'rt', encoding='utf-8', errors='replace') as fh:
    for line in fh:
        line = line.strip()
        if not line: continue
        try:
            obj = json.loads(line)
        except Exception:
            continue
        if not isinstance(obj, dict):
            continue
        for v in obj.values():
            if isinstance(v, str) and len(v) >= args.min_len:
                if path_re.search(v) or ('\\' in v) or ('/' in v) or ('.' in v):
                    str_counts[v] += 1
                    # split into tokens by slashes/backslashes
                    parts = re.split(r'[\\/]', v)
                    for part in parts:
                        part = part.strip()
                        if len(part) > 3:
                            token_counts[part.lower()] += 1

print('Top string values:')
for s,c in str_counts.most_common(args.top):
    print(f'({c}) {s}')

print('\nTop path tokens:')
for t,c in token_counts.most_common(args.top//2):
    print(f'({c}) {t}')
