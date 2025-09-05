#!/usr/bin/env python3
import gzip, json, re, collections
from pathlib import Path

infile = Path('temp/memory_events.ndjson.gz')
outfile = Path('temp/asset_strings_top.csv')

pattern = re.compile(r'extensions|assets|ego_dlc|\.lua|\.xmf|\.jcs|\.tga', re.IGNORECASE)
counts = collections.Counter()

with gzip.open(infile, 'rt', encoding='utf-8', errors='replace') as fh:
    for line in fh:
        try:
            obj = json.loads(line)
        except Exception:
            continue
        if not isinstance(obj, dict):
            continue
        for v in obj.values():
            if isinstance(v, str) and pattern.search(v) and len(v) > 10:
                counts[v] += 1

with open(outfile, 'w', encoding='utf-8') as out:
    out.write('count,string\n')
    for s,c in counts.most_common(500):
        out.write(f'{c},"{s.replace("\"","\"\"")}"\n')

print('Wrote', outfile)
