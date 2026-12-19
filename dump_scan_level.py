#!/usr/bin/env python3
"""Dump one v4 level file (levels/kNN.dat) to grid text files and run the
check.py verdict on every saved grid.

Usage: python3 dump_scan_level.py <levelfile> <outdir> [T]

Prints: total states, BAD count, GOOD count, and (if T given) how many of
the BAD grids have sum >= T (i.e. would be kept by the level filter).
Grid text files are written to <outdir>/grid_NNNNNN.txt so check.py can be
run on them individually.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check import is_bad  # the REAL checker logic from check.py

NC = 14
MAXN_ = 27
GRAPH_BYTES = MAXN_ * 8  # sizeof(setword)==8 on this build (verified)


def main():
    if len(sys.argv) < 3:
        print("usage: dump_scan_level.py <levelfile> <outdir> [T]",
              file=sys.stderr)
        sys.exit(2)
    path, outdir = sys.argv[1], sys.argv[2]
    T = int(sys.argv[3]) if len(sys.argv) > 3 else None

    data = open(path, "rb").read()
    off = 0
    (n,) = struct.unpack_from("<I", data, off); off += 4
    os.makedirs(outdir, exist_ok=True)

    total = bad = good = bad_kept = kept = 0
    for t in range(n):
        (k,) = struct.unpack_from("<i", data, off); off += 4
        (sumv,) = struct.unpack_from("<q", data, off); off += 8
        rows = struct.unpack_from("<%dH" % k, data, off)
        off += 2 * k
        off += GRAPH_BYTES  # skip canonical graph bytes

        lines = []
        for r in rows:
            lines.append("".join("1" if (r >> c) & 1 else "0"
                                 for c in range(NC)))
        gf = os.path.join(outdir, "grid_%06d.txt" % t)
        with open(gf, "w") as f:
            f.write("\n".join(lines) + "\n")

        rows_lists = [[int(ch) for ch in ln] for ln in lines]
        verdict_bad = is_bad(rows_lists)
        total += 1
        kept_here = (T is None) or (sumv >= T)
        if kept_here:
            kept += 1
        if verdict_bad:
            bad += 1
            if kept_here:
                bad_kept += 1
            print("BAD grid #%d k=%d sum=%d -> %s" % (t, k, sumv, gf))
        else:
            good += 1

    print("---")
    print("file=%s total_states=%d GOOD=%d BAD=%d" % (path, total, good, bad))
    if T is not None:
        print("with T=%d filter: kept=%d of which BAD=%d" % (T, kept, bad_kept))


if __name__ == "__main__":
    main()
