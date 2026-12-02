#include <plainroot/games/scores.h>
#include <plainroot/core/filesystem.hpp>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

struct plainroot_game_scores_game_list {
  std::vector<std::string> ids;
};

namespace {

namespace fs = plainroot::core::filesystem;
constexpr std::size_t max_scores = PLAINROOT_GAME_SCORES_LIMIT_V1;
constexpr std::size_t max_name_length = 24;

struct Entry {
  int64_t score;
  std::string round_id;
  std::string name;
};

std::filesystem::path games_directory() {
  if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && xdg[0] == '/')
    return std::filesystem::path(xdg) / "plainroot/games";
  if (const char* home = std::getenv("HOME"); home && home[0] == '/')
    return std::filesystem::path(home) / ".local/share/plainroot/games";
  return {};
}

bool valid_game(std::string_view id) {
  return !id.empty() && id.size() <= 64 &&
         std::ranges::all_of(id, [](char byte) {
           return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
                  byte == '_' || byte == '-';
         });
}

bool valid_round(std::string_view id) {
  return id.size() == 32 && std::ranges::all_of(id, [](char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
  });
}

std::string_view trim_name(std::string_view name) {
  constexpr std::string_view spaces = " \t\r\n\v\f";
  const auto begin = name.find_first_not_of(spaces);
  if (begin == std::string_view::npos) return {};
  return name.substr(begin, name.find_last_not_of(spaces) - begin + 1);
}

bool next_code_point(std::string_view& text, uint32_t& code_point) {
  const auto first = static_cast<unsigned char>(text.front());
  text.remove_prefix(1);
  if (first < 0x80) {
    code_point = first;
    return true;
  }
  size_t remaining = 0;
  uint32_t minimum = 0;
  if (first >= 0xc2 && first <= 0xdf) {
    code_point = first & 0x1f;
    remaining = 1;
    minimum = 0x80;
  } else if (first >= 0xe0 && first <= 0xef) {
    code_point = first & 0x0f;
    remaining = 2;
    minimum = 0x800;
  } else if (first >= 0xf0 && first <= 0xf4) {
    code_point = first & 0x07;
    remaining = 3;
    minimum = 0x10000;
  } else {
    return false;
  }
  if (text.size() < remaining) return false;
  for (size_t index = 0; index < remaining; ++index) {
    const auto byte = static_cast<unsigned char>(text[index]);
    if ((byte & 0xc0) != 0x80) return false;
    code_point = (code_point << 6) | (byte & 0x3f);
  }
  text.remove_prefix(remaining);
  return code_point >= minimum && code_point <= 0x10ffff &&
         !(code_point >= 0xd800 && code_point <= 0xdfff);
}

bool valid_name(std::string_view name) {
  if (name.empty() || name.size() > PLAINROOT_GAME_SCORES_NAME_BYTES_V1) return false;
  for (size_t count = 0; !name.empty(); ++count) {
    uint32_t code_point = 0;
    if (count == max_name_length || !next_code_point(name, code_point) ||
        code_point < 0x20 || (code_point >= 0x7f && code_point <= 0x9f) ||
        code_point == 0x2028 || code_point == 0x2029)
      return false;
  }
  return true;
}

class ScoreLock {
 public:
  explicit ScoreLock(const std::filesystem::path& path)
      : fd_(open(path.c_str(), O_CREAT | O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600)) {}
  ~ScoreLock() { if (fd_ >= 0) close(fd_); }
  ScoreLock(const ScoreLock&) = delete;
  ScoreLock& operator=(const ScoreLock&) = delete;

  bool acquire() const {
    if (fd_ < 0) return false;
    int result;
    do {
      result = flock(fd_, LOCK_EX);
    } while (result < 0 && errno == EINTR);
    return result == 0;
  }

 private:
  int fd_;
};

std::optional<std::vector<Entry>> read_entries(const std::filesystem::path& path) {
  fs::Metadata metadata;
  const auto file_status = fs::stat(path.native(), metadata);
  if (file_status == PLAINROOT_CORE_FS_NOT_FOUND) return std::vector<Entry>{};
  if (file_status != PLAINROOT_CORE_FS_OK ||
      metadata.kind != PLAINROOT_CORE_FS_ENTRY_REGULAR_FILE)
    return std::nullopt;
  fs::Buffer buffer;
  const auto status = fs::read_utf8(path.native(), buffer, fs::ReadOptions{4096});
  if (status != PLAINROOT_CORE_FS_OK) return std::nullopt;

  std::vector<Entry> entries;
  auto text = buffer.text();
  while (!text.empty()) {
    const auto end = text.find('\n');
    if (end == std::string_view::npos || entries.size() == max_scores) return std::nullopt;
    const auto line = text.substr(0, end);
    text.remove_prefix(end + 1);
    const auto first = line.find('\t');
    if (first == std::string_view::npos) return std::nullopt;
    const auto second = line.find('\t', first + 1);
    if (second == std::string_view::npos) return std::nullopt;
    const auto round_id = line.substr(first + 1, second - first - 1);
    const auto name = line.substr(second + 1);
    int64_t score = 0;
    const auto result = std::from_chars(line.data(), line.data() + first, score);
    if (result.ec != std::errc{} || result.ptr != line.data() + first || score < 0 ||
        !valid_round(round_id) || !valid_name(name))
      return std::nullopt;
    entries.push_back({score, std::string(round_id), std::string(name)});
  }
  std::stable_sort(entries.begin(), entries.end(),
                   [](const Entry& a, const Entry& b) { return a.score > b.score; });
  return entries;
}

}  // namespace

extern "C" plainroot_game_scores_result_v1 plainroot_game_scores_read_v1(
    const char* game_id, plainroot_game_scores_table_v1* output) try {
  if (!output) return PLAINROOT_GAME_SCORES_INVALID_ARGUMENT;
  *output = {};
  if (!game_id || !valid_game(game_id)) return PLAINROOT_GAME_SCORES_INVALID_ARGUMENT;
  const auto root = games_directory();
  if (root.empty()) return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
  const auto entries = read_entries(root / game_id / "scores.tsv");
  if (!entries) return PLAINROOT_GAME_SCORES_STORAGE_ERROR;

  for (const auto& entry : *entries) {
    auto& output_entry = output->entries[output->count++];
    output_entry.score = entry.score;
    std::memcpy(output_entry.name, entry.name.data(), entry.name.size());
  }
  return PLAINROOT_GAME_SCORES_OK;
} catch (...) {
  return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
}

extern "C" plainroot_game_scores_result_v1 plainroot_game_scores_submit_v1(
    const char* game_id, const char* name, size_t name_size, int64_t score,
    const char* round_id) try {
  if (!game_id || !valid_game(game_id) || score < 0 ||
      !round_id || !valid_round(round_id))
    return PLAINROOT_GAME_SCORES_INVALID_ARGUMENT;
  if (!name) return PLAINROOT_GAME_SCORES_INVALID_NAME;
  const auto clean_name = trim_name(std::string_view(name, name_size));
  if (!valid_name(clean_name)) return PLAINROOT_GAME_SCORES_INVALID_NAME;

  const auto root = games_directory();
  if (root.empty()) return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
  const auto directory = root / game_id;
  if (fs::create_directories(directory.native()) != PLAINROOT_CORE_FS_OK)
    return PLAINROOT_GAME_SCORES_STORAGE_ERROR;

  const ScoreLock lock(directory / "scores.lock");
  if (!lock.acquire()) return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
  const auto path = directory / "scores.tsv";
  auto entries = read_entries(path);
  if (!entries) return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
  if (std::ranges::any_of(*entries, [round_id](const Entry& entry) {
        return entry.round_id == round_id;
      }))
    return PLAINROOT_GAME_SCORES_OK;
  if (entries->size() == max_scores && score <= entries->back().score)
    return PLAINROOT_GAME_SCORES_BELOW_CUTOFF;

  const auto place = std::upper_bound(entries->begin(), entries->end(), score,
      [](int64_t value, const Entry& entry) { return value > entry.score; });
  entries->insert(place, {score, round_id, std::string(clean_name)});
  if (entries->size() > max_scores) entries->pop_back();
  std::string text;
  for (const auto& entry : *entries)
    text += std::to_string(entry.score) + '\t' + entry.round_id + '\t' + entry.name + '\n';
  const auto result = fs::write_utf8(path.native(), text,
      {.flags = PLAINROOT_CORE_FS_WRITE_DURABLE, .file_mode = 0600});
  return result == PLAINROOT_CORE_FS_OK ? PLAINROOT_GAME_SCORES_OK
                                       : PLAINROOT_GAME_SCORES_STORAGE_ERROR;
} catch (...) {
  return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
}

extern "C" plainroot_game_scores_result_v1 plainroot_game_scores_list_games_v1(
    plainroot_game_scores_game_list** output) try {
  if (!output) return PLAINROOT_GAME_SCORES_INVALID_ARGUMENT;
  *output = nullptr;
  const auto root = games_directory();
  if (root.empty()) return PLAINROOT_GAME_SCORES_STORAGE_ERROR;

  fs::DirectoryListing listing;
  const auto result = fs::list_directory(root.native(), listing);
  if (result != PLAINROOT_CORE_FS_OK && result != PLAINROOT_CORE_FS_NOT_FOUND)
    return PLAINROOT_GAME_SCORES_STORAGE_ERROR;

  auto snapshot = std::make_unique<plainroot_game_scores_game_list>();
  for (size_t index = 0; index < listing.size(); ++index) {
    fs::Entry entry;
    if (listing.get(index, entry) != PLAINROOT_CORE_FS_OK)
      return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
    if (entry.kind != PLAINROOT_CORE_FS_ENTRY_DIRECTORY || !valid_game(entry.name))
      continue;
    fs::Metadata file;
    const auto path = root / entry.name / "scores.tsv";
    if (fs::stat(path.native(), file) == PLAINROOT_CORE_FS_OK &&
        file.kind == PLAINROOT_CORE_FS_ENTRY_REGULAR_FILE)
      snapshot->ids.emplace_back(entry.name);
  }
  std::ranges::sort(snapshot->ids);
  *output = snapshot.release();
  return PLAINROOT_GAME_SCORES_OK;
} catch (...) {
  return PLAINROOT_GAME_SCORES_STORAGE_ERROR;
}

extern "C" size_t plainroot_game_scores_game_list_count_v1(
    const plainroot_game_scores_game_list* list) {
  return list ? list->ids.size() : 0;
}

extern "C" const char* plainroot_game_scores_game_list_id_v1(
    const plainroot_game_scores_game_list* list, size_t index) {
  return list && index < list->ids.size() ? list->ids[index].c_str() : nullptr;
}

extern "C" void plainroot_game_scores_game_list_release_v1(
    plainroot_game_scores_game_list* list) {
  delete list;
}
