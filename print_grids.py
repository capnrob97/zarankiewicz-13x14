#!/usr/bin/env python3
"""print_grids.py - print every grid saved in a v4 level file as 0s and 1s.

Usage: python3 print_grids.py <levelfile> [T]
If T is given, only grids with sum >= T are printed (the kept subset).
Row mask convention matches the C++ writer: bit j of a row's uint16 = column j.
"""
import struct
import sys

NC = 14
MAXN_ = 27
GRAPH_BYTES = MAXN_ * 8


def main():
    if len(sys.argv) < 2:
        print("usage: print_grids.py <levelfile> [T]", file=sys.stderr)
        sys.exit(2)
    path = sys.argv[1]
    T = int(sys.argv[2]) if len(sys.argv) > 2 else None

    data = open(path, "rb").read()
    off = 0
    (n,) = struct.unpack_from("<I", data, off); off += 4
    printed = 0
    for t in range(n):
        (k,) = struct.unpack_from("<i", data, off); off += 4
        (sumv,) = struct.unpack_from("<q", data, off); off += 8
        rows = struct.unpack_from("<%dH" % k, data, off)
        off += 2 * k
        off += GRAPH_BYTES
        if T is not None and sumv < T:
            continue
        printed += 1
        print("grid #%d of %s: k=%d ones=%d" % (t, path, k, sumv))
        for r in rows:
            print("".join("1" if (r >> c) & 1 else "0" for c in range(NC)))
        print()
    print("printed=%d of total_states=%d%s" % (
        printed, n, "" if T is None else " (kept: sum>=%d)" % T))


if __name__ == "__main__":
    main()
