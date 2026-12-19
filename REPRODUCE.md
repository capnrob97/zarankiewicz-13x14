# v5 release — enumeration of GOOD k×14 binary grids (k = 2..13)

This document explains how the v4/v5 release was produced and verified. The
project README (`README.md`) describes the mathematics; this file covers
environment, build commands, data formats and logs.

A grid is **BAD** if some set of 4 rows together with some set of 4 columns has
all 16 crossings equal to 1; otherwise it is **GOOD**. This release contains the
v4 enumerator that counts equivalence classes of GOOD k×14 grids (up to row and
column reordering, via nauty) under:

- every row has at least 9 ones;
- total number of ones ≥ T(k), with T(2..7)=20,30,40,50,60,69 and
  T(8..13)=78,87,96,105,114,123.

Each level k+1 is built only from the saved level-k grids: append a bottom row
whose weight is no more than the minimum existing row weight. Levels are stored
canonical and deduplicated; every finished level file is written temp+fsync+rename,
made read-only (0444), copied to `backup/`, and registered in `manifest.txt` as
`<path> sha256=<hex> grids=<n>`. Loading a level verifies its sha256 and grid
count against the manifest, and prints `loaded_kept == extended` per level
(exit 5 on mismatch). Overwriting an existing saved level is refused (exit 3);
manifest/sha/count mismatch or an unverified level is fatal (exit 4).

## Environment (versions used for the recorded run)

- Ubuntu 24.04.5 LTS (noble), Linux 7.0.0-1027-nvidia aarch64
- g++ (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0
- nauty: the v4 recorded run used nauty 2.8.8+ds-5 static `libnauty.a` from a
  bundled .deb (arm64). The v5 release links against the SYSTEM nauty instead:
  install it with `sudo apt install libnauty-dev`; if it is missing, build.sh
  stops and prints that command.
- Python 3.12.3

## Contents

- `enum_good_v4.cpp` — enumerator source (build.sh links the system libnauty;
  v5 adds only directory creation for levels/ and backup/, no search changes)
- `check.py` — independent GOOD/BAD checker for a text grid file
- `scan_level_kept.py` — run check.py's is_bad() over the kept states of a level
  file (full scan or random sample)
- `print_grids.py` — print grids saved in a level file as 0s and 1s
- `dump_scan_level.py`, `validate_dump.py` — grid dumping / independent validation helpers
- `test_good.txt`, `test_bad.txt` — example grids for check.py (GOOD / BAD)
- `manifest.txt` — sha256 + grid counts of the original levels/k02..k13.dat
- `build.sh` — build command (system nauty; stops with an install hint if missing)
- `README.md` — project README (result, method, verification commands)
- `grid_13x14_122.txt` — the 13×14 grid with 122 ones and no all-ones 4×4 block
- `second_check.cpp` — independently written checker search (no row-size limit;
  build per README.md: `g++ -O3 -march=native -o second_check second_check.cpp -lnauty`)
- `logs/` — exact stdout/stderr of every recorded run (v4_k2to7, v4_fix_k2to5_rerun,
  v4_k6..v4_k13 .out/.err, enum7.out from the original k=7 run, and
  v4_k8_fullscan.out = full check.py scan of all k=8 kept grids)

## Build (from this folder; needs system nauty)

    sudo apt install libnauty-dev   # once, if not already installed
    ./build.sh

build.sh detects the system nauty header and static library on ARM64 or x86-64
(`/usr/include/nauty` or `/usr/include/<multiarch>/nauty`; `libnauty.a` under
`/usr/lib/<multiarch>`, `/usr/lib`, or `/usr/local/lib`) and runs:

    g++ -O2 -std=c++17 -Wall -I<includedir> enum_good_v4.cpp <path>/libnauty.a -o enum_good_v4

If nauty is not installed it stops with: `sudo apt install libnauty-dev`

## Selftest

    ./enum_good_v4 selftest x        # expect 4 PASS lines, exit code 0

## Full reproduction from scratch (levels 2..13 in one go)

In a clean directory containing this release's sources (do NOT copy
`manifest.txt` into the workdir — the program creates its own there; keep the
release manifest aside for comparison):

    ./build.sh
    ./enum_good_v4 13 > rerun.out 2> rerun.err

(v5 creates `levels/` and `backup/` itself if missing; v4 required an explicit
`mkdir -p levels backup` first.)

This rebuilds levels k=2..13 from level 2 upward, saving each finished level to
`levels/kNN.dat` with manifest registration and a `backup/` copy. It refuses to
overwrite any existing level file (exit code 3), so run it only in an empty
workdir. All paths are cwd-relative; the original data is never touched.

Per-level resume (load ONLY saved level J, continue to K):

    ./enum_good_v4 K -load-k J       # e.g. ./enum_good_v4 9 -load-k 8

## check.py usage

    python3 check.py test_good.txt   # expect: GOOD
    python3 check.py test_bad.txt    # expect: BAD
    python3 check.py <gridfile>      # grid = k lines of 14 '0'/'1' chars

Full check.py scan of every kept grid at a level (third arg = max sample; set
above the state count for a full scan):

    python3 scan_level_kept.py levels/k08.dat 78 999999

Print the saved grids of a level as 0s/1s:

    python3 print_grids.py levels/k12.dat 114

## Expected results (numbers printed by the program; see logs/)

| k | T(k) | kept classes (sum ≥ T) | states in level file | max_ones | min_ones | time  | peak_mem_mb | log line source            |
|---|------|------------------------|----------------------|----------|----------|-------|-------------|----------------------------|
| 2 | 20   | 45                     | 56                   | —        | —        | —     | —           | v4_fix_k2to5_rerun.err (kept_j 45) |
| 3 | 30   | 647                    | 762                  | —        | —        | —     | —           | v4_fix_k2to5_rerun.err (kept_j 647) |
| 4 | 40   | 2319                   | 3744                 | —        | —        | —     | —           | v4_fix_k2to5_rerun.err (kept_j 2319) |
| 5 | 50   | 15442                  | 37206                | 56       | 50       | 29.7s | 32          | v4_fix_k2to5_rerun.out     |
| 6 | 60   | 24334                  | 147401               | 63       | 60       | 3.3s  | 131         | v4_k6.out                  |
| 7 | 69   | 146766                 | 146766               | 72       | 69       | 1.7s  | 194         | v4_k7.out                  |
| 8 | 78   | 291046                 | 291046               | 80       | 78       | 5.6s  | 301         | v4_k8.out                  |
| 9 | 87   | 84892                  | 84892                | 88       | 87       | 6.7s  | 223         | v4_k9.out                  |
|10 | 96   | 6201                   | 6201                 | 97       | 96       | 1.7s  | 55          | v4_k10.out                 |
|11 | 105  | 2                      | 2                    | 105      | 105      | 0.1s  | 6           | v4_k11.out                 |
|12 | 114  | 1                      | 1                    | 114      | 114      | 0.0s  | 3           | v4_k12.out                 |
|13 | 123  | 0                      | 0                    | 0        | 0        | 0.0s  | 3           | v4_k13.out                 |

Notes:

- "kept classes" is the program's `classes=` figure (states with sum ≥ T(k));
  for k=2..4 it is the `kept_j` count printed at the level transition, matching
  manifest.txt grids and the counts from the earlier v3 run.
- The level file stores ALL unique canonical GOOD states of that level; from
  k=8 on every state meets T(k), so kept = file states there (k08 full scan:
  `scanned=291046 BAD=0`, see logs/v4_k8_fullscan.out).
- k=13 keeps ZERO grids. The program proved level 12 had exactly 1 saved grid,
  loaded it (`PROOF level 12: 1==1`), and extended it; no extension met T(13)=123.

## Reproducibility check

After the from-scratch run above, every `levels/kNN.dat` sha256 and grid count
must equal the corresponding line in `manifest.txt` (which was copied from the
original run). Compare with:

    sha256sum levels/*.dat
    grep . manifest.txt   # or compare against SHA256SUMS in this folder

## Verification record (2026-12-18)

This release was verified end-to-end: a clean copy of the folder was built with
`build.sh` (selftest 4/4 PASS), then `mkdir -p levels backup` and
`./enum_good_v4 13` were run in one go (wall time 45.2 s, peak_mem_mb=421,
exit 0). All 12 reproduced level files matched the original manifest sha256
exactly (`ALL_MATCH`, see logs/v4_release_check_rerun.out), and every kept
count matched the original run: 45, 647, 2319, 15442, 24334, 146766, 291046,
84892, 6201, 2, 1, 0. Note: the first attempt without `mkdir -p levels backup`
exited 1 at the first save (`levels/k02.dat.tmp: No such file or directory`);
no data was written.

SHA256SUMS covers every file in this folder except SHA256SUMS itself.
