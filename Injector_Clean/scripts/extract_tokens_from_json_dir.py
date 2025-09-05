#!/usr/bin/env python3
import os, json, gzip, re
from collections import Counter

dirpath = 'temp/json'
pattern = re.compile(r"\\\\|/|\.exe|assets|extensions|\.lua|\.jcs|\.xmf|\.tga", re.IGNORECASE)
counts = Counter()

for fname in os.listdir(dirpath):
    if not fname.endswith('.ndjson'):
        continue
    path = os.path.join(dirpath, fname)
    # scan only ascii/utf16 or MemoryExtract files or names with 'MemoryData'
    if ('ascii_string' not in fname and 'utf16_string' not in fname and 'MemoryExtract' not in fname and 'MemoryData' not in fname and 'out.scan' not in fname):
        continue
    opener = gzip.open if path.endswith('.gz') else open
    try:
        with opener(path, 'rt', encoding='utf-8', errors='replace') as fh:
            for line in fh:
                try:
                    obj = json.loads(line)
                except Exception:
                    continue
                for v in obj.values():
                    if isinstance(v, str) and len(v) > 6:
                        if pattern.search(v):
                            # split tokens by slashes/backslashes and non-alnum
                            parts = re.split(r'[\\/\\\\\s\,\:\"\'\(\)]+', v)
                            for p in parts:
                                p = p.strip().lower()
                                if len(p) > 2:
                                    counts[p] += 1
    except Exception as e:
        print('skip', path, e)

for t,c in counts.most_common(200):
    print(f'({c}) {t}')
