# Position solver

This directory contains a set of EPD files describing a test position with a known best move. The Python script in this directory executes the BenBot executable in the test position and checks that it outputs the best move.

Each EPD entry must have the following operations:
* `bm`: best move, in algebraic (SAN) notation
* `depth`: search depth. It is desirable to set this as low as possible, while still getting the correct answer. When adding new test positions, a good strategy is to start with depth 6; increase this if the test fails (if it still fails with a depth of 8, we likely won't find the move at any reasonable depth), and decrease this if the test passes.

Additional operations may be specified.

The test case data files contain positions from the following test suites:
* [Bratko-Kopec Test](https://www.chessprogramming.org/Bratko-Kopec_Test)
* [CCR One Hour Test](https://www.chessprogramming.org/CCR_One_Hour_Test)
* [Kaufman Test](https://www.chessprogramming.org/Kaufman_Test)
* [Louguet Chess Test II](https://www.chessprogramming.org/LCT_II) (LCT)

## Dependencies

### Programs
* Python interpreter, needed for wrapper script

### Python libraries
* [python-chess](https://python-chess.readthedocs.io/en/latest/index.html), used by the position solver wrapper script

## Sweeping the test suites

The depths drift as the search changes, so every so often it's worth re-checking them all against `main`. The `sweep/` directory has the scripts for this:

* `suites.epd`: every position from the four suites above, plus every position that's been in the EPD files
* `sweep.py`: searches each position with a Release `ben_bot` to a fixed depth & records the PV's first move at each depth
* `apply.py`: sets each test to 1 ply past the depth where it settles (the first depth from which every deeper search plays the test's first `bm`), & adds suite positions that settle at depth 21 or less with at least 3 more depths agreeing

```sh
python3 -I tests/position-solver/sweep/sweep.py Builds/clang/ben-bot/Release/ben_bot tests/position-solver/sweep/suites.epd sweep.json 24 180 4
python3 -I tests/position-solver/sweep/apply.py sweep.json tests/position-solver/sweep/suites.epd tests/position-solver/data
```

Then run the position solver tests to check the result. The search is the same on every platform (CI checks that the bench matches), so one sweep covers them all.
