# fastchess

Tests that utilize the `fastchess` tool. This tool can perform UCI compliance testing, and we also use it for SPRT testing.

## SPRT testing

SPRT testing works by playing a match between the previous ("baseline") build and the new build. This directory creates custom targets that you can run to automate this process.

None of these targets are run by CTest; SPRT testing should be invoked manually.

In CI, tagging a PR's title runs an SPRT test of the PR's head against its base commit, and the results are posted as a PR comment:
* `[sprt-gain]` or `[sprt]`: gainer bounds ([0, 5])
* `[sprt-big]`: wider gainer bounds ([0, 10]), for changes expected to gain a lot of Elo; these finish much sooner (wins over `[sprt-gain]` and `[sprt]`)
* `[sprt-ltc]`: gainer bounds ([0, 5]) at a long time control (40+0.4 instead of 8+0.08), for changes whose gains grow with search depth, such as extensions (wins over `[sprt-big]`, `[sprt-gain]` and `[sprt]`)
* `[sprt-smp]`: gainer bounds ([0, 5]) with each engine searching with 2 threads, for changes to the multithreaded search (wins over `[sprt-ltc]`, `[sprt-big]`, `[sprt-gain]` and `[sprt]`)
* `[sprt-smp4]`: gainer bounds ([0, 5]) with each engine searching with 4 threads, for multithreaded changes that only matter with more than one helper thread, such as best-thread selection (wins over `[sprt-smp]` and the tags above it)
* `[sprt-smp-nonreg]`: non-regression bounds ([-5, 0]) with each engine searching with 2 threads (wins over all of the above)
* `[sprt-nonreg]`: non-regression bounds ([-5, 0]) (wins if the title has more than one tag)

Adding a tag to the title of an existing PR (or switching to a different test type) starts the test; each new push restarts it.

By default the games are played on Linux (x86) runners. Adding `[macos]` to the title as well as one of the tags above (e.g. `fix: ... [sprt-nonreg] [macos]`) plays them on macOS (Apple silicon) runners instead, for changes that only affect behaviour on some platforms (for example, ones that depend on the cache line size, which is 128 bytes on Apple silicon but 64 on x86). `[macos]` on its own does nothing. Adding or removing `[macos]` while a test is running restarts it on the other platform. Public repos only get 5 concurrent macOS jobs, which CI's macOS jobs share, so a macOS test's shards may have to queue. The macOS runners also have 3 cores instead of 4, so each shard plays fewer games at once, and the test gets through fewer games per round.

Adding `[tb]` to the title as well (e.g. `feat: ... [sprt] [tb]`) gives both engines the 3-4-5 piece Syzygy tablebases (WDL & DTZ, about 1 GB), for changes to how the engine uses them. `[tb]` on its own does nothing, and adding or removing it restarts the test. The tables are downloaded from lichess by `scripts/DownloadSyzygy.py` & kept in the actions cache (by the `.github/actions/syzygy_tables` action): before the first round, a job caches them if they aren't already, & each shard restores them from the cache. A PR's caches can only be used by that PR, but ones made on main can be used by any PR.

To measure what the tablebases gain, run the `SPRT` workflow by hand on main, with `use_main` on & `syzygy` set to `test`: only the tested engine gets the tables, & otherwise the two engines are the same. `syzygy` set to `both` gives both engines the tables, & `test_options` & `base_options` set any other UCI options for each side (as space-separated `Name=Value` pairs). The latest release doesn't have a `SyzygyPath` option yet, so the baseline can only have the tables when it's main.

The PR tests are sharded across 4 runners, in rounds of about 40 minutes. Each shard plays games with a different opening order, without stopping at the SPRT bounds. After each round, the shards' pentanomial results from all the rounds so far are combined (by `.github/actions/run_sprt/CombineSPRTResults.py`), and the test stops if a bound has been reached. The PR comment also shows each engine's nodes per second over all the games so far (from the move comments in the games' PGNs, by `.github/actions/run_sprt/SPRTNps.py`), since a small slowdown on the Linux runners can cost Elo without showing up on other machines. The test stops after 16 rounds (about 30000 games, or about 11.5 hours) even if it hasn't reached a bound. LTC games take about 5 times as long, so an `[sprt-ltc]` test only gets through about 6000 games in 16 rounds. Each game in an SMP test needs 2 cores, so a shard plays half as many games at once (only 1 on the macOS runners). A 4-thread SMP test plays 1 game at a time per shard, so it gets through about a quarter as many games, and on the macOS runners the engine to move has more threads than there are cores. The SMP tests can't be run against the latest release until a release has a Threads option that goes above 1. The PR's head has to have the `sprt_gain_ltc` target, so a branch from before it was added needs main merged in first.

## CMake

### Options

* `BENBOT_SPRT_SHARD`: if `ON`, the SPRT targets play games until they're stopped instead of stopping at the SPRT bounds, so that the results can be combined with other shards'. Defaults to `OFF`.
* `BENBOT_SPRT_SEED`: seed for the SPRT targets' random opening order. If empty (the default), fastchess picks one.
* `BENBOT_SPRT_TEST_OPTIONS` & `BENBOT_SPRT_BASE_OPTIONS`: extra UCI options for the tested & baseline engines in the SPRT targets, as space-separated `Name=Value` pairs (e.g. `SyzygyPath=/path/to/tables`). Empty by default.

### Targets

* `sprt_set_baseline`: Builds `ben_bot` and uses this new binary as the baseline for the next SPRT test
* `sprt_gain`: runs SPRT testing with gainer bounds
* `sprt_gain_big`: runs SPRT testing with wider gainer bounds
* `sprt_non_regression`: runs SPRT testing with non-regression bounds
* `sprt_gain_ltc`: runs SPRT testing with gainer bounds at a long time control (40+0.4)
* `sprt_smp_gain`: runs SPRT testing with gainer bounds, with each engine searching with 2 threads
* `sprt_smp4_gain`: runs SPRT testing with gainer bounds, with each engine searching with 4 threads
* `sprt_smp_non_regression`: runs SPRT testing with non-regression bounds, with each engine searching with 2 threads
* `estimate_elo`: estimates the engine's Elo (see below). Needs Python & Stockfish
* `tuner_datagen`: plays `ben_bot` against itself to make data for the eval tuner (only if `BENBOT_TUNER` is on; see `tools/tuner/README.md`)

## Estimating the Elo

`EstimateElo.py` plays a gauntlet against opponents of known strength & fits one rating to all the results (the maximum likelihood fit of the logistic Elo model). By default the opponents are Stockfish with `UCI_LimitStrength` at `UCI_Elo` 2200, 2500, 2800 & 3100, 200 games each at 60+0.6. The levels should be spread either side of the engine's rating, since a fit to opponents that are all weaker than the engine leans on how the calibration holds up far from 50%. Stockfish calibrated `UCI_Elo` against versions of the Stash engine that are rated on CCRL Blitz, so the estimate is roughly on the CCRL Blitz scale, but only to within about 100 Elo ([Stockfish PR #4341](https://github.com/official-stockfish/Stockfish/pull/4341)). Self-play SPRT gains don't add up to a rating like this, since they overstate how much stronger the engine is against other engines.

```shell
python3 tests/fastchess/EstimateElo.py <path/to/ben_bot> --book <openings.pgn>
```

The main options are `--levels` (Stockfish levels to play, from 1320 to 3190), `--opponent <elo> <cmd>` (another engine with a known rating, can be given more than once), `--games`, `--tc` and `--concurrency`; run it with `--help` for the rest. Each match's log & games go in `logs/elo/`, and `--reuse-logs` skips matches whose log already has results, so an interrupted run can carry on & extra opponents can be added to an earlier run. It prints a Markdown table of the results against each opponent & the estimate with its 95% error margin, and warns when a result is too lopsided to say much, in which case closer levels narrow the error.

With the defaults, a run takes about 5 hours on 8 cores.

The `estimate_elo` workflow runs it in CI & opens a PR that updates the Elo in the main README. It runs for each new release, & can be started by hand on any branch or tag that has the workflow, with other levels, game counts or time controls. Each level is played on its own runner (about 2.5 hours each with the defaults), & a level that hits the time limit still counts the games it finished.

## Dependencies

### Programs
* [fastchess](https://github.com/Disservin/fastchess), for UCI compliance testing and SPRT testing
* [Stockfish](https://stockfishchess.org/), as the opponent for estimating the Elo

## Scripts

* `<BuildDir>/InjectSPRTBaseline-$<CONFIG>.cmake` is generated by CMake and allows you to inject an arbitrary executable path to be used as the baseline for the `sprt` test. Run it with the `BASELINE_BINARY` variable defined to the desired baseline path, for example:
```shell
cmake -D BASELINE_BINARY=ben_bot -P <BuildDir>/InjectSPRTBaseline-Release.cmake
```
