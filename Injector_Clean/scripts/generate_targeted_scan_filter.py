"""
Generate a targeted scan filter from temp/strings_top.csv or top_string_tokens.txt
Usage:
  python scripts/generate_targeted_scan_filter.py --min-count 10 --min-len 4 --out temp/scan_filter_targeted.json

This script selects tokens by frequency and simple heuristics, excludes a small denylist,
and writes a JSON filter suitable for `temp/scan_filter_targeted.json`.
"""
import csv
import json
import argparse
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TEMP = ROOT / 'temp'
CSV = TEMP / 'strings_top.csv'
OUT_DEFAULT = TEMP / 'scan_filter_targeted.json'

DONT = {'not','for','error','enough','space','the','and','is','\"','\'', 'WINDOWS'}

parser = argparse.ArgumentParser()
parser.add_argument('--min-count', type=int, default=10)
parser.add_argument('--min-len', type=int, default=4)
parser.add_argument('--out', type=str, default=str(OUT_DEFAULT))
args = parser.parse_args()

tokens = []
if CSV.exists():
    with CSV.open('r', encoding='utf-8', newline='') as f:
        r = csv.DictReader(f)
        for row in r:
            try:
                cnt = int(row['count'])
                val = row['value']
            except Exception:
                continue
            # strip surrounding quotes if present
            if len(val) >= 2 and val[0]=='"' and val[-1]=='"':
                val = val[1:-1]
            tokens.append((cnt, val))
else:
    # fallback to top_string_tokens.txt
    tfile = TEMP / 'top_string_tokens.txt'
    if tfile.exists():
        with tfile.open('r', encoding='utf-8') as f:
            for line in f:
                tokens.append((0, line.strip()))

# heuristics: keep tokens with letters or backslashes (paths) or dots, avoid short garbage
keep = []
for cnt, val in tokens:
    if cnt < args.min_count:
        continue
    s = val.strip()
    if len(s) < args.min_len:
        continue
    low = s.lower()
    if any(d in low for d in DONT):
        continue
    # require at least one alnum char
    if not re.search(r'[A-Za-z0-9\\/\\._-]', s):
        continue
    # avoid tokens that are mostly punctuation
    if sum(1 for c in s if c.isalnum()) < max(1, len(s)//4):
        continue
    keep.append((cnt, s))

# sort by count desc
keep.sort(key=lambda x: -x[0])
include = [v for c,v in keep]

filter_obj = {
    'description': 'Targeted filter generated from strings_top.csv',
    'include_substrings': include,
    'exclude_substrings': [],
    'types': ['utf16_string','ascii_string'],
    'max_size_bytes': 0
}

outp = Path(args.out)
outp.parent.mkdir(parents=True, exist_ok=True)
with outp.open('w', encoding='utf-8') as f:
    json.dump(filter_obj, f, indent=2, ensure_ascii=False)
print(f'Wrote {outp} with {len(include)} tokens')
