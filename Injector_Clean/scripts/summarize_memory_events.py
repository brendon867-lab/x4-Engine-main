#!/usr/bin/env python3
"""
Summarize memory events NDJSON (gz or plain):
- counts by `type`
- top addresses
- top string values (ascii/utf16) that look like paths or names
- outputs candidates for filters and a dedupe summary

Usage:
  python scripts/summarize_memory_events.py --in temp/memory_events.ndjson.gz --top 20
"""
import argparse, gzip, json
from collections import Counter, defaultdict

parser = argparse.ArgumentParser()
parser.add_argument('--in', dest='infile', required=True)
parser.add_argument('--top', type=int, default=20)
args = parser.parse_args()

infile = args.infile
is_gz = infile.endswith('.gz')
openf = gzip.open if is_gz else open

type_counts = Counter()
addr_counts = Counter()
string_counts = Counter()
raw_lines = 0

with openf(infile, 'rt', encoding='utf-8', errors='replace') as fh:
    for line in fh:
        raw_lines += 1
        line = line.strip()
        if not line: continue
        try:
            obj = json.loads(line)
        except Exception:
            continue
        t = obj.get('type') if isinstance(obj, dict) else None
        if t:
            type_counts[t] += 1
        addr = None
        if isinstance(obj, dict):
            addr = obj.get('address') or obj.get('base_address') or obj.get('points_to')
        if addr:
            addr_counts[addr] += 1
        # string values
        if isinstance(obj, dict):
            for k,v in obj.items():
                if isinstance(v, str) and len(v) > 3:
                    # heuristics: path-like or contains dot/exe or backslash
                    if '\\' in v or '/' in v or '.' in v or ' ' in v:
                        string_counts[v] += 1

print('Lines processed:', raw_lines)
print('\nType counts:')
for k,v in type_counts.most_common(args.top):
    print(f'  {k}: {v}')

print('\nTop addresses:')
for k,v in addr_counts.most_common(args.top):
    print(f'  {k}: {v}')

print('\nTop string-like values (candidates for path/name filters):')
for k,v in string_counts.most_common(args.top):
    print(f'  ({v}) {k}')

# Suggest simple filter snippets based on results
print('\nSuggested quick filters (copy/paste into scan_filter.json include_substrings):')
# top 10 string tokens
tokens = set()
for s,_ in string_counts.most_common(10):
    # take tokens separated by slashes or backslashes or spaces
    for token in s.replace('\\','/').split('/'):
        token = token.strip()
        if len(token) > 2 and '.' in token:
            tokens.add(token)

if tokens:
    print('  ', list(tokens))
else:
    print('  (no obvious path-like tokens found)')

# dedupe suggestion
print('\nDedupe suggestion: group by (type,address) and store counts; keep one sample per group and a count field.')
