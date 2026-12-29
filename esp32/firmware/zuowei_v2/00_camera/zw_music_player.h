#ifndef __MUSIC_PLAYER_HPP__
#define __MUSIC_PLAYER_HPP__
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include <atomic>
#include <deque>
#include <expected>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>
#include <ctime>

struct MusicFileInfo {
  std::string full_path;
  std::string display_name;
  std::string folder;
  std::time_t mtime;
};

enum class ZwMusicPlayerPlayMode {
  kPlayModeNone, // 不自动播放，会关闭自动播放任务
  kPlayModeOrderLoop,
  kPlayModeSingleLoop,
  kPlayModeRandom,
};

class ZwMusicPlayer {
private:
  std::vector<MusicFileInfo> music_list;
  std::string current_play_music = ""; // stores full_path of current music (for now)
  portMUX_TYPE music_mux_ = portMUX_INITIALIZER_UNLOCKED;
  const size_t max_music_list_size = 10000;
  // 历史记录
  std::deque<std::string> recent_history;
  // 最长历史记录(默认是20,在调用更新音乐列表时会更新成实际长度)
  size_t max_history_size = 20;
  // 随机播放用的随机数生成器
  std::mt19937 rng;
  TaskHandle_t music_auto_play_task_handle = NULL;
  bool music_auto_play_task_running = false;
  ZwMusicPlayerPlayMode play_mode = ZwMusicPlayerPlayMode::kPlayModeNone;
  bool is_manually_paused_ = false;  // 手动暂停标志，区分手动暂停和自动停止
  bool is_starting_playback_ = false;  // 正在开始播放的标志，防止自动播放任务误触发
  bool is_manual_switch_ = false;  // 手动切换标志，区分手动切换上一首/下一首和自然播放结束

  // 播放命令枚举
  typedef enum {
    CMD_PLAY_NEXT,
    CMD_PLAY_PREV,
    CMD_PLAY_RANDOM,
    CMD_PLAY_BY_NAME,
    CMD_PLAY_BY_INDEX,
    CMD_PAUSE,
    CMD_RESUME,
    CMD_STOP,
    CMD_SHUTDOWN,
  } PlaybackCommand;

  // 播放命令数据结构
  struct PlaybackCommandData {
    PlaybackCommand cmd;
    char music_name[256];
    uint32_t index;
  };

  // 命令队列和任务句柄
  QueueHandle_t playback_cmd_queue_;
  TaskHandle_t playback_task_handle_;
  EventGroupHandle_t status_event_group_;

  // 播放状态机
  enum class PlaybackState {
    IDLE,
    STARTING,
    PLAYING,
    PAUSED,
    STOPPING,
  };
  std::atomic<PlaybackState> playback_state_;

  void ForceIdle();
  bool WaitUntilNotSpeaking(uint32_t timeout_ms);
  std::string perceivedRandomSelect(const std::vector<MusicFileInfo> &music_list);
  void pushToHistory(const std::string &music_name);
  int FindCurrentMusicIndex();
  void PlaybackTask();
  void SendCommand(PlaybackCommand cmd, const std::string &name = "", uint32_t index = 0);
  void StopPlayback();
  void ProcessPlayCommand(const std::string &file_path);
  // 禁止外部构造
  ZwMusicPlayer() { rng.seed(esp_random()); }
  // 禁止外部析构
  ~ZwMusicPlayer() {}
  // 禁止外部拷贝构造
  ZwMusicPlayer(const ZwMusicPlayer &single) = delete;
  // 禁止外部赋值操作
  const ZwMusicPlayer &operator=(const ZwMusicPlayer &single) = delete;

public:
  static ZwMusicPlayer &GetInstance() {
    static ZwMusicPlayer music_player;
    return music_player;
  }
  void InitializeMusic();
  void InitializeMcp();
  std::string &GetCurrentMusic();
  void UpdateMusicPathList();
  std::expected<void, std::string> PlayPrev();
  std::expected<void, std::string> PlayNext();
  std::expected<void, std::string> Pause();
  std::expected<void, std::string> Resume();
  std::expected<void, std::string> PlayRandom();
  std::expected<void, std::string> PlayByName(const std::string &music_name);
  std::expected<void, std::string> PlayByIndex(uint32_t index);
  std::expected<std::string, std::string> Find(const std::string &music_name);

  const std::string &GetMusicNameByIndex(uint32_t index);
  uint32_t GetMusicListCount() { return music_list.size(); }
  uint32_t GetCurrentMusicIndex() { return FindCurrentMusicIndex(); }

  std::expected<void, std::string> StartAutoPlayTask();
  bool IsAutoPlayTaskRunning();
  void StopAutoPlayTask();

  std::expected<void, std::string> SetPlayMode(ZwMusicPlayerPlayMode mode);
  ZwMusicPlayerPlayMode GetPlayMode();
};

#endif
