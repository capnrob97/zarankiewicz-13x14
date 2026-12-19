#!/usr/bin/env python3
"""Scan only the KEPT states (sum >= T) of a v4 level file with check.py's
is_bad(). If kept > max_sample, take a random sample instead.

Usage: python3 scan_level_kept.py <levelfile> <T> [max_sample]
Prints: scanned=<n> BAD=<n>, and up to 20 BAD grid details + text files in
/tmp/badscan_kNN/.  Exit code 1 if any BAD found.
"""
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check import is_bad

NC = 14
MAXN_ = 27
GRAPH_BYTES = MAXN_ * 8


def main():
    if len(sys.argv) < 3:
        print("usage: scan_level_kept.py <levelfile> <T> [max_sample]",
              file=sys.stderr)
        sys.exit(2)
    path, T = sys.argv[1], int(sys.argv[2])
    max_sample = int(sys.argv[3]) if len(sys.argv) > 3 else 100000

    data = open(path, "rb").read()
    off = 0
    (n,) = struct.unpack_from("<I", data, off); off += 4

    # First pass: offsets of kept states.
    offs = []
    for t in range(n):
        base = off
        (k,) = struct.unpack_from("<i", data, off); off += 4
        (sumv,) = struct.unpack_from("<q", data, off); off += 8
        off += 2 * k + GRAPH_BYTES
        if sumv >= T:
            offs.append((base, k))

    total_kept = len(offs)
    sample = offs
    sampled = False
    if total_kept > max_sample:
        random.seed(12345)
        sample = random.sample(offs, max_sample)
        sampled = True

    bad = 0
    tag = os.path.basename(path).replace(".dat", "")
    outdir = "/tmp/badscan_%s" % tag
    for idx, (base, k) in enumerate(sample):
        o = base + 4
        (sumv,) = struct.unpack_from("<q", data, o); o += 8
        rows = struct.unpack_from("<%dH" % k, data, o)
        rl = [[(r >> c) & 1 for c in range(NC)] for r in rows]
        if is_bad(rl):
            bad += 1
            if bad <= 20:
                os.makedirs(outdir, exist_ok=True)
                gf = os.path.join(outdir, "grid_%s.txt" % idx)
                with open(gf, "w") as f:
                    for r in rows:
                        f.write("".join(
                            "1" if (r >> c) & 1 else "0"
                            for c in range(NC)) + "\n")
                print("BAD #%d k=%d sum=%d -> %s" % (idx, k, sumv, gf))

    print("file=%s total_states=%d kept(sum>=%d)=%d scanned=%d%s BAD=%d"
          % (path, n, T, total_kept, len(sample),
             " (random sample)" if sampled else "", bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
