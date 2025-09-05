#!/usr/bin/env python3
"""
Tail `temp/outgoing_ipc.log`, parse embedded JSON, count event types, sample examples,
and write periodic summaries to a JSON file.

Usage examples:
  python scripts/ipc_event_counter.py --log temp/outgoing_ipc.log --duration 10
  python scripts/ipc_event_counter.py --log temp/outgoing_ipc.log --out temp/event_counts.json --interval 5
  python scripts/ipc_event_counter.py --log temp/outgoing_ipc.log --parse --out temp/event_counts.json

Features:
 - tolerant parsing: finds first JSON object in a line
 - counts top-level `type` values and bracket tags (e.g., [MemoryData]) seen before JSON
 - keeps small samples per type for quick inspection
 - prints periodic summaries to stdout and optionally writes to `--out`
 - `--parse` will scan the entire existing file once and exit
"""

import argparse
import json
import os
import sys
import time
from collections import defaultdict, deque


def find_json_start(s: str):
    # return index of first '{' that likely starts JSON, or -1
    i = s.find('{')
    return i


def extract_tag_prefix(s: str):
    # If line contains a bracketed tag like [MemoryData], return that tag
    start = s.find('[')
    end = s.find(']')
    if 0 <= start < end and end < 80:
        return s[start+1:end]
    return None


def read_whole_file(path):
    with open(path, 'r', encoding='utf-8', errors='replace') as fh:
        for line in fh:
            yield line


def tail_file(path, duration=None, poll_sleep=0.1):
    # Generator yielding new lines appended to file
    with open(path, 'r', encoding='utf-8', errors='replace') as fh:
        # seek to end
        fh.seek(0, os.SEEK_END)
        start = time.time()
        while True:
            line = fh.readline()
            if not line:
                if duration and (time.time() - start) >= duration:
                    return
                time.sleep(poll_sleep)
                continue
            yield line


def process_lines(lines, counts, tag_counts, samples, sample_limit):
    for raw in lines:
        line = raw.rstrip('\n')
        idx = find_json_start(line)
        tag = extract_tag_prefix(line)
        if tag:
            tag_counts[tag] += 1
        if idx == -1:
            continue
        jtxt = line[idx:]
        try:
            obj = json.loads(jtxt)
        except Exception:
            continue
        t = None
        if isinstance(obj, dict):
            t = obj.get('type') or obj.get('category') or obj.get('event')
        if not t:
            t = tag or 'unknown'
        counts[t] += 1
        if len(samples[t]) < sample_limit:
            samples[t].append(obj)


def main():
    p = argparse.ArgumentParser(description='Tail IPC log and count event types')
    p.add_argument('--log', '-l', required=True, help='Path to outgoing_ipc.log (or other log file)')
    p.add_argument('--interval', '-i', type=int, default=5, help='Seconds between summary prints')
    p.add_argument('--duration', '-d', type=int, default=0, help='Total seconds to run (0 = run forever)')
    p.add_argument('--parse', action='store_true', help='Parse the entire existing file once (no tail)')
    p.add_argument('--out', '-o', default=None, help='Optional JSON summary output file')
    p.add_argument('--sample', type=int, default=5, help='Sample size per event type')
    args = p.parse_args()

    log_path = args.log
    if not os.path.exists(log_path):
        print('Log not found:', log_path, file=sys.stderr)
        sys.exit(2)

    counts = defaultdict(int)
    tag_counts = defaultdict(int)
    samples = defaultdict(lambda: deque(maxlen=args.sample))
    last_print = time.time()

    if args.parse:
        print('Parsing whole file:', log_path)
        process_lines(read_whole_file(log_path), counts, tag_counts, samples, args.sample)
    else:
        print('Tailing', log_path)
        end_time = None
        if args.duration and args.duration > 0:
            end_time = time.time() + args.duration
        try:
            for line in tail_file(log_path, duration=args.duration if args.duration>0 else None):
                process_lines([line], counts, tag_counts, samples, args.sample)
                now = time.time()
                if now - last_print >= args.interval:
                    last_print = now
                    total = sum(counts.values())
                    print('--- Summary @', time.strftime('%Y-%m-%d %H:%M:%S'))
                    print(f'total events: {total}')
                    top = sorted(counts.items(), key=lambda x: x[1], reverse=True)[:10]
                    for k, v in top:
                        print(f'  {k}: {v}')
                    if tag_counts:
                        print('  tag counts:')
                        for k, v in tag_counts.items():
                            print(f'    [{k}]: {v}')
                    if args.out:
                        outobj = {
                            'ts': int(time.time()),
                            'total': total,
                            'counts': dict(counts),
                            'tags': dict(tag_counts),
                            'samples': {k: list(v) for k, v in samples.items()}
                        }
                        try:
                            with open(args.out, 'w', encoding='utf-8') as fh:
                                json.dump(outobj, fh, indent=2, ensure_ascii=False)
                        except Exception as e:
                            print('Failed to write out file:', e, file=sys.stderr)
                if end_time and time.time() >= end_time:
                    break
        except KeyboardInterrupt:
            pass

    # final summary
    print('--- Final Summary ---')
    total = sum(counts.values())
    print(f'total events: {total}')
    for k, v in sorted(counts.items(), key=lambda x: x[1], reverse=True):
        print(f'  {k}: {v}')
    if args.out:
        outobj = {
            'ts': int(time.time()),
            'total': total,
            'counts': dict(counts),
            'tags': dict(tag_counts),
            'samples': {k: list(v) for k, v in samples.items()}
        }
        with open(args.out, 'w', encoding='utf-8') as fh:
            json.dump(outobj, fh, indent=2, ensure_ascii=False)

if __name__ == '__main__':
    main()
