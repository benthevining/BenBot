# Openings data

These files are used by libchess's openings classifier (`libchess/notation/Openings.hpp`). They're embedded into the library at build time by `libchess/cmake/EmbedOpenings.cmake`.

The `.tsv` files are copied unchanged from [lichess-org/chess-openings](https://github.com/lichess-org/chess-openings), at commit [`48a8c0e7`](https://github.com/lichess-org/chess-openings/tree/48a8c0e733facfdc9a3723fe882e51ec28014074). Each file has 3 columns: the ECO code, the opening's name, & the moves of the line as PGN movetext.

The data is released into the public domain under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/); see `COPYING.txt` for the full text. Thanks to the lichess.org contributors who maintain it.

To update the data, download the `a.tsv` to `e.tsv` files from the upstream repository into this directory, & update the commit above.
