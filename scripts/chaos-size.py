#!/usr/bin/env python3
"""Sizes of Chaos Mode's module and effect packs, from a Release build (NODE_ENV=production pnpm build in packages/generator).

    python3 scripts/chaos-size.py [mm|oot] [ovl dir]

"memory" is what each takes once it is loaded, "image" its code and data without what starts as zeros, "file" what goes
in the ROM before it is compressed (packages/tools/src/zovlc.c).
"""
import pathlib
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD = ROOT / 'packages/generator/build/tree/Release'


def sizes(path):
    data = path.read_bytes()[64:]                       # After the generator's header
    image, memory, _, _ = struct.unpack('>4I', data[-16:])  # ChaosModuleEnd in include/combo/chaos.h
    return memory, image, len(data)


def main():
    games = [a for a in sys.argv[1:] if a in ('oot', 'mm')] or ['oot', 'mm']
    build = next((pathlib.Path(a) for a in sys.argv[1:] if a not in ('oot', 'mm')), BUILD)
    for game in games:
        files = sorted(build.glob(f'{game}_ovl_Custom_Chaos*.zovlc'))
        if not files:
            sys.exit(f'No Chaos module in {build}: build it first')
        rows = [(f.stem.split('_ovl_')[1], *sizes(f)) for f in files]
        print(f'{game:<28}{"memory":>11}{"image":>11}{"file":>11}')
        for name, *row in rows + [('all', *map(sum, zip(*(r[1:] for r in rows))))]:
            print(f'{name:<28}' + ''.join(f'{n:>11,}' for n in row))
        print()


if __name__ == '__main__':
    main()
