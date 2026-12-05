# Plainroot Game Scores

`plainroot-game-scores` is the local leaderboard library for Plainroot Games.
It provides a versioned C ABI, a thin C++ wrapper, and a pkg-config package.
It depends on `plainroot-core` for filesystem operations. The same native
library can serve a Godot game, a Toolkit application, or a CLI.

## Read scores from a consumer

Depend on `plainroot-game-scores` in the consumer's build and include
`<plainroot/games/scores.h>` for C or `<plainroot/games/scores.hpp>` for C++.
A Meson consumer uses `dependency('plainroot-game-scores')`.

```cpp
#include <plainroot/games/scores.hpp>

namespace scores = plainroot::games::scores;

void load_leaderboards() {
  scores::GameList games;
  if (games.refresh() != PLAINROOT_GAME_SCORES_OK) return;
  for (size_t i = 0; i < games.size(); ++i) {
    scores::Table table{};
    const std::string_view id = games.id(i);
    if (scores::read(id.data(), table) == PLAINROOT_GAME_SCORES_OK) {
      // Present the game ID and table.entries[0 .. table.count).
    }
  }
}
```

Discovery returns IDs in alphabetical order for games with a regular
`scores.tsv` file. Reading a missing file succeeds with an empty table.
A malformed or unreadable file reports a storage error. Applications
supply display names, presentation, and launch actions.

## Save a score from a game

Give the game a stable lowercase ID and generate a new 32-character
lowercase hexadecimal ID per round. Submit that ID with the player's
UTF-8 name and nonnegative score. The library keeps ten entries per game
by descending score, with earlier entries first on ties. A retried
submission keeps the existing entry while the round remains in the table.
Submissions are serialized per game and replace the score file atomically.

The data is stored at `plainroot/games/<game_id>/scores.tsv` under
`XDG_DATA_HOME`, falling back to `~/.local/share`. Snake and Blocks use
the same IDs and file format as their previous releases. Godot games
can call `PlainrootScoreTable` from the `plainroot-godot` extension.

## Build and install

From the Games workspace, with the sibling Plainroot API's core library
built or with `plainroot-core` installed:

```sh
just build-scores
just test-scores
just stage-scores
```

The staged package installs the shared library, C and C++ headers, and
pkg-config metadata. A standalone checkout can use `meson setup build`,
`meson compile -C build`, and `meson test -C build` with
`plainroot-core` available to pkg-config.

## License

The software is licensed under the [GNU General Public License](LICENSE),
version 3 or any later version (`GPL-3.0-or-later`).
