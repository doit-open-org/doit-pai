#include "zw_music_player.h"
#include "./music_best_match.h"
#include "application.h"
#include "audio/codecs/vb6824_audio_codec.h"
#include "device_state.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "mcp_server.h"
#include "mp3_player.h"
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <map>
#include "esp_vfs_fat.h"
#include "stdio.h"
#include <unordered_map>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

#define TAG "ZwMusicPlayer"

#define ENABLE_ROMAN_NUMERALS 0
// Feature toggle: Enable/disable Roman numeral support
// Set to 1 to enable, 0 to disable
#ifndef ENABLE_ROMAN_NUMERALS
#define ENABLE_ROMAN_NUMERALS 1
#endif

namespace {
constexpr uint32_t kSpeakingWaitTimeoutMs = 20000;
constexpr uint32_t kSpeakingCheckIntervalMs = 50;
constexpr size_t kTaskStackSize = 4096;
constexpr int kTaskPriority = 1;
constexpr size_t kMaxMusicListDisplay =
    30; // Reduced from 70 to prevent MQTT message size issues
constexpr size_t kMaxMqttPayloadBytes = 1024;
// McpTool::Call wraps the list in content[0].text, escaping every JSON quote.
// Reserve the JSON-RPC reply and protocol wrapper, including a UUID session ID.
constexpr size_t kMcpToolTextWrapperBytes = 55;
constexpr size_t kMcpOuterEnvelopeReserveBytes = 128;
constexpr size_t kMaxEscapedMusicListJsonBytes =
    kMaxMqttPayloadBytes - kMcpToolTextWrapperBytes -
    kMcpOuterEnvelopeReserveBytes;
constexpr const char *kMusicDirPath = "/sdcard/Music";
constexpr const char *kMp3Extension = ".mp3";
constexpr const char *kFileProtocol = "file:/";
// Task-scoped limits for music scanning
constexpr int MAX_DEPTH = 10;
constexpr size_t kMp3ExtensionLength = 4;
constexpr int kMaxNumber = 999999;

// Chinese number mappings
std::map<std::string, int> CreateChineseDigitMap() {
  std::map<std::string, int> m;
  m["零"] = 0;
  m["〇"] = 0;
  m["一"] = 1;
  m["二"] = 2;
  m["三"] = 3;
  m["四"] = 4;
  m["五"] = 5;
  m["六"] = 6;
  m["七"] = 7;
  m["八"] = 8;
  m["九"] = 9;
  m["两"] = 2;
  m["壹"] = 1;
  m["贰"] = 2;
  m["叁"] = 3;
  m["肆"] = 4;
  m["伍"] = 5;
  m["陆"] = 6;
  m["柒"] = 7;
  m["捌"] = 8;
  m["玖"] = 9;
  return m;
}

std::map<std::string, int> CreateChineseUnitMap() {
  std::map<std::string, int> m;
  m["十"] = 10;
  m["拾"] = 10;
  m["百"] = 100;
  m["佰"] = 100;
  m["千"] = 1000;
  m["仟"] = 1000;
  m["万"] = 10000;
  m["萬"] = 10000;
  return m;
}
const std::map<std::string, int> kChineseDigits = CreateChineseDigitMap();
const std::map<std::string, int> kChineseUnits = CreateChineseUnitMap();

#if ENABLE_ROMAN_NUMERALS
std::map<std::string, int> CreateRomanNumeralMap() {
  std::map<std::string, int> m;
  m["Ⅰ"] = 1;
  m["Ⅱ"] = 2;
  m["Ⅲ"] = 3;
  m["Ⅳ"] = 4;
  m["Ⅴ"] = 5;
  m["Ⅵ"] = 6;
  m["Ⅶ"] = 7;
  m["Ⅷ"] = 8;
  m["Ⅸ"] = 9;
  m["Ⅹ"] = 10;
  m["Ⅺ"] = 11;
  m["Ⅻ"] = 12;
  m["XIII"] = 13;
  m["XIV"] = 14;
  m["XV"] = 15;
  m["XVI"] = 16;
  m["XVII"] = 17;
  m["XVIII"] = 18;
  m["XIX"] = 19;
  m["XX"] = 20;
  m["i"] = 1;
  m["ii"] = 2;
  m["iii"] = 3;
  m["iv"] = 4;
  m["v"] = 5;
  m["vi"] = 6;
  m["vii"] = 7;
  m["viii"] = 8;
  m["ix"] = 9;
  m["x"] = 10;
  return m;
}
const std::map<std::string, int> kRomanNumerals = CreateRomanNumeralMap();
#endif // ENABLE_ROMAN_NUMERALS

// Number type for sorting priority
enum NumberType {
  kArabic = 0, // Arabic numbers (1, 2, 3) - highest priority
#if ENABLE_ROMAN_NUMERALS
  kRoman = 1,   // Roman numerals (Ⅰ, Ⅱ, Ⅲ)
  kChinese = 2, // Chinese numbers (一, 二, 三)
  kNone = 3     // No number - lowest priority
#else
  kChinese = 1, // Chinese numbers (一, 二, 三)
  kNone = 2     // No number - lowest priority
#endif
};

// Sort key with type and value
struct SortKey {
  NumberType type;
  int value;
  std::string name;

  // Comparison operator
  bool operator<(const SortKey &other) const {
    if (type != other.type) {
      return type < other.type; // kArabic < kRoman < kChinese < kNone
    }
    if (value != other.value) {
      return value < other.value;
    }
    return name < other.name;
  }
};
// Extract Arabic number ONLY from the beginning of string
int ExtractArabicNumber(const std::string &str) {
  if (str.empty() || !isdigit(str[0])) {
    return -1; // Not starting with digit
  }

  // Parse the leading number
  size_t i = 0;
  while (i < str.length() && i < 10 && isdigit(str[i])) {
    i++;
  }

  try {
    int num = std::stoi(str.substr(0, i));
    if (num >= 0 && num <= kMaxNumber) {
      return num;
    }
  } catch (...) {
    // Parse failed
  }
  return -1;
}

// Parse Chinese number (e.g., "十一" -> 11, "二十三" -> 23)
int ParseChineseNumber(const std::string &str) {
  if (str.empty())
    return -1;

  std::vector<std::string> chars;
  // 将字符串分解为UTF-8字符
  for (size_t i = 0; i < str.length();) {
    if ((str[i] & 0x80) == 0) {
      chars.push_back(str.substr(i, 1));
      i++;
    } else if ((str[i] & 0xE0) == 0xC0) {
      chars.push_back(str.substr(i, 2));
      i += 2;
    } else if ((str[i] & 0xF0) == 0xE0) {
      chars.push_back(str.substr(i, 3));
      i += 3;
    } else {
      i++; // 跳过无效字符
    }
  }

  if (chars.empty())
    return -1;

  int result = 0;
  int section = 0;
  int number = 0;
  bool found = false;

  for (size_t i = 0; i < chars.size(); i++) {
    auto digit_it = kChineseDigits.find(chars[i]);
    if (digit_it != kChineseDigits.end()) {
      number = digit_it->second;
      found = true;
      continue;
    }

    auto unit_it = kChineseUnits.find(chars[i]);
    if (unit_it != kChineseUnits.end()) {
      int unit = unit_it->second;
      found = true;
      if (unit == 10000) { // 万
        section = (section + number) * unit;
        result += section;
        section = 0;
        number = 0;
      } else {
        if (number == 0) {
          number = 1;
        }
        section += number * unit;
        number = 0;
      }
    }
  }

  result += section + number;
  return found ? result : -1;
}

// Extract Chinese number ONLY from the beginning of string
int ExtractChineseNumber(const std::string &str) {
  if (str.empty()) {
    return -1;
  }

  // Check if starts with Chinese digit/unit (3-byte UTF-8)
  if (str.length() < 3 || (str[0] & 0xF0) != 0xE0) {
    return -1; // Not starting with 3-byte UTF-8 (likely not Chinese)
  }

  std::string first_char = str.substr(0, 3);
  if (kChineseDigits.find(first_char) == kChineseDigits.end() &&
      kChineseUnits.find(first_char) == kChineseUnits.end()) {
    return -1; // Not starting with Chinese number
  }

  // Extract continuous Chinese number characters
  std::string chinese_num_str;
  size_t i = 0;
  while (i + 2 < str.length() && (str[i] & 0xF0) == 0xE0) {
    std::string ch = str.substr(i, 3);
    if (kChineseDigits.find(ch) != kChineseDigits.end() ||
        kChineseUnits.find(ch) != kChineseUnits.end()) {
      chinese_num_str += ch;
      i += 3;
    } else {
      break;
    }
  }

  if (chinese_num_str.empty()) {
    return -1;
  }

  return ParseChineseNumber(chinese_num_str);
}

#if ENABLE_ROMAN_NUMERALS
// Extract Roman numeral ONLY from the beginning of string
int ExtractRomanNumber(const std::string &str) {
  // Use global map (consistent with Chinese digits/units)
  for (const auto &pair : kRomanNumerals) {
    if (str.find(pair.first) == 0) {
      return pair.second;
    }
  }
  return -1;
}
#endif // ENABLE_ROMAN_NUMERALS

// Extract sort key from filename with type
SortKey ExtractSortKey(const std::string &filename) {
  // Try Arabic number first (highest priority)
  int arabic_num = ExtractArabicNumber(filename);
  if (arabic_num >= 0) {
    return {kArabic, arabic_num, filename};
  }

#if ENABLE_ROMAN_NUMERALS
  // Try Roman numeral
  int roman_num = ExtractRomanNumber(filename);
  if (roman_num >= 0) {
    return {kRoman, roman_num, filename};
  }
#endif

  // Try Chinese number
  int chinese_num = ExtractChineseNumber(filename);
  if (chinese_num >= 0) {
    return {kChinese, chinese_num, filename};
  }

  // No number found
  return {kNone, kMaxNumber + 1, filename};
}
// Smart comparison for sorting
bool SmartCompare(const MusicFileInfo &a, const MusicFileInfo &b) {
  // 第一优先级：根目录优先于所有子目录
  bool a_is_root = a.folder.empty();
  bool b_is_root = b.folder.empty();
  if (a_is_root != b_is_root) {
    return a_is_root; // root comes first
  }

  // 两者都是根目录：按display_name的数字类型和值排序
  if (a_is_root && b_is_root) {
    auto key_a = ExtractSortKey(a.display_name);
    auto key_b = ExtractSortKey(b.display_name);
    return key_a < key_b;
  }

  // 两者都在子目录中：按目录名字母序
  if (a.folder != b.folder) {
    return a.folder < b.folder;
  }

  // 同一子目录内：按display_name的数字类型和值排序
  auto key_a = ExtractSortKey(a.display_name);
  auto key_b = ExtractSortKey(b.display_name);
  return key_a < key_b;
}

// Iterative directory scanner for music files
// Scans subdirectories up to MAX_DEPTH=10
// Returns: vector of MusicFileInfo with full_path, display_name, folder, mtime
static std::vector<MusicFileInfo>
ScanDirectoryRecursively(const char *base_path, int max_files) {
  std::vector<MusicFileInfo> music_list;
  if (base_path == nullptr || max_files <= 0) {
    ESP_LOGE(TAG, "Invalid parameters: base_path=%p, max_files=%d", base_path,
             max_files);
    return music_list;
  }

  // Use iterative approach with a stack to avoid recursion
  struct DirInfo {
    std::string path;
    int depth;
  };
  std::vector<DirInfo> dir_stack;
  dir_stack.push_back({std::string(base_path), 0});

  int directories_scanned = 0;

  while (!dir_stack.empty() && max_files > 0) {
    // Pop directory from stack
    DirInfo current = dir_stack.back();
    dir_stack.pop_back();

    // Check depth limit
    if (current.depth >= MAX_DEPTH) {
      ESP_LOGW(TAG, "Reached MAX_DEPTH=%d at %s", MAX_DEPTH,
               current.path.c_str());
      continue;
    }

    DIR *dir = opendir(current.path.c_str());
    if (dir == nullptr) {
      ESP_LOGW(TAG, "Failed to open directory: %s", current.path.c_str());
      continue;
    }

    directories_scanned++;
    struct dirent *entry;

    while ((entry = readdir(dir)) != nullptr && max_files > 0) {
      std::string name = entry->d_name;

      if (name == "." || name == ".." || name[0] == '.') {
        continue;
      }

      std::string full_path = current.path;
      if (full_path.back() != '/') {
        full_path += '/';
      }
      full_path += name;

      if (entry->d_type == DT_DIR) {
        dir_stack.push_back({full_path, current.depth + 1});
      } else if (entry->d_type == DT_REG && name.length() > kMp3ExtensionLength &&
                 name.substr(name.length() - kMp3ExtensionLength) == kMp3Extension) {
        struct stat file_stat;
        std::time_t mtime = 0;
        if (stat(full_path.c_str(), &file_stat) == 0) {
          mtime = file_stat.st_mtime;
        }

        std::string relative_path = full_path;
        if (relative_path.find(base_path) == 0) {
          relative_path = relative_path.substr(strlen(base_path));
          if (!relative_path.empty() && relative_path[0] == '/') {
            relative_path = relative_path.substr(1);
          }
        }

        std::string folder;
        size_t last_slash = relative_path.rfind('/');
        if (last_slash != std::string::npos) {
          folder = relative_path.substr(0, last_slash);
        }

        std::string display_name =
            name.substr(0, name.length() - kMp3ExtensionLength);

        std::string relative_path_no_ext = relative_path;
        if (relative_path_no_ext.length() > kMp3ExtensionLength &&
            relative_path_no_ext.substr(relative_path_no_ext.length() -
                                        kMp3ExtensionLength) ==
                kMp3Extension) {
          relative_path_no_ext = relative_path_no_ext.substr(
              0, relative_path_no_ext.length() - kMp3ExtensionLength);
        }

        MusicFileInfo info;
        info.full_path = relative_path_no_ext;
        info.display_name = display_name;
        info.folder = folder;
        info.mtime = mtime;
        music_list.push_back(info);

        max_files--;
      }
    }

    closedir(dir);
  }

  ESP_LOGI(TAG, "Scanned %zu files from %d directories", music_list.size(),
           directories_scanned);
  return music_list;
}
// JSON helper builders for MCP responses
static std::string BuildDisplayText(const MusicFileInfo &music) {
  if (!music.folder.empty()) {
    return music.folder + " - " + music.display_name;
  }
  return music.display_name;
}

static std::string EscapeJsonString(const std::string &s) {
  std::string out;
  out.reserve(s.size() + 16);
  for (char c : s) {
    switch (c) {
    case '"':
      out += "\\\"";
      break;
    case '\\':
      out += "\\\\";
      break;
    case '\b':
      out += "\\b";
      break;
    case '\f':
      out += "\\f";
      break;
    case '\n':
      out += "\\n";
      break;
    case '\r':
      out += "\\r";
      break;
    case '\t':
      out += "\\t";
      break;
    default:
      out += c;
      break;
    }
  }
  return out;
}

static std::string BuildMusicItemJson(const MusicFileInfo &music) {
  std::string json = "{";
  json += "\"path\":\"" + EscapeJsonString(music.full_path) + "\",";
  json +=
      "\"display_text\":\"" + EscapeJsonString(BuildDisplayText(music)) + "\",";
  json += "\"mtime\":" + std::to_string(music.mtime);
  json += "}";
  return json;
}

// Static helper function for building music list JSON
// Note: Currently unused, kept for reference/future use
/*
static std::string BuildMusicListJson(const std::vector<MusicFileInfo>& list) {
  std::string json = "[";
  for (size_t i = 0; i < list.size(); ++i) {
    if (i) json += ",";
    json += BuildMusicItemJson(list[i]);
  }
  json += "]";
  return json;
}
*/

} // namespace

void ZwMusicPlayer::pushToHistory(const std::string &music_name) {
  recent_history.push_back(music_name);
  if (recent_history.size() > max_history_size) {
    recent_history.pop_front();
  }
}

std::string ZwMusicPlayer::perceivedRandomSelect(
    const std::vector<MusicFileInfo> &music_list) {
  if (music_list.empty()) {
    return "";
  }

  if (music_list.size() == 1) {
    return music_list[0].display_name;
  }

  std::unordered_map<std::string, size_t> history_index;
  for (size_t i = 0; i < recent_history.size(); ++i) {
    history_index[recent_history[i]] = i;
  }

  std::vector<std::string> never_played;
  std::vector<std::pair<std::string, size_t>> recently_played;

  for (const auto &song : music_list) {
    auto it = history_index.find(song.display_name);
    if (it == history_index.end()) {
      never_played.push_back(song.display_name);
    } else {
      recently_played.push_back({song.display_name, it->second});
    }
  }

  if (!never_played.empty()) {
    std::uniform_int_distribution<size_t> dist(0, never_played.size() - 1);
    return never_played[dist(rng)];
  }

  std::sort(recently_played.begin(), recently_played.end(),
            [](const std::pair<std::string, size_t> &a,
               const std::pair<std::string, size_t> &b) {
              return a.second < b.second;
            });

  size_t keep_count = recent_history.size() * 2 / 3;
  while (recent_history.size() > keep_count) {
    recent_history.pop_front();
  }

  size_t selection_pool_size =
      std::min(recently_played.size(),
               std::max(static_cast<size_t>(1), recently_played.size() / 2));

  std::uniform_int_distribution<size_t> dist(0, selection_pool_size - 1);
  return recently_played[dist(rng)].first;
}

void ZwMusicPlayer::ForceIdle() {
  auto state = Application::GetInstance().GetDeviceState();
  if (state == kDeviceStateListening) {
    if (Application::GetInstance().GetProtocol()) {
      Application::GetInstance().GetProtocol()->CloseAudioChannel();
    }
  } else if (state == kDeviceStateSpeaking) {
    Application::GetInstance().AbortSpeaking(kAbortReasonNone);
  }

  // 等待播放进入 IDLE 状态 (500ms 超时)
  if (status_event_group_ != NULL) {
    EventBits_t bits = xEventGroupWaitBits(status_event_group_, (1 << 0),
                                           pdFALSE, pdTRUE, pdMS_TO_TICKS(500));
    if (bits & (1 << 0)) {
      ESP_LOGD(TAG, "Playback is idle");
    } else {
      ESP_LOGW(TAG, "ForceIdle timeout, playback may still be active");
      // 强制停止
      SendCommand(CMD_STOP, "", 0);
    }
  } else {
    // 事件组未创建，使用旧的轮询方式
    for (int i = 0; i < 10; i++) {
      vTaskDelay(pdMS_TO_TICKS(50));
      auto state = Application::GetInstance().GetDeviceState();
      if (state != kDeviceStateListening && state != kDeviceStateSpeaking) {
        return;
      }
    }
  }
}

bool ZwMusicPlayer::WaitUntilNotSpeaking(uint32_t timeout_ms) {
  int count = 0;
  while (Application::GetInstance().GetDeviceState() == kDeviceStateSpeaking) {
    vTaskDelay(pdMS_TO_TICKS(kSpeakingCheckIntervalMs));
    count++;
    if (timeout_ms != 0 && count > timeout_ms / kSpeakingCheckIntervalMs) {
      return false;
    }
  }
  return true;
}

void ZwMusicPlayer::UpdateMusicPathList() {
  // Build a fresh list outside the critical section to avoid holding the mutex
  // during filesystem IO.
  std::vector<MusicFileInfo> scanned_info =
      ScanDirectoryRecursively(kMusicDirPath, max_music_list_size);

  // Ensure deterministic order according to existing SmartCompare (which
  // operates on MusicFileInfo entries).
  std::sort(scanned_info.begin(), scanned_info.end(), SmartCompare);

  // Swap into the shared list under protection
  portENTER_CRITICAL(&music_mux_);
  music_list.swap(scanned_info);

  // Update current music and history size under mutex
  if (!music_list.empty()) {
    current_play_music = music_list[0].full_path;
  } else {
    current_play_music.clear();
  }
  max_history_size = music_list.size();
  portEXIT_CRITICAL(&music_mux_);

  // Log entries AFTER releasing mutex to avoid deadlock
  for (const auto &info : music_list) {
    ESP_LOGI(TAG, "music: %s", info.full_path.c_str());
  }
}

void ZwMusicPlayer::InitializeMusic() {
  ESP_LOGI(TAG, "Initializing music player");

  // 创建命令队列 (深度=10)
  playback_cmd_queue_ = xQueueCreate(10, sizeof(PlaybackCommandData));
  if (playback_cmd_queue_ == NULL) {
    ESP_LOGE(TAG, "Failed to create playback command queue");
    return;
  }

  // 创建状态事件组
  status_event_group_ = xEventGroupCreate();
  if (status_event_group_ == NULL) {
    ESP_LOGE(TAG, "Failed to create status event group");
    return;
  }

  // 创建持久播放任务 (只创建一次)
  BaseType_t ret = xTaskCreate(
      [](void *arg) {
        ZwMusicPlayer *self = static_cast<ZwMusicPlayer *>(arg);
        self->PlaybackTask();
      },
      "music_playback", 1024 * 3, this, 1, &playback_task_handle_);

  if (ret != pdPASS) {
    ESP_LOGE(TAG, "Failed to create playback task");
    return;
  }

  // 初始化 mp3_player
  mp3_player_init(
      [](uint8_t *data, int data_size, void *arg) {
        vb6824_audio_enable_output(true);
        vb6824_audio_write(data, data_size);
        return 0;
      },
      this);

  playback_state_ = PlaybackState::IDLE;
  ESP_LOGI(TAG, "Music player initialized");
}

void ZwMusicPlayer::PlaybackTask() {
  ESP_LOGI(TAG, "Music playback task started");

  PlaybackCommandData cmd_data;

  while (true) {
    // 等待命令 (永久等待)
    if (xQueueReceive(playback_cmd_queue_, &cmd_data, portMAX_DELAY) ==
        pdTRUE) {
      ESP_LOGI(TAG, "Received command: %d", cmd_data.cmd);

      switch (cmd_data.cmd) {
      case CMD_PLAY_NEXT: {
        int idx = FindCurrentMusicIndex();
        ESP_LOGI(TAG, "CMD_PLAY_NEXT: idx=%d, current='%s', list_size=%u", idx,
                 current_play_music.c_str(), music_list.size());
        if (idx < 0)
          idx = 0;
        int next_idx = (idx + 1) % music_list.size();
        current_play_music = music_list[next_idx].full_path;
        ESP_LOGI(TAG, "CMD_PLAY_NEXT: next_idx=%d, next_music='%s'", next_idx,
                 current_play_music.c_str());
        break;
      }
      case CMD_PLAY_PREV: {
        int idx = FindCurrentMusicIndex();
        ESP_LOGI(TAG, "CMD_PLAY_PREV: idx=%d, current='%s', list_size=%u", idx,
                 current_play_music.c_str(), music_list.size());
        if (idx < 0)
          idx = 0;
        int prev_idx = (idx - 1 + music_list.size()) % music_list.size();
        current_play_music = music_list[prev_idx].full_path;
        ESP_LOGI(TAG, "CMD_PLAY_PREV: prev_idx=%d, prev_music='%s'", prev_idx,
                 current_play_music.c_str());
        break;
      }
      case CMD_PLAY_RANDOM:
        current_play_music = perceivedRandomSelect(music_list);
        break;
      case CMD_PLAY_BY_NAME:
        ESP_LOGI(TAG,
                 "CMD_PLAY_BY_NAME: before assignment, music_name='%s', "
                 "current='%s'",
                 cmd_data.music_name, current_play_music.c_str());
        current_play_music = cmd_data.music_name;
        ESP_LOGI(TAG,
                 "CMD_PLAY_BY_NAME: after assignment, current_play_music='%s', "
                 "cmd_data.music_name='%s'",
                 current_play_music.c_str(), cmd_data.music_name);
        break;
      case CMD_PLAY_BY_INDEX:
        if (cmd_data.index < music_list.size()) {
          current_play_music = music_list[cmd_data.index].full_path;
        } else {
          ESP_LOGW(TAG, "Index out of range: %u", cmd_data.index);
        }
        break;

      case CMD_PAUSE:
        if (playback_state_ == PlaybackState::PLAYING) {
          playback_state_ = PlaybackState::PAUSED;
          mp3_player_pause();
          is_manually_paused_ = true;
          ESP_LOGI(TAG, "Paused: %s", current_play_music.c_str());
        } else {
          ESP_LOGW(TAG, "Cannot pause: current state = %d",
                   static_cast<int>(
                       playback_state_.load(std::memory_order_relaxed)));
        }
        break;

      case CMD_RESUME:
        if (playback_state_ == PlaybackState::PAUSED) {
          playback_state_ = PlaybackState::PLAYING;
          mp3_player_resume();
          is_manually_paused_ = false;
          ESP_LOGI(TAG, "Resumed: %s", current_play_music.c_str());
        } else {
          ESP_LOGW(TAG, "Cannot resume: current state = %d",
                   static_cast<int>(
                       playback_state_.load(std::memory_order_relaxed)));
        }
        break;

      case CMD_STOP:
        StopPlayback();
        break;

      case CMD_SHUTDOWN:
        ESP_LOGI(TAG, "Shutting down playback task");
        StopPlayback();
        vTaskDelete(NULL);
        return;
      }
      // 播放音乐的通用处理
      if (cmd_data.cmd >= CMD_PLAY_NEXT && cmd_data.cmd <= CMD_PLAY_BY_INDEX) {
        // 提前设置标志，防止在StopPlayback()和ProcessPlayCommand()之间等待时自动播放任务误触发
        is_starting_playback_ = true;
        // 先停止当前播放
        StopPlayback();

        // 构建文件路径 使用 full_path 字段
        std::string file_path = std::string(kFileProtocol) + kMusicDirPath +
                                "/" + current_play_music + kMp3Extension;

        // 等待设备空闲 (最多 20 秒)
        if (!WaitUntilNotSpeaking(kSpeakingWaitTimeoutMs)) {
          ESP_LOGW(TAG, "Timeout waiting for device to be idle");
          ForceIdle();
        } else if (Application::GetInstance().GetDeviceState() !=
                   DeviceState::kDeviceStateIdle) {
          ForceIdle();
        }

        // 开始播放
        ProcessPlayCommand(file_path);
      }
    }
  }
}

void ZwMusicPlayer::ProcessPlayCommand(const std::string &file_path) {
  is_starting_playback_ = true;
  playback_state_ = PlaybackState::STARTING;

  mp3_player_play(file_path.c_str(), false);

  playback_state_ = PlaybackState::PLAYING;
  pushToHistory(current_play_music);

  ESP_LOGI(TAG, "Playing: %s", current_play_music.c_str());

  // 清除 IDLE 事件位
  xEventGroupClearBits(status_event_group_, (1 << 0));

  // 播放开始后才清除标志，确保整个启动过程都被保护
  is_starting_playback_ = false;
}

void ZwMusicPlayer::StopPlayback() {
  if (mp3_player_is_playing() || mp3_player_is_paused()) {
    ESP_LOGI(TAG, "Stopping playback: %s", current_play_music.c_str());
    playback_state_ = PlaybackState::STOPPING;
    mp3_player_stop();
  }
  playback_state_ = PlaybackState::IDLE;
  is_manually_paused_ = false;
  is_starting_playback_ = false;

  // 设置 IDLE 事件位
  xEventGroupSetBits(status_event_group_, (1 << 0));
}

void ZwMusicPlayer::SendCommand(PlaybackCommand cmd, const std::string &name,
                                uint32_t index) {
  PlaybackCommandData cmd_data;
  cmd_data.cmd = cmd;
  cmd_data.index = index;
  strncpy(cmd_data.music_name, name.c_str(), sizeof(cmd_data.music_name) - 1);
  cmd_data.music_name[sizeof(cmd_data.music_name) - 1] = '\0';
  ESP_LOGI(TAG, "Sending command: %d, music_name: %s, index: %u", cmd,
           cmd_data.music_name, index);

  // 发送命令到队列 (100ms 超时)
  BaseType_t ret =
      xQueueSend(playback_cmd_queue_, &cmd_data, pdMS_TO_TICKS(100));
  if (ret != pdTRUE) {
    ESP_LOGW(TAG, "Failed to send command %d to playback task (queue full)",
             cmd);
  }
}

int ZwMusicPlayer::FindCurrentMusicIndex() {
  if (music_list.empty()) {
    return -1;
  }

  for (size_t i = 0; i < music_list.size(); ++i) {
    if (music_list[i].full_path == current_play_music) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

std::expected<void, std::string> ZwMusicPlayer::PlayPrev() {
  if (music_list.empty()) {
    ESP_LOGI(TAG, "music list is empty");
    return std::unexpected("music list is empty");
  }

  SendCommand(CMD_PLAY_PREV);
  return {};
}

std::expected<void, std::string> ZwMusicPlayer::PlayNext() {
  if (music_list.empty()) {
    ESP_LOGI(TAG, "music list is empty");
    return std::unexpected("music list is empty");
  }

  SendCommand(CMD_PLAY_NEXT);
  return {};
}

std::expected<void, std::string> ZwMusicPlayer::Pause() {
  SendCommand(CMD_PAUSE);
  return {};
}

std::expected<void, std::string> ZwMusicPlayer::Resume() {
  SendCommand(CMD_RESUME);
  return {};
}

std::expected<void, std::string> ZwMusicPlayer::PlayRandom() {
  if (music_list.empty()) {
    ESP_LOGI(TAG, "music list is empty");
    return std::unexpected("music list is empty");
  }
  SendCommand(CMD_PLAY_RANDOM);
  return {};
}

std::string &ZwMusicPlayer::GetCurrentMusic() { return current_play_music; }

std::expected<void, std::string>
ZwMusicPlayer::PlayByName(const std::string &music_name) {
  if (auto found = Find(music_name); found.has_value()) {
    std::string found_music = found.value();
    ESP_LOGI(TAG, "PlayByName: found_music=%s", found_music.c_str());
    SendCommand(CMD_PLAY_BY_NAME, found_music);
    return {};
  } else {
    return std::unexpected("music not found");
  }
}

std::expected<void, std::string> ZwMusicPlayer::PlayByIndex(uint32_t index) {
  if (index >= music_list.size()) {
    return std::unexpected("index out of range");
  }
  SendCommand(CMD_PLAY_BY_INDEX, "", index);
  return {};
}

std::expected<std::string, std::string>
ZwMusicPlayer::Find(const std::string &music_name) {
  if (music_list.empty()) {
    ESP_LOGI(TAG, "Find(): music_list is empty");
    return std::unexpected("music not found");
  }

  // Tier 1: Exact match on full_path
  for (const auto &music : music_list) {
    if (music.full_path == music_name) {
      ESP_LOGI(TAG, "Find(): Tier 1 exact match (full_path): %s",
               music.full_path.c_str());
      return music.full_path;
    }
  }
  ESP_LOGI(TAG, "Find(): Tier 1 no match for '%s'", music_name.c_str());

  // Tier 2: Exact match on display_name (handle duplicates)
  std::vector<const MusicFileInfo *> display_matches;
  for (const auto &music : music_list) {
    if (music.display_name == music_name) {
      display_matches.push_back(&music);
    }
  }
  if (!display_matches.empty()) {
    if (display_matches.size() == 1) {
      ESP_LOGI(TAG, "Find(): Tier 2 exact match (display_name): %s -> %s",
               music_name.c_str(), display_matches[0]->full_path.c_str());
      return display_matches[0]->full_path;
    }
    // Multiple matches: prioritize root folder (empty folder string), then
    // alphabetical by folder
    auto best_match =
        *std::min_element(display_matches.begin(), display_matches.end(),
                          [](const MusicFileInfo *a, const MusicFileInfo *b) {
                            // Empty folder (root) comes first
                            if (a->folder.empty() && !b->folder.empty())
                              return true;
                            if (!a->folder.empty() && b->folder.empty())
                              return false;
                            // Both empty or both non-empty: sort by folder name
                            // alphabetically
                            return a->folder < b->folder;
                          });
    ESP_LOGI(TAG,
             "Find(): Tier 2 resolved duplicate (display_name): %s -> %s "
             "(folder: %s)",
             music_name.c_str(), best_match->full_path.c_str(),
             best_match->folder.empty() ? "[root]"
                                        : best_match->folder.c_str());
    return best_match->full_path;
  }
  ESP_LOGI(TAG, "Find(): Tier 2 no match for '%s'", music_name.c_str());

  // Tier 3: Fuzzy match using getBestMatchMusic
  // Build candidates vector (display_name and "folder - display_name")
  std::vector<std::string> candidates;
  std::unordered_map<std::string, std::string> candidate_to_fullpath;
  for (const auto &music : music_list) {
    // Add display_name as candidate
    candidates.push_back(music.display_name);
    candidate_to_fullpath[music.display_name] = music.full_path;

    // Add "folder - display_name" as candidate (if folder is not empty)
    if (!music.folder.empty()) {
      std::string folder_display = music.folder + " - " + music.display_name;
      candidates.push_back(folder_display);
      candidate_to_fullpath[folder_display] = music.full_path;
    }
  }

  std::string best_match = getBestMatchMusic(candidates, music_name);
  if (!best_match.empty()) {
    // Map back from candidate to full_path
    auto it = candidate_to_fullpath.find(best_match);
    if (it != candidate_to_fullpath.end()) {
      ESP_LOGI(TAG, "Find(): Tier 3 fuzzy match: '%s' -> '%s' -> %s",
               music_name.c_str(), best_match.c_str(), it->second.c_str());
      return it->second;
    }
  }
  ESP_LOGI(TAG, "Find(): Tier 3 no match for '%s'", music_name.c_str());

  return std::unexpected("music not found");
}

std::expected<void, std::string> ZwMusicPlayer::StartAutoPlayTask() {
  if (music_auto_play_task_running || music_auto_play_task_handle != nullptr) {
    return std::unexpected("music auto play task already running");
  }
  music_auto_play_task_running = true;
  music_auto_play_task_handle = nullptr;
  xTaskCreate(
      [](void *arg) {
        ZwMusicPlayer *player = static_cast<ZwMusicPlayer *>(arg);
        bool wait_switch_music = false;
        int wait_for_start_counter = 0;
        constexpr int kMaxWaitForStart = 5;
        while (player->music_auto_play_task_running &&
               player->music_auto_play_task_handle != nullptr &&
               player->play_mode != ZwMusicPlayerPlayMode::kPlayModeNone &&
               !player->music_list.empty()) {
          if (mp3_player_is_playing() == false && !mp3_player_is_paused() &&
              !player->is_manually_paused_ && !wait_switch_music &&
              !player->is_starting_playback_) {
            ESP_LOGI(TAG, "Auto play next music (mode=%d)",
                     static_cast<int>(player->play_mode));
            if (player->play_mode == ZwMusicPlayerPlayMode::kPlayModeRandom) {
              player->PlayRandom();
            } else if (player->play_mode ==
                       ZwMusicPlayerPlayMode::kPlayModeSingleLoop) {
              player->PlayByName(player->current_play_music);
            } else {
              player->PlayNext();
            }
            wait_switch_music = true;
            wait_for_start_counter = 0;
          }

          if (wait_switch_music) {
            if (mp3_player_is_playing()) {
              wait_switch_music = false;
              wait_for_start_counter = 0;
            } else {
              wait_for_start_counter++;
              if (wait_for_start_counter >= kMaxWaitForStart) {
                ESP_LOGW(TAG,
                         "Timeout waiting for playback to start, will retry");
                wait_switch_music = false;
                wait_for_start_counter = 0;
              }
            }
          }
          vTaskDelay(pdMS_TO_TICKS(1000));
        }
        player->music_auto_play_task_running = false;
        player->music_auto_play_task_handle = nullptr;
        player->play_mode = ZwMusicPlayerPlayMode::kPlayModeNone;
        ESP_LOGI(TAG, "music auto play task stopped");
        vTaskDelete(NULL);
      },
      "music_auto_play_task", 4096, this, 1, &music_auto_play_task_handle);
  return {};
}

bool ZwMusicPlayer::IsAutoPlayTaskRunning() {
  return music_auto_play_task_running &&
         music_auto_play_task_handle != nullptr &&
         play_mode != ZwMusicPlayerPlayMode::kPlayModeNone;
}

void ZwMusicPlayer::StopAutoPlayTask() {
  music_auto_play_task_running = false;
  music_auto_play_task_handle = nullptr;
  play_mode = ZwMusicPlayerPlayMode::kPlayModeNone;
}

std::expected<void, std::string>
ZwMusicPlayer::SetPlayMode(ZwMusicPlayerPlayMode mode) {
  play_mode = mode;
  return {};
}

ZwMusicPlayerPlayMode ZwMusicPlayer::GetPlayMode() { return play_mode; }

void ZwMusicPlayer::InitializeMcp() {
  McpServer::GetInstance().AddTool(
      "music_player.manage",
      "管理本地音乐，优先于 search_music。action 必填：play_by_name（需 music_name）、"
      "play_random、play_by_index（需 index）、play_next、play_previous、resume、list、query。"
      "query 的 info 可为 all/status/current_music；list 支持 offset 和 limit。未明确在线时优先本地；"
      "仅本地无结果或明确要求在线时使用在线音乐。每次播放均重新执行。",
      PropertyList({
          Property("action", kPropertyTypeString, std::string("")),
          Property("music_name", kPropertyTypeString, std::string("")),
          Property("index", kPropertyTypeInteger, 0, 0, INT32_MAX),
          Property("info", kPropertyTypeString, std::string("all")),
          Property("offset", kPropertyTypeInteger, 0, 0, INT32_MAX),
          Property("limit", kPropertyTypeInteger, static_cast<int>(kMaxMusicListDisplay), 1, static_cast<int>(kMaxMusicListDisplay))
      }),
      [this](const PropertyList &properties) -> ReturnValue {
        auto action = properties["action"].value<std::string>();

        auto disable_auto_play = [this]() {
          if (GetPlayMode() != ZwMusicPlayerPlayMode::kPlayModeNone) {
            SetPlayMode(ZwMusicPlayerPlayMode::kPlayModeNone);
          }
        };

        // List music
        if (action == "list") {
          if (music_list.empty()) {
            return ReturnValue("{\"success\":false,\"message\":\"music list is empty\"}");
          }
          int offset = properties["offset"].value<int>();
          int limit = properties["limit"].value<int>();
          size_t total = music_list.size();
          size_t start = std::min(static_cast<size_t>(offset), total);
          size_t requested_end = std::min(start + static_cast<size_t>(limit), total);

          auto json_escape = [](const std::string &s) -> std::string {
            std::string out;
            for (char c : s) {
              switch (c) {
              case '"': out += "\\\""; break;
              case '\\': out += "\\\\"; break;
              case '\b': out += "\\b"; break;
              case '\f': out += "\\f"; break;
              case '\n': out += "\\n"; break;
              case '\r': out += "\\r"; break;
              case '\t': out += "\\t"; break;
              default:
                if (static_cast<unsigned char>(c) < 0x20) {
                  char buf[7];
                  snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                  out += buf;
                } else {
                  out += c;
                }
              }
            }
            return out;
          };

          std::vector<std::string> music_items;
          auto build_list_json = [&](size_t returned_end) {
            bool has_more = returned_end < total;
            int next_offset = has_more ? static_cast<int>(returned_end) : -1;
            std::string json = std::string("{\"success\":true,\"total\":") +
                               std::to_string(total);
            json += std::string(",\"offset\":") + std::to_string(offset);
            json += std::string(",\"limit\":") + std::to_string(limit);
            json += std::string(",\"next_offset\":") + std::to_string(next_offset);
            json += std::string(",\"has_more\":") + (has_more ? "true" : "false");
            json += ",\"music_list\":[";
            for (size_t i = 0; i < music_items.size(); ++i) {
              if (i > 0) json += ",";
              json += music_items[i];
            }
            json += "]}";
            return json;
          };
          auto fits_mqtt_payload = [&](const std::string &list_json) {
            return json_escape(list_json).size() <=
                   kMaxEscapedMusicListJsonBytes;
          };

          for (size_t i = start; i < requested_end; ++i) {
            std::string item;
            const auto &m = music_list[i];
            if (m.folder.empty()) {
              item = std::string("{\"name\":\"") + json_escape(m.display_name) + "\"}";
            } else {
              item = std::string("{\"name\":\"") + json_escape(m.display_name) +
                     "\",\"folder\":\"" + json_escape(m.folder) + "\"}";
            }

            music_items.push_back(std::move(item));
            if (!fits_mqtt_payload(build_list_json(i + 1))) {
              if (music_items.size() == 1) {
                // A pathological filename must not make this page repeat
                // forever. The caller can still select the item by index.
                music_items.back() = "{\"index\":" + std::to_string(i) +
                                     ",\"truncated\":true}";
                if (fits_mqtt_payload(build_list_json(i + 1))) {
                  continue;
                }
              }
              music_items.pop_back();
              break;
            }
          }

          size_t end = start + music_items.size();
          std::string json = build_list_json(end);
          if (end < requested_end) {
            ESP_LOGW(TAG, "Music list response limited to %u bytes (%u items)",
                     static_cast<unsigned>(kMaxMqttPayloadBytes),
                     static_cast<unsigned>(music_items.size()));
          }
          return json;

        // Control playback
        } else if (action == "play_by_name") {
          auto music_name = properties["music_name"].value<std::string>();
          auto found = Find(music_name);
          if (found.has_value()) {
            disable_auto_play();
            PlayByName(found.value());
            return R"({"success":true,"action":"play_by_name","music_name":")" + found.value() + R"("})";
          }
          return R"({"success":false,"action":"play_by_name","message":"music not found"})";

        } else if (action == "play_by_index") {
          auto index = properties["index"].value<int>();
          if (index < 0 || index >= static_cast<int>(music_list.size())) {
            return R"({"success":false,"action":"play_by_index","message":"index out of range"})";
          }
          disable_auto_play();
          auto ret = PlayByIndex(index);
          if (ret.has_value()) {
            return R"({"success":true,"action":"play_by_index","music_name":")" +
                   music_list[index].display_name + R"("})";
          }
          return R"({"success":false,"action":"play_by_index","message":"playback failed"})";

        } else if (action == "play_next") {
          disable_auto_play();
          auto ret = PlayNext();
          if (ret.has_value()) {
            int idx = FindCurrentMusicIndex();
            if (idx < 0) idx = 0;
            int next_idx = (idx + 1) % music_list.size();
            return R"({"success":true,"action":"play_next","music_name":")" +
                   music_list[next_idx].display_name + R"("})";
          }
          return R"({"success":false,"action":"play_next","message":")" + ret.error() + R"("})";

        } else if (action == "play_previous") {
          disable_auto_play();
          auto ret = PlayPrev();
          if (ret.has_value()) {
            int idx = FindCurrentMusicIndex();
            if (idx < 0) idx = 0;
            int prev_idx = (idx - 1 + music_list.size()) % music_list.size();
            return R"({"success":true,"action":"play_previous","music_name":")" +
                   music_list[prev_idx].display_name + R"("})";
          }
          return R"({"success":false,"action":"play_previous","message":")" + ret.error() + R"("})";

        } else if (action == "play_random") {
          if (music_list.empty()) {
            return R"({"success":false,"action":"play_random","message":"music list is empty"})";
          }
          auto select_music = perceivedRandomSelect(music_list);
          disable_auto_play();
          auto ret = PlayByName(select_music);
          if (ret.has_value()) {
            return R"({"success":true,"action":"play_random","music_name":")" + select_music + R"("})";
          }
          return R"({"success":false,"action":"play_random","message":")" + ret.error() + R"("})";

        } else if (action == "resume") {
          if (!mp3_player_is_paused()) {
            return R"({"success":false,"action":"resume","message":"no music to resume"})";
          }
          disable_auto_play();
          Resume();
          return R"({"success":true,"action":"resume"})";

        // Query status
        } else if (action == "query") {
          auto info = properties["info"].value<std::string>();
          if (info == "all" || info.empty()) {
            std::string status = "idle";
            if (mp3_player_is_playing()) {
              status = "playing";
            } else if (mp3_player_is_paused()) {
              status = "paused";
            }
            std::string current = current_play_music.empty() ? "" : current_play_music;
            return R"({"success":true,"status":")" + status + R"(","current_music":")" + current + R"("})";
          } else if (info == "status") {
            std::string status = "idle";
            if (mp3_player_is_playing()) {
              status = "playing";
            } else if (mp3_player_is_paused()) {
              status = "paused";
            }
            return R"({"success":true,"status":")" + status + R"("})";
          } else if (info == "current_music") {
            if (current_play_music.empty()) {
              return R"({"success":true,"current_music":""})";
            }
            return R"({"success":true,"current_music":")" + current_play_music + R"("})";
          } else {
            return R"({"success":false,"error":"invalid info parameter"})";
          }

        } else {
          return R"({"success":false,"message":"invalid action. Valid actions: list, play_by_name, play_by_index, play_next, play_previous, play_random, resume, query"})";
        }
      });
}

const std::string &ZwMusicPlayer::GetMusicNameByIndex(uint32_t index) {
  if (index >= music_list.size()) {
    static const std::string empty;
    return empty;
  }
  return music_list[index].display_name;
}
