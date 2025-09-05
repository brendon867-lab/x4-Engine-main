#!/usr/bin/env python3
"""
Extract string-like values from a memory events NDJSON.gz and produce:
 - temp/strings_only.ndjson.gz (each line is a compact JSON with value/type/source)
 - temp/strings_top.csv (value,count)
 - temp/top_string_tokens.txt (token per line for scan filters)
 - temp/scan_filter_auto_assets.json (a quick include_substrings filter snippet)

Usage:
  python scripts/extract_strings_from_events.py --in ../temp/memory_events.ndjson.gz --outdir ../temp --top 200
"""
import argparse, gzip, json, re, collections, os
from collections import Counter

p = argparse.ArgumentParser()
p.add_argument('--in', dest='infile', required=False, default='temp/memory_events.ndjson.gz')
p.add_argument('--outdir', dest='outdir', required=False, default='temp')
p.add_argument('--top', dest='top', type=int, default=200)
args = p.parse_args()

infile = args.infile
outdir = args.outdir
os.makedirs(outdir, exist_ok=True)
strings_out = os.path.join(outdir, 'strings_only.ndjson.gz')
csv_out = os.path.join(outdir, 'strings_top.csv')
tokens_out = os.path.join(outdir, 'top_string_tokens.txt')
filter_out = os.path.join(outdir, 'scan_filter_auto_assets.json')

is_gz = infile.endswith('.gz')
openf = gzip.open if is_gz else open

string_counter = Counter()
string_samples = {}

# heuristic: consider any string field length>3
# collect tokens by splitting on /\\. _- and spaces

def tokenize(s):
    toks = re.split(r'[\\/\s\._\-]+', s)
    out = []
    for t in toks:
        t = t.strip()
        if len(t) >= 3:
            # drop mostly-numeric tokens unless they contain letters
            if any(c.isalpha() for c in t):
                out.append(t)
    return out

with openf(infile, 'rt', encoding='utf-8', errors='replace') as fh_in, gzip.open(strings_out, 'wt', encoding='utf-8') as fh_out:
    for line in fh_in:
        line = line.strip()
        if not line:
            continue
        try:
            obj = json.loads(line)
        except Exception:
            continue
        # if object with explicit string event types
        t = obj.get('type') if isinstance(obj, dict) else None
        # gather strings from known string events
        if isinstance(obj, dict):
            # ascii_string or utf16_string may have 'value'
            if t in ('ascii_string', 'utf16_string') and isinstance(obj.get('value'), str):
                v = obj.get('value').strip()
                if len(v) > 2:
                    string_counter[v] += 1
                    if v not in string_samples:
                        string_samples[v] = obj
                    out = {'value': v, 'event_type': t}
                    if 'address' in obj:
                        out['address'] = obj['address']
                    fh_out.write(json.dumps(out, separators=(',',':'), ensure_ascii=False) + '\n')
                    continue
            # otherwise search all string fields inside the object
            for k, val in obj.items():
                if isinstance(val, str) and len(val) > 3:
                    v = val.strip()
                    # heuristics: path-like or contains '.' or '\\' or '/'
                    if ('\\' in v) or ('/' in v) or ('.' in v) or (" " in v):
                        string_counter[v] += 1
                        if v not in string_samples:
                            string_samples[v] = obj
                        out = {'value': v, 'event_type': t or 'embedded', 'field': k}
                        if 'address' in obj:
                            out['address'] = obj['address']
                        fh_out.write(json.dumps(out, separators=(',',':'), ensure_ascii=False) + '\n')
        # continue scanning

# write top strings csv
with open(csv_out, 'w', encoding='utf-8') as fh:
    fh.write('count,value\n')
    for v, c in string_counter.most_common(args.top):
        fh.write(f'{c},"{v.replace("\"","\"\"")}"\n')

# derive tokens
token_counter = Counter()
for v, c in string_counter.items():
    toks = tokenize(v)
    for tkn in toks:
        token_counter[tkn] += c

with open(tokens_out, 'w', encoding='utf-8') as fh:
    for tok, cnt in token_counter.most_common(200):
        fh.write(f'{tok}\n')

# produce a filter snippet JSON with include_substrings from top tokens
filter_snippet = {
    'description': 'Auto-generated asset token include list',
    'include_substrings': [t for t, _ in token_counter.most_common(100)],
    'exclude_substrings': [],
    'types': ['utf16_string','ascii_string']
}
with open(filter_out, 'w', encoding='utf-8') as fh:
    json.dump(filter_snippet, fh, indent=2, ensure_ascii=False)

print('Wrote:', strings_out)
print('Wrote:', csv_out)
print('Wrote:', tokens_out)
print('Wrote:', filter_out)
print('Top tokens:')
for t,c in token_counter.most_common(30):
    print(f'  {t}: {c}')
