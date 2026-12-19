#!/usr/bin/env python3
"""check.py - read a 0/1 grid from a file, print its size and number of ones,
and say GOOD or BAD.

A grid is BAD if some set of 4 rows together with some set of 4 columns has all
16 crossings equal to 1 (i.e. it contains an all-ones 4x4 submatrix).
Otherwise the grid is GOOD.

Usage: python3 check.py <gridfile>

File format: whitespace-separated tokens.
  - either a sequence of 0/1 values read row-major into rows x cols, or
  - one line per row (the usual way), e.g.:
        11111111100000
        ...
    '1'/'0' characters, or space-separated 1s and 0s.
"""

import sys
from itertools import combinations


def parse_grid(path):
    """Return a list of rows; each row is a list of ints (0/1)."""
    rows = []
    with open(path) as f:
        for line in f:
            toks = [t for t in line.split() if t]
            if not toks:
                continue
            # If tokens contain multi-char values, treat each char of each
            # token as a cell (so "11111111100000" works).  Otherwise the
            # tokens are single 0/1 cells.
            if any(len(t) > 1 for t in toks):
                row = []
                for t in toks:
                    for ch in t:
                        if ch not in "01":
                            raise ValueError(f"bad character {ch!r} in line")
                        row.append(int(ch))
            else:
                row = []
                for t in toks:
                    if t not in "01":
                        raise ValueError(f"bad token {t!r}")
                    row.append(int(t))
            rows.append(row)
    if not rows:
        raise ValueError("empty grid")
    width = len(rows[0])
    for i, r in enumerate(rows):
        if len(r) != width:
            raise ValueError(f"row {i} has width {len(r)}, expected {width}")
    return rows


def is_bad(rows):
    """True iff some 4 rows x 4 columns submatrix is all ones."""
    R = len(rows)
    if R < 4:
        return False
    ncols = len(rows[0])
    # For each pair of columns, collect the bitmask of rows where both are 1.
    # Four rows form an all-ones 4x4 submatrix iff some set of 4 columns has a
    # common row-pair... simpler and fast enough: for every 4-row subset, check
    # whether any 4 columns are all ones among those rows.
    for rowquad in combinations(range(R), 4):
        # For each column, the rows (within rowquad) that have a 1.
        colmask = []
        for c in range(ncols):
            m = 0
            for i in rowquad:
                if rows[i][c]:
                    m |= 1 << combinations_index(rowquad, i)
            colmask.append(m)
        # Need 4 columns whose masks all contain the full 4-bit mask.
        full = (1 << 4) - 1
        cnt = 0
        for m in colmask:
            if m & full == full:
                cnt += 1
                if cnt >= 4:
                    return True
    return False


def combinations_index(quad, x):
    return quad.index(x)


def main():
    if len(sys.argv) != 2:
        print("usage: python3 check.py <gridfile>", file=sys.stderr)
        sys.exit(2)
    rows = parse_grid(sys.argv[1])
    R = len(rows)
    C = len(rows[0])
    ones = sum(sum(r) for r in rows)
    verdict = "BAD" if is_bad(rows) else "GOOD"
    print(f"{R} x {C}")
    print(f"ones: {ones}")
    print(verdict)


if __name__ == "__main__":
    main()
