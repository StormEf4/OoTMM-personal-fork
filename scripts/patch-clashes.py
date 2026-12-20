#!/usr/bin/env python3
"""
Fork tool: lists game addresses patched from two places in the payload sources.

Two patches on one address silently fight (the last one written wins), and an upstream merge can add a patch where a
fork feature already has one (2026-12-17: upstream's OoT forms took two Giant's Mask hook sites). Run it after every
upstream merge; any line it prints needs a look. It reads PATCH_START / PATCH_VROM in .S files and PATCH_FUNC /
PATCH_CALL in .c files, for each game with the shared src/common, and reports one address patched from two different
files. (Patches of one address in one file are usually #if branches; patches 4 bytes apart are usually neighboring
instructions, so check those by hand when a hook moves.)

  python3 scripts/patch-clashes.py
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'packages', 'generator', 'src')
PATTERN = re.compile(r'^\s*(?:PATCH_START|PATCH_VROM)\s+(0x[0-9a-fA-F]+)(?:\s*\+\s*(0x[0-9a-fA-F]+))?|PATCH_(?:FUNC|CALL)\(\s*(0x[0-9a-fA-F]+)', re.M)


def sites(game):
    out = []
    for top in (game, 'common'):
        for dirpath, _, files in os.walk(os.path.join(ROOT, top)):
            for name in files:
                if not name.endswith(('.c', '.S')):
                    continue
                path = os.path.join(dirpath, name)
                text = open(path, errors='ignore').read()
                for m in PATTERN.finditer(text):
                    addr = int(m.group(1) or m.group(3), 16) + (int(m.group(2), 16) if m.group(2) else 0)
                    line = text.count('\n', 0, m.start()) + 1
                    out.append((addr, os.path.relpath(path, ROOT), line))
    return sorted(out)


def main():
    found = 0
    for game in ('oot', 'mm'):
        s = sites(game)
        for (a, fa, la), (b, fb, lb) in zip(s, s[1:]):
            if a == b and fa != fb:
                print(f'{game}: {a:#x} {fa}:{la}  and  {b:#x} {fb}:{lb}')
                found += 1
    print(f'{found} clash(es)')
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
