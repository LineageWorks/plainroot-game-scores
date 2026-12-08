/**
 * @file
 * @brief Persistent local score tables, ranked entries, and caller-owned snapshots.
 *
 * Open a table for a game and mode, submit entries, then obtain a ranked
 * snapshot. Snapshot contents remain tied to its lifetime.
 */

#ifndef PLAINROOT_GAME_SCORES_H
#define PLAINROOT_GAME_SCORES_H

#include <stddef.h>
#include <stdint.h>

#if defined __GNUC__
#  define PLAINROOT_GAME_SCORES_API __attribute__((visibility("default")))
#else
#  define PLAINROOT_GAME_SCORES_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PLAINROOT_GAME_SCORES_LIMIT_V1 10
#define PLAINROOT_GAME_SCORES_NAME_BYTES_V1 96

typedef enum plainroot_game_scores_result_v1 {
  PLAINROOT_GAME_SCORES_OK = 0,
  PLAINROOT_GAME_SCORES_BELOW_CUTOFF = 1,
  PLAINROOT_GAME_SCORES_INVALID_NAME = 2,
  PLAINROOT_GAME_SCORES_INVALID_ARGUMENT = 3,
  PLAINROOT_GAME_SCORES_STORAGE_ERROR = 4,
} plainroot_game_scores_result_v1;

typedef struct plainroot_game_score_v1 {
  int64_t score;
  char name[PLAINROOT_GAME_SCORES_NAME_BYTES_V1 + 1];
} plainroot_game_score_v1;

typedef struct plainroot_game_scores_table_v1 {
  uint32_t count;
  plainroot_game_score_v1 entries[PLAINROOT_GAME_SCORES_LIMIT_V1];
} plainroot_game_scores_table_v1;

typedef struct plainroot_game_scores_game_list plainroot_game_scores_game_list;

/** Game IDs are 1–64 lowercase ASCII letters, digits, underscores, or hyphens.
 * IDs and round IDs are NUL-terminated. The data directory follows XDG_DATA_HOME.
 * Read returns an empty table for a missing score file. On success entries are
 * ranked by descending score, with earlier entries first for tied scores.
 * The output is cleared on failure. */
PLAINROOT_GAME_SCORES_API plainroot_game_scores_result_v1
plainroot_game_scores_read_v1(const char *game_id,
                             plainroot_game_scores_table_v1 *output);

/** Names use UTF-8 and accept at most 24 Unicode code points after trimming
 * ASCII whitespace. Control characters and line separators are rejected.
 * A retained round can be retried using its 32-character lowercase hex ID. */
PLAINROOT_GAME_SCORES_API plainroot_game_scores_result_v1
plainroot_game_scores_submit_v1(const char *game_id, const char *name,
                               size_t name_size, int64_t score,
                               const char *round_id);

/** Obtain a snapshot of game IDs with a regular scores file, sorted by ID.
 * The returned snapshot is owned by the caller. The output is null on failure.
 * A listed file may still report a read error. Game titles are caller-owned. */
PLAINROOT_GAME_SCORES_API plainroot_game_scores_result_v1
plainroot_game_scores_list_games_v1(plainroot_game_scores_game_list **output);

PLAINROOT_GAME_SCORES_API size_t
plainroot_game_scores_game_list_count_v1(const plainroot_game_scores_game_list *list);

/** The ID is borrowed from the snapshot and null for an invalid index. */
PLAINROOT_GAME_SCORES_API const char *
plainroot_game_scores_game_list_id_v1(const plainroot_game_scores_game_list *list,
                                     size_t index);

PLAINROOT_GAME_SCORES_API void
plainroot_game_scores_game_list_release_v1(plainroot_game_scores_game_list *list);

#ifdef __cplusplus
}
#endif

#endif
