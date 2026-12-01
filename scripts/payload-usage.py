#!/usr/bin/env python3
"""Fork: shows what fills a game's payload (its resident code and data), biggest first.

Run after a Release build (`NODE_ENV=production pnpm build` in packages/generator):

    python3 scripts/payload-usage.py mm            # by source file
    python3 scripts/payload-usage.py mm --symbols  # by function or variable
    python3 scripts/payload-usage.py oot --top 80

It relinks the game once with a linker map (same inputs, same output bytes) and sums
every input section that lands in the payload. Strings that the linker merges
(.rodata.str*) are counted under the first file that has one. See
docs/custom/code-space.md.
"""
import argparse
import collections
import os
import re
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'packages', 'generator')
TREE = os.path.join(ROOT, 'build', 'tree', 'Release')
PAYLOAD = {'oot': (0x80400000, 0x80490000), 'mm': (0x80700000, 0x80780000)}


def link_map(game):
    cmd = subprocess.run(['ninja', '-C', TREE, '-t', 'commands', game], capture_output=True, text=True, check=True).stdout
    link = cmd.strip().split('\n')[-1]
    out = f' -o {game} '
    if out not in link:
        sys.exit(f'Could not find the link command of {game}')
    map_path = os.path.join(TREE, f'{game}.map')
    link = link.replace(out, f' -o {game}_mapped -Wl,-Map={game}.map ', 1)
    subprocess.run(link, shell=True, cwd=TREE, check=True, stdout=subprocess.DEVNULL)
    return map_path


def sections(map_path, lo, hi):
    pending = None
    for line in open(map_path).read().split('\n'):
        if pending:
            m = re.match(r'^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$', line)
            if m:
                yield pending, int(m[1], 16), int(m[2], 16), m[3]
            pending = None
            continue
        m = re.match(r'^ (\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$', line)
        if m:
            yield m[1], int(m[2], 16), int(m[3], 16), m[4]
            continue
        m = re.match(r'^ (\.\S+)$', line)
        if m:
            pending = m[1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('game', choices=['oot', 'mm'])
    ap.add_argument('--symbols', action='store_true', help='list functions and variables instead of files')
    ap.add_argument('--top', type=int, default=40)
    args = ap.parse_args()

    lo, hi = PAYLOAD[args.game]
    totals = collections.Counter()
    kinds = collections.Counter()
    for name, addr, size, obj in sections(link_map(args.game), lo, hi):
        if not size or not lo <= addr < hi:
            continue
        obj = re.sub(r'^.*CMakeFiles/[^/]+\.dir/', '', obj)
        kind = name.split('.')[1] if name.startswith('.') and name.count('.') else name
        kinds[kind] += size
        totals[f'{obj}  {name}' if args.symbols else obj] += size

    payload = os.path.getsize(os.path.join(TREE, f'{args.game}_payload.bin'))
    print(f'{args.game} payload: {payload} / {hi - lo} bytes ({hi - lo - payload} free)')
    print('by kind: ' + ', '.join(f'{k} {v}' for k, v in kinds.most_common()))
    for key, size in totals.most_common(args.top):
        print(f'{size:8d}  {key}')


main()
