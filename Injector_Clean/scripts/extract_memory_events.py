#!/usr/bin/env python3
"""
Extract MemoryData / MemoryEvent JSON objects from log files that prefix lines with tags like
"[MemoryData] { ... }" or contain JSON with a "type" of MemoryData, and write compact NDJSON output
(compressed) and a counts manifest.

Usage:
    python scripts/extract_memory_events.py --log C:/Temp/X4_IPC_Logs/x4_injector.log --out temp/memory_events.ndjson.gz --manifest temp/memory_events.manifest.json
"""
import argparse
import gzip
import json
import os
import sys
from collections import defaultdict


def find_json_start(s: str):
    i = s.find('{')
    return i


def extract_tag_prefix(s: str):
    start = s.find('[')
    end = s.find(']')
    if 0 <= start < end and end < 80:
        return s[start+1:end]
    return None


def open_output(path):
    return gzip.open(path, 'wt', encoding='utf-8')


def process_file(logpath, outfh, sample_limit=5, tags=None):
    counts = defaultdict(int)
    samples = defaultdict(list)
    total = 0
    written = 0
    tags = [t.lower() for t in tags] if tags else None
    with open(logpath, 'r', encoding='utf-8', errors='replace') as fh:
        for line in fh:
            total += 1
            tag = extract_tag_prefix(line)
            idx = find_json_start(line)
            # if no JSON but tags request matching tag, write raw wrapper
            if idx == -1:
                if tags and tag and any(t in tag.lower() for t in tags):
                    wrapper = {'raw_line': line.strip(), 'tag': tag}
                    outfh.write(json.dumps(wrapper, separators=(',', ':'), ensure_ascii=False) + '\n')
                    written += 1
                    counts['raw_line'] += 1
                    if len(samples['raw_line']) < sample_limit:
                        samples['raw_line'].append(wrapper)
                continue
            jtxt = line[idx:]
            try:
                obj = json.loads(jtxt)
            except Exception:
                # if parse fails but tag requested, record raw
                if tags and tag and any(t in tag.lower() for t in tags):
                    wrapper = {'raw_line': line.strip(), 'tag': tag}
                    outfh.write(json.dumps(wrapper, separators=(',', ':'), ensure_ascii=False) + '\n')
                    written += 1
                    counts['raw_line'] += 1
                    if len(samples['raw_line']) < sample_limit:
                        samples['raw_line'].append(wrapper)
                continue
            # determine if memory event (base behaviour)
            is_memory = False
            if isinstance(obj, dict):
                t = obj.get('type') or obj.get('category') or obj.get('event')
                if t and str(t).lower().find('memory') != -1:
                    is_memory = True
            if not is_memory and tag and tag.lower().find('memory') != -1:
                is_memory = True
            # if tags provided, also accept lines where tag or content matches any tag
            if tags:
                if tag and any(t in tag.lower() for t in tags):
                    is_memory = True
                else:
                    # search string fields for tag keywords
                    if isinstance(obj, dict):
                        combined = ' '.join([str(v).lower() for v in obj.values() if isinstance(v, str)])
                        if any(t in combined for t in tags):
                            is_memory = True
            if not is_memory:
                continue
            # write compact JSON line
            outfh.write(json.dumps(obj, separators=(',', ':'), ensure_ascii=False) + '\n')
            written += 1
            # count internal type (e.g., utf16_string, float_value)
            typ = None
            if isinstance(obj, dict):
                typ = obj.get('type')
            counts[typ or 'unknown'] += 1
            if len(samples[typ or 'unknown']) < sample_limit:
                samples[typ or 'unknown'].append(obj)
    return {
        'log_path': logpath,
        'total_lines': total,
        'written': written,
        'counts': dict(counts),
        'samples': {k: samples[k] for k in samples}
    }


def process_directory(dirpath, outpath, manifestpath, sample_limit=5):
    all_counts = defaultdict(int)
    all_samples = defaultdict(list)
    total_lines = 0
    total_written = 0
    files_processed = []
    with open_output(outpath) as outfh:
        for name in sorted(os.listdir(dirpath)):
            full = os.path.join(dirpath, name)
            if not os.path.isfile(full):
                continue
            if not name.lower().endswith('.log'):
                continue
            res = process_file(full, outfh, sample_limit)
            files_processed.append(res['log_path'])
            total_lines += res['total_lines']
            total_written += res['written']
            for k, v in res['counts'].items():
                all_counts[k] += v
            for k, sample_list in res['samples'].items():
                cur = all_samples[k]
                need = max(0, sample_limit - len(cur))
                if need > 0:
                    cur.extend(sample_list[:need])
    manifest = {
        'dir_path': dirpath,
        'files': files_processed,
        'total_lines': total_lines,
        'written': total_written,
        'counts': dict(all_counts),
        'samples': {k: all_samples[k] for k in all_samples}
    }
    with open(manifestpath, 'w', encoding='utf-8') as mh:
        json.dump(manifest, mh, indent=2, ensure_ascii=False)
    return manifest


def main():
    p = argparse.ArgumentParser(description='Extract memory events from log into NDJSON.gz')
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument('--log', '-l', help='Path to log file to scan')
    group.add_argument('--dir', '-d', help='Directory containing .log files to scan')
    p.add_argument('--out', '-o', required=True, help='Output gzipped NDJSON')
    p.add_argument('--manifest', '-m', required=True, help='Manifest JSON path')
    p.add_argument('--sample', type=int, default=5, help='Sample per type')
    p.add_argument('--tags', '-t', help='Comma-separated tags to filter (e.g., MemoryEvent,MemoryExtract)')
    p.add_argument('--types', help='Comma-separated event types to keep (e.g., utf16_string,float_value)')
    p.add_argument('--dedupe', action='store_true', help='Emit a deduplicated JSON summary grouped by (type,address/value)')
    args = p.parse_args()

    if args.log:
        if not os.path.exists(args.log):
            print('Log not found:', args.log, file=sys.stderr)
            return 2
    else:
        if not os.path.isdir(args.dir):
            print('Directory not found:', args.dir, file=sys.stderr)
            return 2

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    os.makedirs(os.path.dirname(args.manifest), exist_ok=True)

    if args.log:
        # single file
        tags = None
        if getattr(args, 'tags', None):
            tags = [s.strip() for s in args.tags.split(',') if s.strip()]
        types = None
        if getattr(args, 'types', None):
            types = [s.strip() for s in args.types.split(',') if s.strip()]
        with open_output(args.out) as outfh:
            manifest = process_file(args.log, outfh, args.sample, tags=tags)
        # we wrote into the gz via file handle; but process_file above expects an open fh and returns per-file manifest
        # convert to overall manifest format
        overall = {
            'log_path': args.log,
            'total_lines': manifest['total_lines'],
            'written': manifest['written'],
            'counts': manifest['counts'],
            'samples': manifest['samples']
        }
        with open(args.manifest, 'w', encoding='utf-8') as mh:
            json.dump(overall, mh, indent=2, ensure_ascii=False)
        print('Done. Wrote', overall['written'], 'memory events ->', args.out)
        print('Manifest ->', args.manifest)
        return 0
    else:
        tags = None
        if getattr(args, 'tags', None):
            tags = [s.strip() for s in args.tags.split(',') if s.strip()]
        overall = process_directory(args.dir, args.out, args.manifest, args.sample)
        # if dedupe requested, create dedupe summary
        if args.dedupe:
            dedupe = {}
            # read output file and group
            with gzip.open(args.out, 'rt', encoding='utf-8', errors='replace') as fh:
                for line in fh:
                    try:
                        obj = json.loads(line)
                    except Exception:
                        continue
                    if not isinstance(obj, dict):
                        continue
                    t = obj.get('type') or 'raw'
                    key = None
                    if 'address' in obj:
                        key = obj.get('address')
                    elif 'value' in obj and isinstance(obj.get('value'), str):
                        key = obj.get('value')
                    else:
                        key = json.dumps(obj, sort_keys=True)
                    grp = dedupe.setdefault(t, {})
                    ent = grp.setdefault(key, {'count': 0, 'sample': None})
                    ent['count'] += 1
                    if ent['sample'] is None:
                        ent['sample'] = obj
            dedupe_path = args.out + '.dedupe.json'
            with open(dedupe_path, 'w', encoding='utf-8') as dh:
                json.dump(dedupe, dh, indent=2, ensure_ascii=False)
            print('Wrote dedupe summary ->', dedupe_path)
        print('Done. Wrote', overall['written'], 'memory events ->', args.out)
        print('Manifest ->', args.manifest)
        return 0

if __name__ == '__main__':
    raise SystemExit(main())
