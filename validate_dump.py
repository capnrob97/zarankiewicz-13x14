#!/usr/bin/env python3
"""Validate every grid in a DUMP file independently with check.py logic.

Dump format: k lines of 4-hex-digit row masks (14-bit), then '-' separator.
Reports: total grids, count passing check.py's GOOD test, any BAD found,
and how many grids contain at least one pair of identical rows (which the
old program's level-2 construction could never build from identical pairs).
"""
import subprocess, sys

def grid_to_txt(rows_hex):
    lines = []
    for h in rows_hex:
        v = int(h, 16)
        # MSB-first convention used by check.py: bit 13 = leftmost column.
        s = ''.join('1' if (v >> (13 - c)) & 1 else '0' for c in range(14))
        lines.append(s)
    return '\n'.join(lines) + '\n'

def has_identical_pair(rows_hex):
    seen = set()
    for h in rows_hex:
        if h in seen:
            return True
        seen.add(h)
    return False

def main():
    path = sys.argv[1]
    grids, cur = [], []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if line == '-':
                grids.append(cur); cur = []
            else:
                cur.append(line)
    bad = 0; ident = 0; errors = 0
    tmp = '/tmp/validate_grid.txt'
    for g in grids:
        if has_identical_pair(g):
            ident += 1
        with open(tmp, 'w') as f:
            f.write(grid_to_txt(g))
        r = subprocess.run(['python3', 'check.py', tmp], capture_output=True, text=True)
        out = r.stdout.strip().splitlines()
        verdict = out[-1] if out else '<no output>'
        if verdict != 'GOOD':
            bad += 1
            print('NOT GOOD:', g, '->', verdict)
        elif r.returncode != 0:
            errors += 1
            print('ERROR on', g, r.stderr.strip()[:200])
    print(f'grids={len(grids)} bad_or_error={bad + errors} with_identical_row_pair={ident}')

if __name__ == '__main__':
    main()
