/**
 * @file
 * @brief C++ table ownership and snapshot wrappers for local game scores.
 */

#ifndef PLAINROOT_GAME_SCORES_HPP
#define PLAINROOT_GAME_SCORES_HPP

#include <plainroot/games/scores.h>

#include <memory>
#include <string_view>

namespace plainroot::games::scores {

using Result = plainroot_game_scores_result_v1;
using Table = plainroot_game_scores_table_v1;

inline Result read(const char* game_id, Table& table) {
  return plainroot_game_scores_read_v1(game_id, &table);
}

inline Result submit(const char* game_id, std::string_view name, int64_t score,
                     const char* round_id) {
  return plainroot_game_scores_submit_v1(game_id, name.data(), name.size(), score,
                                         round_id);
}

class GameList {
 public:
  Result refresh() {
    plainroot_game_scores_game_list* snapshot = nullptr;
    const auto result = plainroot_game_scores_list_games_v1(&snapshot);
    list_.reset(snapshot);
    return result;
  }

  size_t size() const { return plainroot_game_scores_game_list_count_v1(list_.get()); }

  std::string_view id(size_t index) const {
    const char* id = plainroot_game_scores_game_list_id_v1(list_.get(), index);
    return id ? std::string_view(id) : std::string_view{};
  }

 private:
  std::unique_ptr<plainroot_game_scores_game_list,
                  decltype(&plainroot_game_scores_game_list_release_v1)>
      list_{nullptr, plainroot_game_scores_game_list_release_v1};
};

}  // namespace plainroot::games::scores

#endif
