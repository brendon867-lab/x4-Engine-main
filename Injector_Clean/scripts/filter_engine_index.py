#!/usr/bin/env python3
"""
Streaming NDJSON filter + dedupe + gzip output

Usage example:
  python scripts/filter_engine_index.py \
    --input "temp/engine_index_fast/engine_index_fast.ndjson" \
    --output "temp/engine_index_fast/engine_index_filtered.ndjson.gz" \
    --fields id,name,type,position,source_file,source_ts \
    --dedupe id

The script reads input line-by-line (supports .ndjson and .ndjson.gz), keeps only selected top-level keys
for each JSON object, optional deduplication by a field, and writes compressed NDJSON output.
"""
import argparse
import gzip
import io
import json
import os
import sys
from typing import Iterable, Set


def open_input(path: str) -> Iterable[str]:
    if path.endswith('.gz') or path.endswith('.gzip'):
        with gzip.open(path, 'rt', encoding='utf-8', errors='replace') as fh:
            for line in fh:
                yield line
    else:
        with open(path, 'r', encoding='utf-8', errors='replace') as fh:
            for line in fh:
                yield line


def open_output(path: str):
    # Always write gzip compressed output
    return gzip.open(path, 'wt', encoding='utf-8')


def filter_line(line: str, keep: Set[str]):
    try:
        o = json.loads(line)
    except Exception:
        return None
    if not isinstance(o, dict):
        return None
    if keep:
        out = {k: o.get(k) for k in keep if k in o}
    else:
        out = o
    return out


def stream_filter(inpath: str, outpath: str, fields, dedupe_key: str = None, max_items: int = None):
    keep = set(fields) if fields else set()
    seen = set() if dedupe_key else None
    total_in = 0
    total_out = 0

    with open_output(outpath) as out_fh:
        for line in open_input(inpath):
            total_in += 1
            if max_items and total_in > max_items:
                break
            obj = filter_line(line, keep)
            if obj is None:
                continue
            if dedupe_key and dedupe_key in obj:
                keyv = obj.get(dedupe_key)
                if keyv is None:
                    pass
                else:
                    if keyv in seen:
                        continue
                    seen.add(keyv)
            # write as single-line compact JSON
            out_fh.write(json.dumps(obj, separators=(',', ':'), ensure_ascii=False) + "\n")
            total_out += 1
            if total_out % 100000 == 0:
                # flush periodically
                out_fh.flush()

    return {
        'input_lines': total_in,
        'output_lines': total_out,
        'output_path': outpath,
        'dedupe_key': dedupe_key,
    }


def main(argv):
    p = argparse.ArgumentParser(description='Filter large NDJSON into a compact gzipped NDJSON.')
    p.add_argument('--input', '-i', required=True, help='Input NDJSON (.ndjson or .ndjson.gz)')
    p.add_argument('--output', '-o', required=True, help='Output gzipped NDJSON (.ndjson.gz)')
    p.add_argument('--fields', '-f', default='', help='Comma-separated list of top-level fields to keep (empty = keep all)')
    p.add_argument('--dedupe', '-d', default=None, help='Top-level field name to use for deduplication (optional)')
    p.add_argument('--max', type=int, default=0, help='Max input lines to process (0 = all)')
    args = p.parse_args(argv)

    inf = args.input
    outf = args.output
    if not os.path.exists(inf):
        print('Input not found:', inf, file=sys.stderr)
        return 2

    fields = [x.strip() for x in args.fields.split(',') if x.strip()]
    max_items = args.max if args.max > 0 else None

    print('Filtering', inf)
    print('Output ->', outf)
    print('Keep fields:', fields if fields else '(all)')
    if args.dedupe:
        print('Deduplicate by:', args.dedupe)
    if max_items:
        print('Max items:', max_items)

    res = stream_filter(inf, outf, fields, args.dedupe, max_items)

    # write manifest
    manifest_path = outf + '.manifest.json'
    with open(manifest_path, 'w', encoding='utf-8') as mfh:
        json.dump(res, mfh, indent=2)

    print('Done. Processed', res['input_lines'], 'lines ->', res['output_lines'], 'lines')
    print('Manifest:', manifest_path)
    return 0


if __name__ == '__main__':
    raise SystemExit(main(sys.argv[1:]))
