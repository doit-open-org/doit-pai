
#ifndef __SYSTEM__H_
#define __SYSTEM__H_
#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include <stdbool.h>

typedef enum {
  SYSTEM_DEVICE_TYPE_UNKNOWN,
  SYSTEM_DEVICE_TYPE_CAM_1, // 第一代拍学机，有上下左右键(up,down,left,right)、开关机键(onoff)、拍照键(take)，这6个按键
  SYSTEM_DEVICE_TYPE_GEN_5, // 佐为第五代，有上下键(up,down)、开关机键(onoff)、主按键(take)，这4个按键
} system_device_type_t;

typedef enum {
  KEY_BTN_EVENT_CLICK,
  KEY_BTN_EVENT_DOUBLE_CLICK,
  KEY_BTN_EVENT_LONG_PRESS,
  KEY_BTN_EVENT_PRESS_DOWN,
  KEY_BTN_EVENT_PRESS_UP,
} key_btn_event_t;

typedef enum {
  AI_CHAT_STATE_UNKONWN,
  AI_CHAT_STATE_IDLE,
  AI_CHAT_STATE_LISTENING,
  AI_CHAT_STATE_SPEAKING,
  AI_CHAT_STATE_GAME_MODE,
} ai_chat_state_t;

typedef struct {
  void (*key_up_cb)(key_btn_event_t e);
  void (*key_down_cb)(key_btn_event_t e);
  void (*key_left_cb)(key_btn_event_t e);
  void (*key_right_cb)(key_btn_event_t e);
  void (*key_onoff_cb)(key_btn_event_t e);
  void (*key_take_cb)(key_btn_event_t e);
} key_event_cb_t;

typedef enum {
  MUSIC_MODE_NONE,
  MUSIC_MODE_REPEAT_ALL,
  MUSIC_MODE_REPEAT_ONE,
  MUSIC_MODE_SHUFFLE,
} music_play_mode_t;

// 获取设备类型
system_device_type_t system_get_device_type();

// 数据持久化, 获取preference的int值
int system_get_preference_int(const char *key, int default_value);
// 数据持久化, 设置preference的int值
int system_set_preference_int(const char *key, int value);
// 数据持久化, 获取preference的字符串
const char *system_get_preference_str(const char *key,
                                      const char *default_value);
// 数据持久化, 设置preference的字符串
int system_set_preference_str(const char *key, const char *value);
// 数据持久化, 获取preference的bool值
bool system_get_preference_bool(const char *key, bool default_value);
// 数据持久化, 获取preference的bool值
int system_set_preference_bool(const char *key, bool value);

// 重启系统
void system_reboot();

// 获取wifi开关状态
bool system_get_wifi_onoff();

// 获取wifi强度等级,0,1,2,3共4个等级，0代表未连接，-1代表连接中
int system_get_wifi_signal_level();

// 获取bluetooth开关状态
bool system_get_bluetooth_onoff();

// 获取bluetooth连接状态，1代表已连接，0代表未连接，-1代表连接中
int system_get_bluetooth_status();

// 获取当前24小时系统时间（小时）
int system_get_time_hour();

// 获取当前24小时系统时间（分钟）
int system_get_time_minute();

// 是否配对已连接
bool system_get_is_connected();

// 恢复出厂设置
bool system_factory_reset();

// 蜂鸣器开始响
void system_beep_start();

// 蜂鸣器关闭
void system_beep_stop();

// 获取当前温度（摄氏度）
float system_get_current_temp_celsius();

// 是否有电池
bool system_has_battery();

// 是否正在充电
bool system_is_charging();

// 获取电量，0到100
int system_get_battery_level();

// 获取32大小的emoji字体
const lv_font_t *system_get_emoji_font_32();

// 获取64大小的emoji字体
const lv_font_t *system_get_emoji_font_64();

// 获取系统字体
const lv_font_t *system_get_text_font();

// 获取系统icon字体
const lv_font_t *system_get_icon_font();

// 获取大图标字体
const lv_font_t *system_get_icon_font_30();

// 获取大数字字体
const lv_font_t *system_get_large_number_font();

// 获取对话页面背景颜色
const lv_color_t system_get_chat_background_color();

// 获取对话页面背景图片，空时返回null
const lv_image_dsc_t *system_get_chat_background_image();

// 获取对话页面背景图片是否为gif
bool system_get_chat_background_image_is_gif();

// 获取文字颜色
const lv_color_t system_get_text_color();

// 开启摄像头
void system_open_camera();

// 关闭摄像头
void system_close_camera();

// 是否已打开摄像头
bool system_is_camera_open();

// 设置为对话模式为idle
void system_set_ai_chat_mode_idle();

// 切换对话模式
void system_toggle_ai_chat_mode();

// 获取当前对话模式
ai_chat_state_t system_get_ai_chat_state();

// 设置当前的对话模式
void system_set_ai_chat_state(ai_chat_state_t state);

// 获取音量
int system_get_volume();

// 设置音量
void system_set_volume(int vol);

// 拍照
void system_take_photo();

// 获取音乐当前播放的进度（播放的时长0到总时长）
int32_t system_music_get_progress();

// 获取音乐的总时长
int32_t system_music_get_time_length();

// 播放下一首，返回下一首名字
const char *system_music_play_next();

// 播放上一首，返回上一首名字
const char *system_music_play_prev();

// 播放，返回当前播放的名字
const char *system_music_play();

// 播放指定索引的音乐，返回音乐名字
const char *system_music_play_at_index(int index);

// 暂停播放，返回当前播放的名字
const char *system_music_pause();

// 继续播放，返回当前播放的名字
const char *system_music_resume();

// 获取当前音乐名字
const char *system_music_get_current_name();

// 是否正在播放
bool system_music_is_playing();

// 是否已暂停
bool system_music_is_paused();

// 是否已停止
bool system_music_is_stopped();

// 获取激活信息
const char *system_activation_get_message();

// 获取wifi配网信息
const char *system_wifi_configuration_get_message();

// 获取vb6824升级信息
const char *system_vb6824_ota_get_message();

// 是否支持4g，如果为false，则只支持wifi
bool system_is_4g_supported();

// 获取4g开关状态
bool system_get_4g_onoff();

// 获取4g信号强度等级,0,1,2,3共4个等级
int system_get_4g_signal_level();

// 更新图片列表
void system_update_picture_list();

// 获取图片列表数量
int system_get_picture_list_count();

// 获取当前图片的索引
int system_get_current_picture_index();

// 是否有图片
const bool system_has_pictures();

// 获取当前图片
const char *system_get_current_picture();

// 获取下一张图片
const char *system_get_next_picture();

// 获取上一张图片
const char *system_get_prev_picture();

// 打开某张图片
lv_obj_t *system_create_picture(lv_obj_t *root, const char *picture);

// 根据索引打开某张图片
lv_obj_t *system_create_picture_by_index(lv_obj_t *root, uint32_t index);

// // 解释当前图片
// void system_explain_current_picture();

// 删除当前图片，返回后一张图片名字
const char *system_delete_current_picture_and_get_next();

// 查看是否已经插入sd卡
bool system_is_sd_inserted();

// // 更新摄像头帧
// void system_update_camera_frame();

// 获取摄像头帧
lv_image_dsc_t *system_get_camera_frame();

// 获取当前播放模式
music_play_mode_t system_music_get_play_mode();

// 设置播放模式
void system_music_set_play_mode(music_play_mode_t mode);

// 更新音乐列表
void system_update_music_list();

// 获取音乐列表数量
int system_get_music_list_count();

// 获取当前音乐索引
int system_get_current_music_index();

// 是否有音乐
bool system_has_musics();

// 获取音乐名字
const char *system_get_music_by_index(int index);

// 设置表情
void system_set_emotion(const char *emotion);

// 获取随机数种子
uint32_t system_get_rand_seed();

// 进入usb msc模式
bool system_enter_usb_msc_mode();

// 退出usb msc模式
void system_exit_usb_msc_mode();

typedef enum {
  NETWORK_MODE_4G,
  NETWORK_MODE_WIFI
} network_mode_t;

typedef struct {
  bool supported;
  bool enabled;
  bool has_fix;
  int fix_type;
  int satellites;
  int visible_satellites;
  int differential_type;
  double latitude;
  double longitude;
  double altitude_m;
  double speed_kmh;
  double speed_knots;
  double course_deg;
  double hdop;
  double vdop;
  double pdop;
  unsigned int update_count;
  char utc_time[16];
  char utc_date[16];
  char last_nmea[128];
} gnss_status_t;

typedef struct {
  bool supported;
  bool has_fix;
  int method;
  int status;
  double latitude;
  double longitude;
  int radius_m;
  unsigned int update_count;
  char description[128];
} lbs_status_t;

network_mode_t system_get_network_mode();
void system_set_network_mode(network_mode_t mode);
void system_enter_wifi_config_mode();

bool system_gnss_start();
bool system_gnss_stop();
bool system_gnss_monitor_start();
bool system_gnss_monitor_stop();
bool system_gnss_is_supported();
bool system_gnss_refresh();
bool system_gnss_get_status(gnss_status_t *status);
bool system_lbs_configure(int method, const char *api_key, const char *sign_key,
                          bool sign_enabled, bool use_nearby_cells);
bool system_lbs_refresh();
bool system_lbs_get_status(lbs_status_t *status);

int system_get_screen_off_time();
int system_get_screen_off_time_seconds();
void system_set_screen_off_time_seconds(int seconds);

int system_get_screen_dim_time();
int system_get_screen_dim_time_seconds();
void system_set_screen_dim_time_seconds(int seconds);

int system_get_auto_power_off_time();
int system_get_auto_power_off_time_seconds();
void system_set_auto_power_off_time_seconds(int seconds);

int system_get_brightness();
void system_set_brightness(int brightness);

void system_check_for_update();

const char* system_get_firmware_name();

const char* system_get_firmware_version();

const char *system_get_4g_iccid();

#ifdef __cplusplus
}
#endif

#endif
