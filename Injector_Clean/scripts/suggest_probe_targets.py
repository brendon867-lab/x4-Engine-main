#!/usr/bin/env python3
import csv
import re
import json
from collections import defaultdict

ROOTS_CSV = r"temp\json\roots.csv"
LABELS_CSV = r"temp\json\struct_labels.csv"

KEYWORDS = [
    "position", "<position", "<quaternion", "connection", "player", "ship", "SteamUser",
    "x=\"", "y=\"", "z=\"", "<offset", "<component", "<connection", "pathing", "Pathing"
]

# Read roots info
roots = {}
with open(ROOTS_CSV, newline='', encoding='utf-8', errors='replace') as f:
    reader = csv.DictReader(f)
    for r in reader:
        root = r['root']
        try:
            count = int(r['count'])
            lifetime = float(r['lifetime_s'])
        except Exception:
            count = 0
            lifetime = 0.0
        roots[root] = {'count': count, 'lifetime': lifetime}

# Read struct labels
labels_by_root = defaultdict(list)
with open(LABELS_CSV, newline='', encoding='utf-8', errors='replace') as f:
    reader = csv.DictReader(f)
    for row in reader:
        root = row['root']
        offset = row['offset']
        kind = row['kind']
        value = row['value']
        labels_by_root[root].append({'offset': offset, 'kind': kind, 'value': value})

# Score roots based on lifetime, count, and presence of keywords
candidates = []
for root, labels in labels_by_root.items():
    rinfo = roots.get(root, {'count':0,'lifetime':0.0})
    score = 0.0
    # base score from count and lifetime
    score += min(rinfo['count'] / 1000.0, 10)
    score += min(rinfo['lifetime'] / 100.0, 10)
    hits = []
    for lab in labels:
        v = lab['value']
        if not v:
            continue
        vs = v.lower()
        for kw in KEYWORDS:
            if kw in vs:
                hits.append((lab['offset'], lab['kind'], lab['value']))
                score += 2.0
                break
        # xml-like quick detection
        if vs.strip().startswith('<') and len(vs) > 10:
            hits.append((lab['offset'], lab['kind'], lab['value']))
            score += 1.0
    if hits:
        candidates.append({'root': root, 'count': rinfo['count'], 'lifetime': rinfo['lifetime'], 'score': score, 'hits': hits[:10]})

# Sort by score desc
candidates.sort(key=lambda x: x['score'], reverse=True)

OUT_JSON = r"temp\probe_candidates.json"
with open(OUT_JSON, 'w', encoding='utf-8') as out:
    json.dump(candidates, out, indent=2, ensure_ascii=False)

# Also print a concise summary for terminal
print(f"Wrote {len(candidates)} probe candidates to {OUT_JSON}\nTop 10:\n")
for c in candidates[:10]:
    print(f"Root: {c['root']}  count={c['count']} lifetime={c['lifetime']:.3f} score={c['score']:.1f}")
    for off, kind, val in c['hits']:
        tv = val if len(val) < 120 else val[:117] + '...'
        print(f"  - {off} ({kind}): {tv}")
    print('')

print('Done.')
