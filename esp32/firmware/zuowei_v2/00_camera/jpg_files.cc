#include "board.h"
#include "esp_camera.h"
#include "freertos/idf_additions.h"
extern "C" {
#include "app/page/page.h"
#include "app/page/toast/toast.h"
#include "app/system.h"
}
#include "application.h"
#include "assets/lang_config.h"
#include "cJSON.h"
#include "sdkconfig.h"
#include "core/lv_obj_event.h"
#include "core/lv_obj_style_gen.h"
#include "draw/lv_image_dsc.h"
#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "jpeg_frame_decode.h"
#include "lvgl.h"
#include "misc/lv_area.h"
#include "misc/lv_event.h"
#include "widgets/image/lv_image.h"
#include "zuowei_s3_board.h"
#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>

#define TAG "jpg_files"
#define MAX_FILE_SIZE (2 * 1600 * 1200)
#define MAX_IMAGE_MEMORY (2 * 1600 * 1200)
static const int kDisplayWidth = CONFIG_DISPLAY_WIDTH;
static const int kDisplayHeight = CONFIG_DISPLAY_HEIGHT;

// 文件信息结构体
typedef struct {
  char *filename;
  time_t mtime; // 修改时间
} file_info_t;

typedef struct {
  file_info_t *files; // 排序后的文件信息数组
  int count;          // 已加载的文件数
  int total_files;    // 目录中实际的文件总数
  bool info_loaded;   // 是否已经加载了文件信息
} jpg_file_list_t;

static jpg_file_list_t *jpg_files = NULL;
static char *current_picture = NULL;
static int current_index = -1; // 当前图片索引

static portMUX_TYPE jpg_files_mutex = portMUX_INITIALIZER_UNLOCKED;

static jpg_file_list_t *create_jpg_file_list() {
  jpg_file_list_t *list = (jpg_file_list_t *)calloc(1, sizeof(jpg_file_list_t));
  if (list == NULL) {
    ESP_LOGE(TAG, "Failed to allocate memory for jpg_file_list_t");
    return NULL;
  }
  return list;
}

static void free_jpg_file_list(jpg_file_list_t *list) {
  if (list) {
    if (list->files) {
      for (int i = 0; i < list->count; i++) {
        if (list->files[i].filename) {
          free(list->files[i].filename);
        }
      }
      free(list->files);
    }
    free(list);
  }
}

static bool is_jpg_file(const char *filename) {
  const char *ext = strrchr(filename, '.');
  if (ext == NULL) {
    return false;
  }
  return (strcmp(ext, ".jpg") == 0 || strcmp(ext, ".JPG") == 0 ||
          strcmp(ext, ".jpeg") == 0 || strcmp(ext, ".JPEG") == 0);
}

// 比较函数，用于按时间排序（最新文件在前，时间相同时按文件名排序）
static int compare_file_time(const void *a, const void *b) {
  file_info_t *fa = (file_info_t *)a;
  file_info_t *fb = (file_info_t *)b;

  // 首先按修改时间排序（降序，最新文件在前）
  if (fb->mtime != fa->mtime) {
    return (fb->mtime - fa->mtime);
  }

  // 时间相同时按文件名排序（长的在前，长度相同时按字典序）
  int len_a = strlen(fa->filename);
  int len_b = strlen(fb->filename);

  if (len_a != len_b) {
    return len_b - len_a; // 长的文件名在前
  }

  return strcmp(fb->filename,
                fa->filename); // 长度相同时按字典序，大的在前（新的在前）
}

// 计算目录中JPG文件的总数
static int count_jpg_files(const char *dir_path) {
  if (dir_path == NULL) {
    ESP_LOGE(TAG, "Directory path is NULL");
    return 0;
  }

  DIR *dir = opendir(dir_path);
  if (dir == NULL) {
    ESP_LOGE(TAG, "无法打开目录: %s", dir_path);
    return 0;
  }

  int count = 0;
  struct dirent *entry;
  while ((entry = readdir(dir)) != NULL) {
    // 跳过当前目录和父目录
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
      continue;
    }

    // 检查是否为普通文件且扩展名为.jpg
    if (entry->d_type == DT_REG && is_jpg_file(entry->d_name)) {
      count++;
    }
  }

  closedir(dir);
  return count;
}

// 为指定的文件列表加载并排序所有文件信息
static void load_and_sort_file_info_for_list(jpg_file_list_t *file_list,
                                             const char *dir_path) {
  if (file_list == NULL || dir_path == NULL) {
    return;
  }

  DIR *dir = opendir(dir_path);
  if (dir == NULL) {
    ESP_LOGE(TAG, "无法打开目录: %s", dir_path);
    return;
  }

  // 分配内存存储文件信息
  file_list->files =
      (file_info_t *)calloc(file_list->total_files, sizeof(file_info_t));
  if (file_list->files == NULL) {
    closedir(dir);
    ESP_LOGE(TAG, "内存分配失败");
    return;
  }

  struct dirent *entry;
  int index = 0;

  // 读取所有文件信息
  while ((entry = readdir(dir)) != NULL && index < file_list->total_files) {
    // 跳过当前目录和父目录
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
      continue;
    }

    // 检查是否为普通文件且扩展名为.jpg
    if (entry->d_type == DT_REG && is_jpg_file(entry->d_name)) {
      // 获取文件完整路径
      char full_path[256];
      snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, entry->d_name);

      // 获取文件信息
      struct stat file_stat;
      if (stat(full_path, &file_stat) == 0) {
        file_list->files[index].filename = strdup(entry->d_name);
        if (file_list->files[index].filename == NULL) {
          // 如果 strdup 失败，释放之前分配的所有内存
          for (int i = 0; i < index; i++) {
            free(file_list->files[i].filename);
          }
          free(file_list->files);
          file_list->files = NULL;
          file_list->count = 0;
          closedir(dir);
          ESP_LOGE(TAG, "内存分配失败");
          return;
        }
        file_list->files[index].mtime = file_stat.st_mtime;
        index++;
      }
    }
  }

  file_list->count = index;
  closedir(dir);

  // 按修改时间排序，时间相同时按文件名排序
  if (file_list->count > 0) {
    qsort(file_list->files, file_list->count, sizeof(file_info_t),
          compare_file_time);
  }

  file_list->info_loaded = true;
  ESP_LOGI(TAG, "Loaded and sorted %d files by time and name",
           file_list->count);
}

// 加载并排序所有文件信息
static void load_and_sort_file_info() {
  portENTER_CRITICAL(&jpg_files_mutex);

  if (jpg_files == NULL || jpg_files->info_loaded) {
    portEXIT_CRITICAL(&jpg_files_mutex);
    return;
  }

  portEXIT_CRITICAL(&jpg_files_mutex);

  load_and_sort_file_info_for_list(jpg_files, "/sdcard/DCIM/Camera");
}

static jpg_file_list_t *get_jpg_files(const char *dir_path) {
  if (dir_path == NULL) {
    ESP_LOGE(TAG, "Directory path is NULL");
    return NULL;
  }

  jpg_file_list_t *file_list = create_jpg_file_list();
  if (file_list == NULL) {
    ESP_LOGE(TAG, "Failed to create jpg file list");
    return NULL;
  }

  ESP_LOGI(TAG, "Scanning directory: %s", dir_path);

  // 计算总文件数
  file_list->total_files = count_jpg_files(dir_path);

  ESP_LOGI(TAG, "Total JPG files: %d", file_list->total_files);

  // 如果有文件，加载文件信息
  if (file_list->total_files > 0) {
    load_and_sort_file_info_for_list(file_list, dir_path);
  }

  return file_list;
}

void system_update_picture_list() {
  portENTER_CRITICAL(&jpg_files_mutex);

  jpg_file_list_t *old_jpg_files = jpg_files; // 保存旧指针

  // 在临界区外调用get_jpg_files以避免长时间持有锁
  portEXIT_CRITICAL(&jpg_files_mutex);
  jpg_file_list_t *new_jpg_files = get_jpg_files("/sdcard/DCIM/Camera");
  portENTER_CRITICAL(&jpg_files_mutex);

  // 检查在获取新列表期间是否有其他线程修改了jpg_files
  if (jpg_files != old_jpg_files) {
    // 如果有其他线程更新了jpg_files，我们需要释放新获取的列表
    if (new_jpg_files != NULL) {
      free_jpg_file_list(new_jpg_files);
    }
    portEXIT_CRITICAL(&jpg_files_mutex);
    return;
  }

  jpg_files = new_jpg_files;
  if (jpg_files != NULL && jpg_files->total_files > 0) {
    current_index = 0;
  } else {
    current_index = -1;
  }

  // 释放旧的文件列表
  if (old_jpg_files != NULL) {
    free_jpg_file_list(old_jpg_files);
  }

  portEXIT_CRITICAL(&jpg_files_mutex);
}

// 是否有图片
const bool system_has_pictures() {
  portENTER_CRITICAL(&jpg_files_mutex);
  bool result = (jpg_files != NULL) ? (jpg_files->total_files > 0) : false;
  portEXIT_CRITICAL(&jpg_files_mutex);
  return result;
}

// 获取图片列表数量
int system_get_picture_list_count() {
  portENTER_CRITICAL(&jpg_files_mutex);
  int count = (jpg_files != NULL) ? jpg_files->total_files : 0;
  portEXIT_CRITICAL(&jpg_files_mutex);
  return count;
}

// 获取当前图片的索引
int system_get_current_picture_index() {
  portENTER_CRITICAL(&jpg_files_mutex);
  int index = current_index;
  portEXIT_CRITICAL(&jpg_files_mutex);
  return index;
}

// 获取当前图片
const char *system_get_current_picture() {
  // 检查基本条件
  portENTER_CRITICAL(&jpg_files_mutex);
  bool need_load = (jpg_files != NULL && jpg_files->total_files > 0 &&
                    current_index >= 0 && !jpg_files->info_loaded);
  portEXIT_CRITICAL(&jpg_files_mutex);

  if (need_load) {
    load_and_sort_file_info();
  }

  portENTER_CRITICAL(&jpg_files_mutex);
  // 检查基本条件
  if (jpg_files == NULL || jpg_files->total_files == 0 || current_index < 0) {
    portEXIT_CRITICAL(&jpg_files_mutex);
    return NULL;
  }

  // 确保文件信息已加载并排序
  if (!jpg_files->info_loaded) {
    portEXIT_CRITICAL(&jpg_files_mutex);
    // 如果加载失败或者没有文件
    return NULL;
  }

  // 返回当前索引的图片
  const char *result = NULL;
  if (current_index < jpg_files->count) {
    result = jpg_files->files[current_index].filename;
  }

  portEXIT_CRITICAL(&jpg_files_mutex);
  return result;
}

// 获取下一张图片
const char *system_get_next_picture() {
  // 检查基本条件
  portENTER_CRITICAL(&jpg_files_mutex);
  bool need_load = (jpg_files != NULL && jpg_files->total_files > 0 &&
                    !jpg_files->info_loaded);
  portEXIT_CRITICAL(&jpg_files_mutex);

  if (need_load) {
    load_and_sort_file_info();
  }

  portENTER_CRITICAL(&jpg_files_mutex);
  // 检查基本条件
  if (jpg_files == NULL || jpg_files->total_files == 0) {
    portEXIT_CRITICAL(&jpg_files_mutex);
    return NULL;
  }

  // 确保文件信息已加载并排序
  if (!jpg_files->info_loaded) {
    portEXIT_CRITICAL(&jpg_files_mutex);
    // 如果加载失败或者没有文件
    return NULL;
  }

  // 计算下一张图片的索引
  int next_index = (current_index + 1) % jpg_files->total_files;
  current_index = next_index;

  // 返回下一张图片
  const char *result = NULL;
  char *log_filename = NULL;
  time_t log_mtime = 0;

  if (current_index < jpg_files->count) {
    result = jpg_files->files[current_index].filename;
    // 复制日志信息以避免在临界区外访问共享数据
    if (result) {
      log_filename = strdup(result);
      log_mtime = jpg_files->files[current_index].mtime;
    }
  }
  portEXIT_CRITICAL(&jpg_files_mutex);

  // 在临界区外记录日志
  if (log_filename) {
    ESP_LOGI(TAG, "current_index:%d,total:%d,name:%s,mtime:%ld", current_index,
             jpg_files->total_files, log_filename, log_mtime);
    free(log_filename);
  }

  return result;
}

// 获取上一张图片
const char *system_get_prev_picture() {
  // 检查基本条件
  portENTER_CRITICAL(&jpg_files_mutex);
  bool need_load = (jpg_files != NULL && jpg_files->total_files > 0 &&
                    !jpg_files->info_loaded);
  portEXIT_CRITICAL(&jpg_files_mutex);

  if (need_load) {
    load_and_sort_file_info();
  }

  portENTER_CRITICAL(&jpg_files_mutex);
  // 检查基本条件
  if (jpg_files == NULL || jpg_files->total_files == 0) {
    portEXIT_CRITICAL(&jpg_files_mutex);
    return NULL;
  }

  // 确保文件信息已加载并排序
  if (!jpg_files->info_loaded) {
    portEXIT_CRITICAL(&jpg_files_mutex);
    // 如果加载失败或者没有文件
    return NULL;
  }

  // 计算上一张图片的索引
  int prev_index =
      (current_index - 1 + jpg_files->total_files) % jpg_files->total_files;
  current_index = prev_index;

  // 返回上一张图片
  const char *result = NULL;
  char *log_filename = NULL;
  time_t log_mtime = 0;

  if (current_index < jpg_files->count) {
    result = jpg_files->files[current_index].filename;
    // 复制日志信息以避免在临界区外访问共享数据
    if (result) {
      log_filename = strdup(result);
      log_mtime = jpg_files->files[current_index].mtime;
    }
  }
  portEXIT_CRITICAL(&jpg_files_mutex);

  // 在临界区外记录日志
  if (log_filename) {
    ESP_LOGI(TAG, "current_index:%d,total:%d,name:%s,mtime:%ld", current_index,
             jpg_files->total_files, log_filename, log_mtime);
    free(log_filename);
  }

  return result;
}

// 获取JPEG图像的尺寸信息
static bool get_jpeg_dimensions(uint8_t *input_buf, int len, int *width,
                                int *height) {
  jpeg_error_t ret = JPEG_ERR_OK;
  jpeg_dec_io_t *jpeg_io = NULL;
  jpeg_dec_header_info_t *out_info = NULL;

  // Generate default configuration
  jpeg_dec_config_t config = DEFAULT_JPEG_DEC_CONFIG();
  config.output_type = JPEG_PIXEL_FORMAT_RGB565_LE;

  // Create jpeg_dec handle
  jpeg_dec_handle_t jpeg_dec = NULL;
  ret = jpeg_dec_open(&config, &jpeg_dec);
  if (ret != JPEG_ERR_OK) {
    return false;
  }

  // Create io_callback handle
  jpeg_io = (jpeg_dec_io_t *)calloc(1, sizeof(jpeg_dec_io_t));
  if (jpeg_io == NULL) {
    jpeg_dec_close(jpeg_dec);
    return false;
  }

  // Create out_info handle
  out_info =
      (jpeg_dec_header_info_t *)calloc(1, sizeof(jpeg_dec_header_info_t));
  if (out_info == NULL) {
    free(jpeg_io);
    jpeg_dec_close(jpeg_dec);
    return false;
  }

  // Set input buffer and buffer len to io_callback
  jpeg_io->inbuf = input_buf;
  jpeg_io->inbuf_len = len;

  // Parse jpeg picture header and get picture for user and decoder
  ret = jpeg_dec_parse_header(jpeg_dec, jpeg_io, out_info);
  if (ret != JPEG_ERR_OK) {
    free(jpeg_io);
    free(out_info);
    jpeg_dec_close(jpeg_dec);
    return false;
  }

  *width = out_info->width;
  *height = out_info->height;

  // Clean up
  free(jpeg_io);
  free(out_info);
  jpeg_dec_close(jpeg_dec);

  return true;
}

void image_delete_callback(lv_event_t *e) {
  uint8_t *frame_buf = (uint8_t *)lv_event_get_user_data(e);
  if (frame_buf != NULL) {
    free(frame_buf);
  }
}

// 读取JPEG图片并解码为frame buffer
static jpeg_error_t decode_jpeg_to_frame_buffer(const char *file_path,
                                                uint8_t **frame_buf,
                                                int *frame_size, int *width,
                                                int *height) {
  if (file_path == NULL || frame_buf == NULL || frame_size == NULL ||
      width == NULL || height == NULL) {
    return JPEG_ERR_INVALID_PARAM;
  }

  // 打开文件
  FILE *file = fopen(file_path, "r");
  if (file == NULL) {
    ESP_LOGE(TAG, "无法打开文件: %s", file_path);
    return JPEG_ERR_BAD_DATA;
  }

  // 获取文件大小
  fseek(file, 0, SEEK_END);
  long file_size = ftell(file);
  fseek(file, 0, SEEK_SET);

  // 检查文件大小是否超过限制
  if (file_size > MAX_FILE_SIZE) {
    fclose(file);
    ESP_LOGW(TAG, "File %s is too large (%ld bytes), skipping", file_path,
             file_size);
    return JPEG_ERR_BAD_DATA;
  }

  uint8_t *jpeg_buf = NULL;

  // 动态分配内存
  jpeg_buf = (uint8_t *)malloc(file_size * sizeof(uint8_t));
  if (jpeg_buf == NULL) {
    ESP_LOGE(TAG, "内存分配失败");
    fclose(file);
    return JPEG_ERR_NO_MEM;
  }

  // 读取整个文件
  size_t bytes_read = fread(jpeg_buf, 1, file_size, file);
  if (bytes_read != file_size) {
    ESP_LOGE(TAG, "读取文件失败");
    free(jpeg_buf);
    fclose(file);
    return JPEG_ERR_BAD_DATA;
  }
  fclose(file);

  // 在解码前先获取图像原始尺寸信息
  int orig_width = 0, orig_height = 0;
  if (!get_jpeg_dimensions(jpeg_buf, bytes_read, &orig_width, &orig_height)) {
    ESP_LOGE(TAG, "Failed to get dimensions for %s", file_path);
    free(jpeg_buf);
    return JPEG_ERR_BAD_DATA;
  }

  // 检查原始图像内存使用是否超过限制
  long image_memory =
      (long)orig_width * orig_height * 2; // RGB565格式每个像素占2字节
  if (image_memory > MAX_IMAGE_MEMORY) {
    ESP_LOGW(TAG, "Image %s is too large (%dx%d), memory needed: %ld bytes",
             file_path, orig_width, orig_height, image_memory);
    free(jpeg_buf);
    return JPEG_ERR_BAD_DATA;
  }

  // 计算目标尺寸
  int target_width = orig_width;
  int target_height = orig_height;

  // 只有当原始图像尺寸大于显示区域时才进行缩放
  if (orig_width > kDisplayWidth || orig_height > kDisplayHeight) {
    // 计算缩放倍数
    float scale_x = (float)kDisplayWidth / orig_width;
    float scale_y = (float)kDisplayHeight / orig_height;
    float scale = (scale_x < scale_y) ? scale_x : scale_y;

    target_width = (int)(orig_width * scale);
    target_height = (int)(orig_height * scale);

    // 确保目标尺寸不超过显示屏尺寸
    if (target_width > kDisplayWidth) {
      target_width = kDisplayWidth;
    }
    if (target_height > kDisplayHeight) {
      target_height = kDisplayHeight;
    }

    // 确保缩放后的尺寸符合JPEG解码器要求（必须是8的倍数）
    target_width = (target_width / 8) * 8;
    target_height = (target_height / 8) * 8;

    // 确保不为0
    if (target_width < 8) {
      target_width = 8;
    }
    if (target_height < 8) {
      target_height = 8;
    }

    // 确保缩放后的尺寸符合JPEG解码器要求（不能小于原始尺寸的1/8）
    int min_width = orig_width / 8;
    int min_height = orig_height / 8;

    // 确保min_width和min_height也是8的倍数
    min_width = ((min_width + 7) / 8) * 8;
    min_height = ((min_height + 7) / 8) * 8;

    if (target_width < min_width) {
      target_width = min_width;
    }
    if (target_height < min_height) {
      target_height = min_height;
    }

    // 确保不大于原始尺寸
    if (target_width > orig_width) {
      target_width = (orig_width / 8) * 8;
    }
    if (target_height > orig_height) {
      target_height = (orig_height / 8) * 8;
    }
  }

  jpeg_error_t decode_result = JPEG_ERR_OK;

  // 使用硬件缩放解码JPEG图片
  if (target_width != orig_width || target_height != orig_height) {
    // 需要缩放，但确保缩放后的尺寸不大于原始尺寸
    if (target_width <= orig_width && target_height <= orig_height) {
      decode_result = esp_jpeg_decode_one_picture_with_scale(
          jpeg_buf, bytes_read, frame_buf, frame_size, width, height,
          target_width, target_height);
    } else {
      // 如果缩放尺寸不合法，则不进行缩放
      decode_result = esp_jpeg_decode_one_picture(
          jpeg_buf, bytes_read, frame_buf, frame_size, width, height);
    }
  } else {
    // 不需要缩放
    decode_result = esp_jpeg_decode_one_picture(jpeg_buf, bytes_read, frame_buf,
                                                frame_size, width, height);
  }

  free(jpeg_buf);
  return decode_result;
}

// 修改后的system_create_picture函数
lv_obj_t *system_create_picture(lv_obj_t *root, const char *picture) {
  if (picture == NULL) {
    return NULL;
  }

  // 构造完整路径
  static char full_path[256];
  snprintf(full_path, sizeof(full_path), "/sdcard/DCIM/Camera/%s", picture);
  printf("full_path:%s\n", full_path);

  uint8_t *frame_buf = NULL;
  int frame_size = 0;
  int width = 0, height = 0;

  // 使用新函数解码JPEG图片
  jpeg_error_t decode_result = decode_jpeg_to_frame_buffer(
      full_path, &frame_buf, &frame_size, &width, &height);

  // 检查解码结果
  if (decode_result != JPEG_ERR_OK) {
    ESP_LOGE(TAG, "Failed to decode image %s, error code: %d", picture,
             decode_result);
    // 根据具体的错误代码显示更详细的错误信息
    const char *error_msg;
    switch (decode_result) {
    case JPEG_ERR_NO_MEM:
      error_msg = Lang::Strings::MEMORY_ALLOC_FAILED;
      break;
    case JPEG_ERR_BAD_DATA:
      error_msg = Lang::Strings::IMAGE_DECODE_BAD_DATA;
      break;
    case JPEG_ERR_UNSUPPORT_FMT:
      error_msg = Lang::Strings::IMAGE_DECODE_UNSUPPORTED_FORMAT;
      break;
    case JPEG_ERR_UNSUPPORT_STD:
      error_msg = Lang::Strings::IMAGE_DECODE_UNSUPPORTED_JPEG;
      break;
    case JPEG_ERR_INVALID_PARAM:
      error_msg = Lang::Strings::IMAGE_DECODE_PARAM_ERROR;
      break;
    case JPEG_ERR_NO_MORE_DATA:
      error_msg = Lang::Strings::IMAGE_DECODE_NO_MORE_DATA;
      break;
    default:
      error_msg = Lang::Strings::IMAGE_DECODE_UNKNOWN_ERROR;
      break;
    }
    toast_open(4000, Lang::Strings::IMAGE_DECODE_FAILED_FORMAT, picture,
               error_msg);
    return NULL;
  }

  // 如果是图库页面，则复制到camera的fb_freez_
  if (strcmp(page_get_current_name(), "gallery") == 0) {
    CustomBoard *board = (CustomBoard *)&Board::GetInstance();
    camera_fb_t new_fb;
    new_fb.buf = frame_buf;
    new_fb.len = frame_size;
    new_fb.width = width;
    new_fb.height = height;
    new_fb.format = PIXFORMAT_RGB565;
    new_fb.timestamp = timeval{0};
    board->GetZwCamera()->CopyToFbFreez(&new_fb, true);
  }

  // 创建图片对象
  lv_obj_t *img = lv_image_create(root);

  static lv_image_dsc_t img_dsc = {0};
  img_dsc.data = frame_buf;
  img_dsc.data_size = frame_size;
  img_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  img_dsc.header.w = width;
  img_dsc.header.h = height;
  img_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
  img_dsc.header.stride = width * 2;
  img_dsc.header.flags = LV_IMAGE_FLAGS_MODIFIABLE;

  // 设置图片源
  lv_image_set_src(img, &img_dsc);

  lv_obj_add_event_cb(img, image_delete_callback, LV_EVENT_DELETE, frame_buf);

  // 如果解码后的尺寸与显示区域不匹配，使用LVGL进行最终调整
  if (width != kDisplayWidth || height != kDisplayHeight) {
    lv_obj_set_size(img, kDisplayWidth, kDisplayHeight);
    // 计算LVGL缩放因子
    float scale_x = (float)kDisplayWidth / width;
    float scale_y = (float)kDisplayHeight / height;
    float scale = (scale_x < scale_y) ? scale_x : scale_y;

    int zoom = (int)(scale * 256);
    if (zoom < 1) {
      zoom = 1;
    }

    lv_image_set_scale(img, zoom);
  } else {
    // 尺寸正好匹配，直接居中显示
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
  }

  return img;
}

// 根据索引打开某张图片
lv_obj_t *system_create_picture_by_index(lv_obj_t *root, uint32_t index) {
  bool out_of_range = false;
  bool info_not_loaded = false;
  bool invalid_filename = false;
  bool alloc_failed = false;

  portENTER_CRITICAL(&jpg_files_mutex);

  if (jpg_files == NULL || jpg_files->files == NULL ||
      index >= jpg_files->total_files) {
    out_of_range = true;
    portEXIT_CRITICAL(&jpg_files_mutex);
  } else {
    // 确保文件信息已加载并排序
    if (!jpg_files->info_loaded) {
      load_and_sort_file_info();
      // 如果加载失败或者没有文件
      if (!jpg_files->info_loaded || jpg_files->count == 0 ||
          index >= jpg_files->count) {
        info_not_loaded = true;
        portEXIT_CRITICAL(&jpg_files_mutex);
      } else {
        // 再次检查索引是否有效
        if (index >= jpg_files->count) {
          out_of_range = true;
          portEXIT_CRITICAL(&jpg_files_mutex);
        } else {
          const char *filename = jpg_files->files[index].filename;
          // 检查文件名是否有效
          if (filename == NULL) {
            invalid_filename = true;
            portEXIT_CRITICAL(&jpg_files_mutex);
          } else {
            // 复制文件名以避免在临界区外使用共享数据
            char *filename_copy = strdup(filename);
            portEXIT_CRITICAL(&jpg_files_mutex);

            if (filename_copy == NULL) {
              alloc_failed = true;
            } else {
              lv_obj_t *result = system_create_picture(root, filename_copy);
              free(filename_copy);
              return result;
            }
          }
        }
      }
    } else {
      // 再次检查索引是否有效
      if (index >= jpg_files->count) {
        out_of_range = true;
        portEXIT_CRITICAL(&jpg_files_mutex);
      } else {
        const char *filename = jpg_files->files[index].filename;
        // 检查文件名是否有效
        if (filename == NULL) {
          invalid_filename = true;
          portEXIT_CRITICAL(&jpg_files_mutex);
        } else {
          // 复制文件名以避免在临界区外使用共享数据
          char *filename_copy = strdup(filename);
          portEXIT_CRITICAL(&jpg_files_mutex);

          if (filename_copy == NULL) {
            alloc_failed = true;
          } else {
            lv_obj_t *result = system_create_picture(root, filename_copy);
            free(filename_copy);
            return result;
          }
        }
      }
    }
  }

  // 在临界区外调用 toast_open
  if (out_of_range) {
    toast_open(4000, Lang::Strings::IMAGE_INDEX_OUT_OF_RANGE);
  } else if (info_not_loaded) {
    toast_open(4000, Lang::Strings::IMAGE_INFO_NOT_LOADED);
  } else if (invalid_filename) {
    toast_open(4000, Lang::Strings::INVALID_FILE_NAME);
  } else if (alloc_failed) {
    toast_open(4000, Lang::Strings::MEMORY_ALLOC_FAILED);
  }

  return NULL;
}

// 删除当前图片，返回后一张图片名字
const char *system_delete_current_picture_and_get_next() {
  char *current_filename = NULL;
  bool no_files = false;
  bool load_failed = false;
  bool delete_failed = false;
  bool info_load_failed = false;
  bool picture_not_exist = false;

  int saved_index = -1;
  char full_path[256] = {0};

  portENTER_CRITICAL(&jpg_files_mutex);

  // 检查基本条件
  if (jpg_files == NULL || jpg_files->total_files == 0 || current_index < 0) {
    no_files = true;
    portEXIT_CRITICAL(&jpg_files_mutex);
  } else {
    // 确保文件信息已加载并排序
    if (!jpg_files->info_loaded) {
      load_and_sort_file_info();
      // 如果加载失败或者没有文件
      if (!jpg_files->info_loaded || jpg_files->count == 0) {
        load_failed = true;
        portEXIT_CRITICAL(&jpg_files_mutex);
      } else {
        // 获取当前要删除的文件名
        current_filename = jpg_files->files[current_index].filename;

        // 保存当前索引
        saved_index = current_index;

        // 构建完整路径
        snprintf(full_path, sizeof(full_path), "/sdcard/DCIM/Camera/%s",
                 current_filename);

        portEXIT_CRITICAL(&jpg_files_mutex);
      }
    } else {
      // 获取当前要删除的文件名
      current_filename = jpg_files->files[current_index].filename;

      // 保存当前索引
      saved_index = current_index;

      // 构建完整路径
      snprintf(full_path, sizeof(full_path), "/sdcard/DCIM/Camera/%s",
               current_filename);

      portEXIT_CRITICAL(&jpg_files_mutex);
    }
  }

  if (no_files) {
    return NULL;
  }

  if (load_failed) {
    return NULL;
  }

  // 删除文件
  if (remove(full_path) != 0) {
    ESP_LOGE(TAG, "Failed to delete file: %s", full_path);
    delete_failed = true;
  }

  if (delete_failed) {
    toast_open(4000, Lang::Strings::DELETE_IMAGE_FAILED_FORMAT,
               current_filename);
    return NULL;
  }

  // 直接修改文件列表而不是重新加载整个目录
  portENTER_CRITICAL(&jpg_files_mutex);

  // 从数组中移除该项
  if (jpg_files->count > 1) {
    // 释放被删除文件的内存
    free(jpg_files->files[saved_index].filename);

    // 移动后续元素
    for (int i = saved_index; i < jpg_files->count - 1; i++) {
      jpg_files->files[i] = jpg_files->files[i + 1];
    }

    // 更新计数
    jpg_files->count--;
    jpg_files->total_files--;

    // 调整当前索引
    if (saved_index >= jpg_files->count) {
      current_index = jpg_files->count - 1;
    } else {
      current_index = saved_index;
    }

    // 返回下一张图片（如果存在）
    const char *result = NULL;
    if (current_index >= 0 && current_index < jpg_files->count) {
      result = jpg_files->files[current_index].filename;
    }
    portEXIT_CRITICAL(&jpg_files_mutex);

    toast_open(2000, Lang::Strings::IMAGE_DELETED);
    return result;
  } else {
    // 如果这是最后一个文件
    if (jpg_files->files) {
      free(jpg_files->files[0].filename);
      free(jpg_files->files);
      jpg_files->files = NULL;
    }
    jpg_files->count = 0;
    jpg_files->total_files = 0;
    current_index = -1;
    portEXIT_CRITICAL(&jpg_files_mutex);

    toast_open(2000, Lang::Strings::ALL_IMAGES_DELETED);
    return NULL;
  }
}
