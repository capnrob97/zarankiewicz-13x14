# The 13 × 14 grid with no filled 4 × 4 block: the maximum is 122

**Status: computer-assisted proof. Nobody outside this project has checked this code yet.** If you find a mistake, please open an issue.

**Someone else published this result first.** On 19 December 2026, Moshe Barak published a computer-assisted proof of the same value, along with z(14, 14; 4, 4) = 129: [Zenodo 25423323](https://zenodo.org/records/25423323). We found it that evening, while checking for earlier work before posting this. Our runs were already finished, and we had not seen his work. This repository is a separate proof of the 13 × 14 value only, using a different method.

## The puzzle

You have a grid with 13 rows and 14 columns, and you fill in as many squares as you can. The rule is that if you pick any 4 rows and any 4 columns, the 16 squares where they cross can't all be filled.

## The result

Published tables had narrowed the answer to either 122 or 123. This is a computer-assisted proof that the answer is 122.

In standard notation, the Zarankiewicz number z(13, 14; 4, 4) = 122, where z is the largest number of ones allowed. [OEIS A006626](https://oeis.org/A006626) counts one more than the maximum, so its next term, a(13), would be 123.

This settles one case. It does not solve the general Zarankiewicz problem.

## Why 122 is possible

`grid_13x14_122.txt` is a grid with 122 filled squares that follows the rule. To check it:

```bash
python3 check.py grid_13x14_122.txt
```

## Why 123 is impossible

1. **The emptiest row can't be above average.** If a 13-row grid had at least 123 filled squares, its emptiest row would have at most 9. Removing that row leaves at least 114 in 12 rows.
2. **Repeat that step.** 11 rows must hold at least 105, then 96, 87, 78, 69, 60, 50, 40, 30 and 20, down to 2 rows.
3. **Build upward.** Start with one row and add rows one at a time, never adding a row fuller than the ones already there. Keep every grid that follows the rule and meets the target. Any grid with 123 or more would have to pass through every stage.
4. **Nothing survives.** One 12-row grid is left, with 114 filled squares. The fullest row that can be added to it has 6, and 9 are needed.

Two grids count as the same if you can turn one into the other by reordering rows and columns.

| Rows | At least | Main program | Second program |
| ---: | ---: | ---: | ---: |
| 2 | 20 | 45 | 55 |
| 3 | 30 | 647 | 1,076 |
| 4 | 40 | 2,319 | 11,686 |
| 5 | 50 | 15,442 | 45,946 |
| 6 | 60 | 24,334 | 64,737 |
| 7 | 69 | 146,766 | 370,233 |
| 8 | 78 | 291,046 | 701,156 |
| 9 | 87 | 84,892 | 161,916 |
| 10 | 96 | 6,201 | 9,102 |
| 11 | 105 | 2 | 5 |
| 12 | 114 | 1 | 1 |
| 13 | 123 | **0** | **0** |

**Why the two columns differ.** The main program only allows rows with at least 9 filled squares. The second program has no such limit, so it finds more grids along the way. With the limit switched on, the second program gives exactly the same counts as the main one.

The limit is safe. A 123 grid with a row of 8 or fewer would leave at least 115 in 12 rows, and the second program shows that 12 rows can't hold more than 114.

## Run it yourself

You need Linux, g++, Python 3 and nauty (on Ubuntu, run `sudo apt install libnauty-dev`; we used version 2.8.8). The recorded run was on an ARM machine. `REPRODUCE.md` has the full details: versions, file formats, logs and how to compare your files with ours.

```bash
# Main program: under a minute on a DGX Spark
bash build.sh
./enum_good_v4 13

# Second program: 2 to 3 minutes on a DGX Spark
g++ -O3 -march=native -o second_check second_check.cpp -lnauty
./second_check 13
```

## What could still be wrong

- Both programs build grids row by row in the same way, so a flaw in that idea would affect both.
- Both use nauty to recognize repeated grids.
- The same team designed both programs.

Barak's proof reaches the same value with a different method, which makes a shared mistake less likely. It uses the published limit of 114 for 12 rows, and our second program confirms that limit separately. Claude has read his paper, but we have not run his programs. A formal proof in Lean would be stronger evidence still.

## Who did what

- **Robert Foster** ([capnrob97](https://github.com/capnrob97)) directed the project, ran the work, and is responsible for this result.
- **Clyde**, an AI agent built on OpenClaw and Qwen4-35B-A3B and running on a DGX Spark, wrote and ran the main program.
- **Claude**, an AI model from Anthropic, suggested the problem and the method, wrote the second program, reviewed the results, and helped draft this README.

## Related work

- Moshe Barak, [Two exact Zarankiewicz numbers](https://zenodo.org/records/25423323) (19 December 2026), published this value first.
- K. Zarankiewicz posed the general problem in 1951.
- [Zarankiewicz Numbers and Bipartite Ramsey Numbers](https://arxiv.org/abs/1604.01257) (2016) gives the upper bound of 123.
- [pinetail-a/zarankiewicz](https://github.com/pinetail-a/zarankiewicz) listed this case as open, with 122 as the lower bound.
- [OEIS A006626](https://oeis.org/A006626) lists the earlier cases, up to 12 × 13.

## License

MIT. See `LICENSE`.
