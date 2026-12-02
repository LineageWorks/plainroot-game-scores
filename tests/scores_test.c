#define _POSIX_C_SOURCE 200809L
#include <plainroot/games/scores.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define REQUIRE(condition) do { \
  if (!(condition)) { \
    fprintf(stderr, "Line %d: %s\n", __LINE__, #condition); \
    exit(EXIT_FAILURE); \
  } \
} while (0)

static plainroot_game_scores_result_v1 submit(const char *game, const char *name,
                                              int64_t score, unsigned int round) {
  char id[33];
  snprintf(id, sizeof(id), "%032x", round);
  return plainroot_game_scores_submit_v1(game, name, strlen(name), score, id);
}

static void check_ranking(void) {
  plainroot_game_scores_table_v1 table;
  REQUIRE(plainroot_game_scores_read_v1("snake", &table) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(table.count == 1 && table.entries[0].score == 375);
  REQUIRE(strcmp(table.entries[0].name, "أمل Levi") == 0);

  REQUIRE(submit("blocks", "  أمل Levi  ", 1012, 1) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(submit("blocks", "Retry", 9999, 1) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(submit("blocks", "Tied player", 1012, 2) == PLAINROOT_GAME_SCORES_OK);
  for (unsigned int index = 3; index < 14; ++index)
    REQUIRE(submit("blocks", "Player", 900 + index, index) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(submit("blocks", "Below cutoff", 0, 14) == PLAINROOT_GAME_SCORES_BELOW_CUTOFF);
  REQUIRE(plainroot_game_scores_read_v1("blocks", &table) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(table.count == PLAINROOT_GAME_SCORES_LIMIT_V1);
  REQUIRE(strcmp(table.entries[0].name, "أمل Levi") == 0);
  REQUIRE(strcmp(table.entries[1].name, "Tied player") == 0);
  REQUIRE(table.entries[0].score == 1012 && table.entries[1].score == 1012);
  for (uint32_t index = 1; index < table.count; ++index)
    REQUIRE(table.entries[index - 1].score >= table.entries[index].score);

  char max_name[PLAINROOT_GAME_SCORES_NAME_BYTES_V1 + 1] = {0};
  for (size_t offset = 0; offset < sizeof(max_name) - 1; offset += 4)
    memcpy(max_name + offset, "\360\237\232\200", 4);
  REQUIRE(submit("blocks", max_name, 1013, 15) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(plainroot_game_scores_read_v1("blocks", &table) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(strcmp(table.entries[0].name, max_name) == 0);
}

static void check_bad_input(void) {
  REQUIRE(submit("invalid", "Bad\tName", 10, 1) == PLAINROOT_GAME_SCORES_INVALID_NAME);
  REQUIRE(submit("invalid", "Name\342\200\250Split", 10, 1) == PLAINROOT_GAME_SCORES_INVALID_NAME);
  REQUIRE(submit("invalid", "\360\200\200\200", 10, 1) == PLAINROOT_GAME_SCORES_INVALID_NAME);
  REQUIRE(submit("invalid", "1234567890123456789012345", 10, 1) == PLAINROOT_GAME_SCORES_INVALID_NAME);
  REQUIRE(plainroot_game_scores_submit_v1("invalid", "a\0b", 3, 10,
      "00000000000000000000000000000001") == PLAINROOT_GAME_SCORES_INVALID_NAME);
  REQUIRE(submit("../invalid", "Player", 10, 1) == PLAINROOT_GAME_SCORES_INVALID_ARGUMENT);
  REQUIRE(submit("invalid", "Player", -1, 1) == PLAINROOT_GAME_SCORES_INVALID_ARGUMENT);
  plainroot_game_scores_table_v1 table;
  REQUIRE(plainroot_game_scores_read_v1("corrupt", &table) == PLAINROOT_GAME_SCORES_STORAGE_ERROR);
  REQUIRE(table.count == 0);
  REQUIRE(submit("corrupt", "Player", 10, 1) == PLAINROOT_GAME_SCORES_STORAGE_ERROR);
}

static void check_concurrent_submissions(void) {
  const pid_t child = fork();
  REQUIRE(child >= 0);
  const unsigned int offset = child == 0 ? 4 : 0;
  for (unsigned int index = 0; index < 4; ++index) {
    const unsigned int round = offset + index;
    REQUIRE(submit("concurrent", "Player", round, round) == PLAINROOT_GAME_SCORES_OK);
  }
  if (child == 0) _exit(EXIT_SUCCESS);
  int status = 0;
  REQUIRE(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  plainroot_game_scores_table_v1 table;
  REQUIRE(plainroot_game_scores_read_v1("concurrent", &table) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(table.count == 8);
  for (uint32_t index = 0; index < table.count; ++index)
    REQUIRE(table.entries[index].score == 7 - index);
}

static void write_file(const char *path, const char *contents) {
  FILE *file = fopen(path, "w");
  REQUIRE(file);
  REQUIRE(fputs(contents, file) >= 0);
  REQUIRE(fclose(file) == 0);
}

int main(void) {
  char fixture[] = "/tmp/plainroot-game-scores.XXXXXX";
  REQUIRE(mkdtemp(fixture));
  REQUIRE(setenv("XDG_DATA_HOME", fixture, 1) == 0);
  REQUIRE(chdir(fixture) == 0);

  plainroot_game_scores_table_v1 table;
  REQUIRE(plainroot_game_scores_read_v1("missing", &table) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(table.count == 0);
  plainroot_game_scores_game_list *empty = NULL;
  REQUIRE(plainroot_game_scores_list_games_v1(&empty) == PLAINROOT_GAME_SCORES_OK);
  REQUIRE(plainroot_game_scores_game_list_count_v1(empty) == 0);
  plainroot_game_scores_game_list_release_v1(empty);

  REQUIRE(mkdir("plainroot", 0700) == 0);
  REQUIRE(mkdir("plainroot/games", 0700) == 0);
  REQUIRE(mkdir("plainroot/games/snake", 0700) == 0);
  REQUIRE(mkdir("plainroot/games/corrupt", 0700) == 0);
  REQUIRE(mkdir("plainroot/games/prefs-only", 0700) == 0);
  write_file("plainroot/games/snake/scores.tsv", "375\t95df31c4f733e39c4d64df92f1419e07\tأمل Levi\n");
  write_file("plainroot/games/corrupt/scores.tsv", "invalid data");
  write_file("plainroot/games/prefs-only/preferences.lua", "return {}\n");

  check_ranking();
  check_bad_input();
  check_concurrent_submissions();

  plainroot_game_scores_game_list *games = NULL;
  REQUIRE(plainroot_game_scores_list_games_v1(&games) == PLAINROOT_GAME_SCORES_OK);
  const char *ids[] = {"blocks", "concurrent", "corrupt", "snake"};
  REQUIRE(plainroot_game_scores_game_list_count_v1(games) == sizeof(ids) / sizeof(ids[0]));
  for (size_t index = 0; index < sizeof(ids) / sizeof(ids[0]); ++index)
    REQUIRE(strcmp(plainroot_game_scores_game_list_id_v1(games, index), ids[index]) == 0);
  REQUIRE(plainroot_game_scores_game_list_id_v1(games, 4) == NULL);
  plainroot_game_scores_game_list_release_v1(games);

  const char *files[] = {
    "plainroot/games/blocks/scores.tsv", "plainroot/games/blocks/scores.lock",
    "plainroot/games/concurrent/scores.tsv", "plainroot/games/concurrent/scores.lock",
    "plainroot/games/corrupt/scores.tsv", "plainroot/games/corrupt/scores.lock",
    "plainroot/games/snake/scores.tsv", "plainroot/games/prefs-only/preferences.lua",
  };
  for (size_t index = 0; index < sizeof(files) / sizeof(files[0]); ++index)
    REQUIRE(unlink(files[index]) == 0);
  const char *directories[] = {
    "plainroot/games/blocks", "plainroot/games/concurrent", "plainroot/games/corrupt",
    "plainroot/games/snake", "plainroot/games/prefs-only", "plainroot/games", "plainroot",
  };
  for (size_t index = 0; index < sizeof(directories) / sizeof(directories[0]); ++index)
    REQUIRE(rmdir(directories[index]) == 0);
  REQUIRE(chdir("/") == 0);
  REQUIRE(rmdir(fixture) == 0);
  return EXIT_SUCCESS;
}
