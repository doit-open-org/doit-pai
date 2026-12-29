#include "app/system.h"
#include "app/page/ai_chat_floating/ai_chat_floating.h"
#include "app/page/ai_chat_text/ai_chat_text.h"
#include "app/page/page.h"
#include "app/resource/resource_pool.h"
#include "app/utils/page_manager/inc/page_config.h"
#include "font_emoji.h"
#include "lvgl.h"
#include <src/core/lv_obj_pos.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_types.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef ESP_PLATFORM
extern bool ml307_gnss_start(void) __attribute__((weak));
extern bool ml307_gnss_stop(void) __attribute__((weak));
extern bool ml307_gnss_refresh(void) __attribute__((weak));
extern bool ml307_gnss_get_status(gnss_status_t *status)
    __attribute__((weak));
extern bool ml307_gnss_monitor_start(void) __attribute__((weak));
extern bool ml307_gnss_monitor_stop(void) __attribute__((weak));
extern bool ml307_gnss_is_supported(void) __attribute__((weak));
extern bool ml307_lbs_configure(int method, const char *provider_key,
                                const char *sign_key, bool sign_enabled,
                                bool use_nearby_cells) __attribute__((weak));
extern bool ml307_lbs_refresh(void) __attribute__((weak));
extern bool ml307_lbs_get_status(lbs_status_t *status) __attribute__((weak));
#endif

static void get_desktop_gnss_status(gnss_status_t *status) {
  static unsigned int update_count;
  memset(status, 0, sizeof(*status));
  status->supported = true;
  status->enabled = true;
  status->has_fix = true;
  status->fix_type = 3;
  status->satellites = 12;
  status->visible_satellites = 18;
  status->differential_type = 1;
  status->latitude = 31.230416;
  status->longitude = 121.473701;
  status->altitude_m = 8.2;
  status->speed_kmh = 0.0;
  status->speed_knots = 0.0;
  status->course_deg = 0.0;
  status->hdop = 0.7;
  status->vdop = 1.0;
  status->pdop = 1.2;
  status->update_count = ++update_count;
  snprintf(status->utc_time, sizeof(status->utc_time), "120000.000");
  snprintf(status->utc_date, sizeof(status->utc_date), "100826");
  snprintf(status->last_nmea, sizeof(status->last_nmea),
           "$GNGGA,120000.000,3113.8250,N,12128.4221,E,1,12,0.7,8.2,M,0.0,M,,*00");
}

// 将静态结构体移到文件外部，使其成为全局静态变量
static struct {
  const char *key;
  int value;
} int_preferences[10] = {{NULL, 0}};

static struct {
  const char *key;
  char value[256];
} str_preferences[10] = {{NULL, ""}};

static struct {
  const char *key;
  bool value;
} bool_preferences[10] = {{NULL, false}};

// 获取设备类型
system_device_type_t system_get_device_type() {
  return SYSTEM_DEVICE_TYPE_CAM_1;
}

// 数据持久化, 获取preference的int值
int system_get_preference_int(const char *key, int default_value) {
  // 检查键名称长度 - 缓存长度避免重复计算
  size_t key_len = (key != NULL) ? strlen(key) : 0;
  if (key == NULL || key_len > 15) {
    if (key != NULL) {
      printf("Error: Key name '%s' exceeds 15 characters limit\n", key);
    }
    return default_value;
  }

  // 模拟数据持久化，使用全局变量存储键值对
  // 在实际实现中可以使用哈希表或其他数据结构

  for (int i = 0; i < 10; i++) {
    if (int_preferences[i].key && strcmp(int_preferences[i].key, key) == 0) {
      return int_preferences[i].value;
    }
    if (int_preferences[i].key == NULL) {
      break;
    }
  }
  return default_value;
}

// 数据持久化, 设置preference的int值
int system_set_preference_int(const char *key, int value) {
  // 检查键名称长度 - 缓存长度避免重复计算
  size_t key_len = (key != NULL) ? strlen(key) : 0;
  if (key == NULL || key_len > 15) {
    if (key != NULL) {
      printf("Error: Key name '%s' exceeds 15 characters limit\n", key);
    }
    return -1;
  }

  for (int i = 0; i < 10; i++) {
    if (int_preferences[i].key && strcmp(int_preferences[i].key, key) == 0) {
      int_preferences[i].value = value;
      return 0;
    }
    if (int_preferences[i].key == NULL) {
      int_preferences[i].key = key;
      int_preferences[i].value = value;
      return 0;
    }
  }
  return -1; // 存储空间不足
}

// 数据持久化, 获取preference的字符串
const char *system_get_preference_str(const char *key,
                                       const char *default_value) {
  // 检查键名称长度 - 缓存长度避免重复计算
  size_t key_len = (key != NULL) ? strlen(key) : 0;
  if (key == NULL || key_len > 15) {
    if (key != NULL) {
      printf("Error: Key name '%s' exceeds 15 characters limit\n", key);
    }
    return default_value;
  }

  for (int i = 0; i < 10; i++) {
    if (str_preferences[i].key && strcmp(str_preferences[i].key, key) == 0) {
      return str_preferences[i].value;
    }
    if (str_preferences[i].key == NULL) {
      break;
    }
  }
  return default_value;
}

// 数据持久化, 设置preference的字符串
int system_set_preference_str(const char *key, const char *value) {
  // 检查键名称长度 - 缓存长度避免重复计算
  size_t key_len = (key != NULL) ? strlen(key) : 0;
  if (key == NULL || key_len > 15) {
    if (key != NULL) {
      printf("Error: Key name '%s' exceeds 15 characters limit\n", key);
    }
    return -1;
  }

  for (int i = 0; i < 10; i++) {
    if (str_preferences[i].key && strcmp(str_preferences[i].key, key) == 0) {
      strncpy(str_preferences[i].value, value,
              sizeof(str_preferences[i].value) - 1);
      str_preferences[i].value[sizeof(str_preferences[i].value) - 1] = '\0';
      return 0;
    }
    if (str_preferences[i].key == NULL) {
      str_preferences[i].key = key;
      strncpy(str_preferences[i].value, value,
              sizeof(str_preferences[i].value) - 1);
      str_preferences[i].value[sizeof(str_preferences[i].value) - 1] = '\0';
      return 0;
    }
  }
  return -1; // 存储空间不足
}

// 数据持久化, 获取preference的bool值
bool system_get_preference_bool(const char *key, bool default_value) {
  // 检查键名称长度 - 缓存长度避免重复计算
  size_t key_len = (key != NULL) ? strlen(key) : 0;
  if (key == NULL || key_len > 15) {
    if (key != NULL) {
      printf("Error: Key name '%s' exceeds 15 characters limit\n", key);
    }
    return default_value;
  }

  for (int i = 0; i < 10; i++) {
    if (bool_preferences[i].key && strcmp(bool_preferences[i].key, key) == 0) {
      return bool_preferences[i].value;
    }
    if (bool_preferences[i].key == NULL) {
      break;
    }
  }
  return default_value;
}

// 数据持久化, 设置preference的bool值
int system_set_preference_bool(const char *key, bool value) {
  // 检查键名称长度 - 缓存长度避免重复计算
  size_t key_len = (key != NULL) ? strlen(key) : 0;
  if (key == NULL || key_len > 15) {
    if (key != NULL) {
      printf("Error: Key name '%s' exceeds 15 characters limit\n", key);
    }
    return -1;
  }

  for (int i = 0; i < 10; i++) {
    if (bool_preferences[i].key && strcmp(bool_preferences[i].key, key) == 0) {
      bool_preferences[i].value = value;
      return 0;
    }
    if (bool_preferences[i].key == NULL) {
      bool_preferences[i].key = key;
      bool_preferences[i].value = value;
      return 0;
    }
  }
  return -1; // 存储空间不足
}

// 重启系统
void system_reboot() { PM_LOG_INFO("Reboot system"); }

// 获取wifi开/关状态
bool system_get_wifi_onoff() { return false; }

// 获取wifi强度等级,0,1,2,3共4个等级，其中0代表未连接
int system_get_wifi_signal_level() { return 3; }

// 是否支持4g，如果为false，则只支持wifi
bool system_is_4g_supported() { return false; }

// 获取4g开关状态
bool system_get_4g_onoff() { return true; }

// 获取4g信号强度等级,0,1,2,3共4个等级，-1代表关，4代表满
int system_get_4g_signal_level() { return 3; }

bool system_gnss_start() {
#ifdef ESP_PLATFORM
  if (ml307_gnss_start) {
    return ml307_gnss_start();
  }
#endif
  return true;
}

bool system_gnss_stop() {
#ifdef ESP_PLATFORM
  if (ml307_gnss_stop) {
    return ml307_gnss_stop();
  }
#endif
  return true;
}

bool system_gnss_monitor_start() {
#ifdef ESP_PLATFORM
  if (ml307_gnss_monitor_start) {
    return ml307_gnss_monitor_start();
  }
#endif
  return true;
}

bool system_gnss_monitor_stop() {
#ifdef ESP_PLATFORM
  if (ml307_gnss_monitor_stop) {
    return ml307_gnss_monitor_stop();
  }
#endif
  return true;
}

bool system_gnss_is_supported() {
#ifdef ESP_PLATFORM
  if (ml307_gnss_is_supported) {
    return ml307_gnss_is_supported();
  }
  return false;
#else
  return true;
#endif
}

bool system_gnss_refresh() {
#ifdef ESP_PLATFORM
  if (ml307_gnss_refresh) {
    return ml307_gnss_refresh();
  }
#endif
  return true;
}

bool system_gnss_get_status(gnss_status_t *status) {
  if (status == NULL) {
    return false;
  }
#ifdef ESP_PLATFORM
  if (ml307_gnss_get_status) {
    return ml307_gnss_get_status(status);
  }
#endif
  get_desktop_gnss_status(status);
  return true;
}

bool system_lbs_configure(int method, const char *api_key, const char *sign_key,
                          bool sign_enabled, bool use_nearby_cells) {
#ifdef ESP_PLATFORM
  if (ml307_lbs_configure) {
    return ml307_lbs_configure(method, api_key, sign_key, sign_enabled,
                               use_nearby_cells);
  }
#endif
  (void)method;
  (void)api_key;
  (void)sign_key;
  (void)sign_enabled;
  (void)use_nearby_cells;
  return true;
}

bool system_lbs_refresh() {
#ifdef ESP_PLATFORM
  if (ml307_lbs_refresh) {
    return ml307_lbs_refresh();
  }
#endif
  return true;
}

bool system_lbs_get_status(lbs_status_t *status) {
  if (status == NULL) {
    return false;
  }
#ifdef ESP_PLATFORM
  if (ml307_lbs_get_status) {
    return ml307_lbs_get_status(status);
  }
#endif
  memset(status, 0, sizeof(*status));
  status->supported = true;
  status->has_fix = true;
  status->method = 40;
  status->status = 100;
  status->longitude = 121.473701;
  status->latitude = 31.230416;
  status->radius_m = 550;
  snprintf(status->description, sizeof(status->description), "LBS simulation");
  return true;
}

// 获取bluetooth开关状态
bool system_get_bluetooth_onoff() { return true; }

// 获取bluetooth连接状态，1代表已连接，0代表未连接，-1代表连接中
int system_get_bluetooth_status() { return 0; }

static struct tm _get_current_time() {
  time_t rawtime;
  struct tm timeinfo;
  time(&rawtime);
#ifndef _WIN32
  localtime_r(&rawtime, &timeinfo);
#else
  localtime_s(&timeinfo, &rawtime);
#endif
  return timeinfo;
}

// 获取当前24小时系统时间（小时）
int system_get_time_hour() {
  struct tm time_info = _get_current_time();
  return time_info.tm_hour;
}

// 获取当前24小时系统时间（分钟）
int system_get_time_minute() {
  struct tm time_info = _get_current_time();
  return time_info.tm_min;
}

// 获取是否以连接/配对
bool system_get_is_connected() { return true; }

// 恢复出厂设置
bool system_factory_reset() { page_pop_until("startup"); return true; }

// 蜂鸣器开始响
void system_beep_start() { printf("system beep started\n"); }

// 蜂鸣器关闭
void system_beep_stop() { printf("system beep stopped\n"); }

// 获取当前温度（摄氏度）
float system_get_current_temp_celsius() {
  // 模拟获取当前温度
  // 实际应用中可以通过传感器获取温度
  return 25.0; // 假设当前温度为25摄氏度
}

// 是否有电池
bool system_has_battery() { return true; }

// 是否正在充电
bool system_is_charging() { return false; }

// 获取电量，0到100
int system_get_battery_level() { return 100; }

// 获取32大小的emoji字体
const lv_font_t *system_get_emoji_font_32() { return font_emoji_32_init(); }

// 获取64大小的emoji字体
const lv_font_t *system_get_emoji_font_64() { return font_emoji_64_init(); }

LV_FONT_DECLARE(font_puhui_20_4_new);
LV_FONT_DECLARE(font_awesome_20_2);
LV_FONT_DECLARE(font_awesome_30_2);
LV_FONT_DECLARE(font_din2014_100_4_english);
// 获取系统字体
const lv_font_t *system_get_text_font() { return &font_puhui_20_4_new; }
// 获取系统icon字体
const lv_font_t *system_get_icon_font() { return &font_awesome_20_2; }
// 获取大图标字体
const lv_font_t *system_get_icon_font_30() { return &font_awesome_30_2; }
// 获取大数字字体
const lv_font_t *system_get_large_number_font() {
  return &font_din2014_100_4_english;
}
// 获取对话页面背景颜色
const lv_color_t system_get_chat_background_color() {
  static lv_color_t color;
  color = lv_color_hex(0xF5F5F5);
  return color;
}

// 获取对话页面背景图片，空时返回null
const lv_image_dsc_t *system_get_chat_background_image() { return NULL; }

// 获取对话页面背景图片是否为gif
bool system_get_chat_background_image_is_gif() { return false; }

// 获取文字颜色
const lv_color_t system_get_text_color() {
  static lv_color_t color;
  color = lv_color_hex(0x000000);
  return color;
}

// 开启摄像头
void system_open_camera() { PM_LOG_INFO("open camera"); }

// 关闭摄像头
void system_close_camera() { PM_LOG_INFO("close camera"); }

// 获取是否已打开摄像头
bool system_is_camera_open() { return true; }

// 设置为对话模式为idle
void system_set_ai_chat_mode_idle() { PM_LOG_INFO("set idle"); }

static ai_chat_state_t ai_chat_state = AI_CHAT_STATE_IDLE;
// 切换对话模式
void system_toggle_ai_chat_mode() {
  PM_LOG_INFO("toggle chat mode");
  if (ai_chat_state == AI_CHAT_STATE_IDLE) {
    ai_chat_state = AI_CHAT_STATE_LISTENING;
  } else if (ai_chat_state == AI_CHAT_STATE_LISTENING) {
    ai_chat_state = AI_CHAT_STATE_SPEAKING;
  } else {
    ai_chat_state = AI_CHAT_STATE_IDLE;
  }
}

// 获取对话状态
ai_chat_state_t system_get_ai_chat_state() { return ai_chat_state; }

void system_set_ai_chat_state(ai_chat_state_t state) {
  PM_LOG_INFO("set ai chat state:%d", state);
  ai_chat_state = state;
}

static int volume = 100;
// 获取音量
int system_get_volume() { return volume; }

// 设置音量
void system_set_volume(int vol) {
  PM_LOG_INFO("set volume:%d", vol);
  volume = vol;
}

// 拍照
void system_take_photo() {
  PM_LOG_INFO("take photo");
  ai_chat_floating_open();
}

// 获取音乐当前播放的进度（单位秒，范围0到总时长）
int32_t system_music_get_progress() { return 40; }

// 获取音乐的总时长（单位秒）
int32_t system_music_get_time_length() { return 120; }

static const char *music_names[] = {
    "牵丝戏", "史上最小的哈基米", "弱水三千", "达拉崩吧", "宮本浩次《冬の花》",
    "小幸运", "告白气球", "K.Williams《菊次郎的夏天》","sakanaction鱼韵乐队《【官方】sakanaction (サカナクション)(多分、風)(。)》"};
static int music_index = 0;
static bool is_playing = false;
static bool is_paused = false;
static bool is_stopped = false;
// 播放下一首，返回下一首名字
const char *system_music_play_next() {
  music_index++;
  music_index %= sizeof(music_names) / sizeof(music_names[0]);
  return music_names[music_index];
}

// 播放上一首，返回上一首名字
const char *system_music_play_prev() {
  music_index--;
  if (music_index < 0) {
    music_index = sizeof(music_names) / sizeof(music_names[0]) - 1;
  } else {
    music_index %= sizeof(music_names) / sizeof(music_names[0]);
  }
  return music_names[music_index];
}

// 播放，返回当前播放的名字
const char *system_music_play() {
  is_playing = true;
  is_paused = false;
  is_stopped = false;
  return music_names[music_index];
}

// 播放指定索引的音乐，返回音乐名字
const char *system_music_play_at_index(int index) {
  if (index >= 0 && index < sizeof(music_names) / sizeof(music_names[0])) {
    music_index = index;
    return system_music_play();
  }
  return music_names[music_index];
}

// 暂停播放，返回当前播放的名字
const char *system_music_pause() {
  is_playing = false;
  is_paused = true;
  is_stopped = false;
  return music_names[music_index];
}

// 继续播放，返回当前播放的名字
const char *system_music_resume() {
  is_playing = true;
  is_paused = false;
  is_stopped = false;
  return music_names[music_index];
}

// 获取当前音乐名字
const char *system_music_get_current_name() { return music_names[music_index]; }

// 是否正在播放
bool system_music_is_playing() { return is_playing; }

// 是否已暂停
bool system_music_is_paused() { return is_paused; }

// 是否已停止
bool system_music_is_stopped() { return is_stopped; }

// 获取激活信息
const char *system_activation_get_message() {
  return "xiaozhi.me\n1145141919810";
}

// 获取wifi配网信息
const char *system_wifi_configuration_get_message() {
  return "配网模式\n手机连接热点zuowei-23E2，\n访问 http://192.168.4.1";
}

// 获取vb6824升级信息
const char *system_vb6824_ota_get_message() {
  return "vb6824升级模式，\n访问 http://192.168.4.1";
}

// 更新图片列表
void system_update_picture_list() { PM_LOG_INFO("update picture list"); }

// 获取图片列表数量
int system_get_picture_list_count() { return 10; }

// 获取当前图片的索引
int system_get_current_picture_index() { return 0; }

// 是否有图片
const bool system_has_pictures() { return false; }

// 获取当前图片
const char *system_get_current_picture() { return "current_picture.jpg"; }

// 获取下一张图片
const char *system_get_next_picture() { return "next_picture.jpg"; }

// 获取上一张图片
const char *system_get_prev_picture() { return "prev_picture.jpg"; }

// 打开某张图片
lv_obj_t *system_create_picture(lv_obj_t *root, const char *picture) {
  // lv_obj_t *img = lv_image_create(root);
  // lv_obj_set_size(img, LV_PCT(100), LV_PCT(100));
  // lv_image_set_src(img, resource_pool_get_image("img_wallpaper"));
  // return img;

  // if (picture == NULL) {
  //   return NULL;
  // }

  // 创建图片对象
  lv_obj_t *img = lv_image_create(root);

  // 构造完整路径
  static char full_path[256];
  snprintf(full_path, sizeof(full_path), "A:/home/lucinhu/Pictures/seal1.jpg");
  printf("full_path:%s\n", full_path);

  // 设置图片源
  lv_image_set_src(img, full_path);

  // 居中显示
  lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
  return img;
}

// 根据索引打开某张图片
lv_obj_t *system_create_picture_by_index(lv_obj_t *root, uint32_t index) {
  // lv_obj_t *img = lv_image_create(root);
  // lv_obj_set_size(img, LV_PCT(100), LV_PCT(100));
  // lv_image_set_src(img, resource_pool_get_image("img_wallpaper"));
  // return img;

  // if (picture == NULL) {
  //   return NULL;
  // }

  // 创建图片对象
  lv_obj_t *img = lv_image_create(root);

  // 构造完整路径
  static char full_path[256];
  snprintf(full_path, sizeof(full_path), "A:/home/lucinhu/Pictures/seal1.jpg");
  printf("full_path:%s\n", full_path);

  // 设置图片源
  lv_image_set_src(img, full_path);

  // 居中显示
  lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
  return img;
}

// 解释当前图片
void system_explain_current_picture() {
  PM_LOG_INFO("解释当前图片");
  ai_chat_floating_open();
}

// 删除当前图片，返回后一张图片名字
const char *system_delete_current_picture_and_get_next() {
  PM_LOG_INFO("删除当前图片");
  return "next_picture.jpg";
}

// 查看是否已经插入sd卡
bool system_is_sd_inserted() { return false; }

// // 更新摄像头帧
// void system_update_camera_frame() {}

// 获取摄像头帧
lv_image_dsc_t *system_get_camera_frame() { return NULL; }

static music_play_mode_t current_music_mode = MUSIC_MODE_REPEAT_ALL;
// 获取当前播放模式
music_play_mode_t system_music_get_play_mode() { return current_music_mode; }

// 设置播放模式
void system_music_set_play_mode(music_play_mode_t mode) {
  current_music_mode = mode;
}

// 更新音乐列表
void system_update_music_list() {}

// 获取音乐列表数量
int system_get_music_list_count() {
  return sizeof(music_names) / sizeof(music_names[0]);
}

// 获取当前音乐索引
int system_get_current_music_index() { return music_index; }

// 是否有音乐
bool system_has_musics() {
  return sizeof(music_names) / sizeof(music_names[0]) > 0;
}

// 获取音乐名字
const char *system_get_music_by_index(int index) { return music_names[index]; }

// 设置表情
void system_set_emotion(const char *emotion) {
  PM_LOG_INFO("set emotion:%s", emotion);
  ai_chat_text_set_emoji("🙂");
}

// 获取随机数种子
uint32_t system_get_rand_seed() { return time(NULL); }

// 进入usb msc模式
bool system_enter_usb_msc_mode() { return false; }

// 退出usb msc模式
void system_exit_usb_msc_mode() { system_reboot(); }

// Network mode settings
network_mode_t system_get_network_mode() {
  return (network_mode_t)system_get_preference_int("net_mode", NETWORK_MODE_4G);
}

void system_set_network_mode(network_mode_t mode) {
  PM_LOG_INFO("set network mode:%d", mode);
  system_set_preference_int("net_mode", (int)mode);
}

void system_enter_wifi_config_mode() {
  PM_LOG_INFO("Entering WiFi config mode");
}

int system_get_screen_off_time() {
  return system_get_preference_int("scr_off", 60);
}

int system_get_screen_off_time_seconds() {
  return system_get_screen_off_time();
}

void system_set_screen_off_time_seconds(int seconds) {
  PM_LOG_INFO("set screen off time:%d seconds", seconds);
  system_set_preference_int("scr_off", seconds);
}

int system_get_screen_dim_time() {
  return system_get_preference_int("scr_dim", 10);
}

int system_get_screen_dim_time_seconds() {
  return system_get_screen_dim_time();
}

void system_set_screen_dim_time_seconds(int seconds) {
  PM_LOG_INFO("set screen dim time:%d seconds", seconds);
  system_set_preference_int("scr_dim", seconds);
}

int system_get_auto_power_off_time() {
  return system_get_preference_int("pwr_time", 600);
}

int system_get_auto_power_off_time_seconds() {
  return system_get_auto_power_off_time();
}

void system_set_auto_power_off_time_seconds(int seconds) {
  PM_LOG_INFO("set auto power off time:%d seconds", seconds);
  system_set_preference_int("pwr_time", seconds);
}

int system_get_brightness() {
  return system_get_preference_int("brightness", 100);
}

void system_set_brightness(int brightness) {
  if (brightness < 0) brightness = 0;
  if (brightness > 100) brightness = 100;
  PM_LOG_INFO("set brightness:%d", brightness);
  system_set_preference_int("brightness", brightness);
}

void system_check_for_update() {
  PM_LOG_INFO("Checking for firmware update...");
  // TODO: Implement actual update checking logic
}

const char* system_get_firmware_name(){
  return "zuowei-gen5";
}

const char* system_get_firmware_version(){
  return "v1.0.0";
}
const char *system_get_4g_iccid(){
  return "89860410123456789087786766";
}
