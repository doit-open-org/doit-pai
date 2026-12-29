#include <cstring>
#include <string>

#include "application.h"
#include "core/lv_obj_style_gen.h"
#include "display/lcd_display.h"
#include "display/lv_display.h"
#include "esp_lv_adapter.h"
#include "esp_psram.h"
#include "lvgl_display.h"
#include "lvgl_theme.h"
#ifdef CONFIG_USE_EXTERNAL_APP
extern "C" {
#include "app/app.h"
#include "app/page/ai_chat/ai_chat.h"
#include "app/page/ai_chat_floating/ai_chat_floating.h"
#include "app/page/ai_chat_text/ai_chat_text.h"
#include "app/page/page.h"
#include "app/page/statusbar/statusbar.h"
#include "app/page/toast/toast.h"
}
#endif

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>

#include "esp_lv_decoder.h"
#include "font_awesome.h"
#include "settings.h"

#define TAG "XjLcdDisplay"
// extern "C" bool is_board_lcd_initialized = false;
class XjLcdDisplay : public LcdDisplay {
protected:
private:
  std::string last_floating_chat_text_;

  static const char *GetFloatingGuideText(const char *current_page) {
    if (current_page != nullptr && strcmp(current_page, "camera") == 0) {
      return "现在你可以向我提问，比如：拍一张照片。现在这张照片是什么？";
    }
    if (current_page != nullptr && strcmp(current_page, "gallery") == 0) {
      return "现在你可以向我提问，比如：现在这张照片是什么？";
    }
    return "现在你可以向我提问。";
  }

  bool ShouldSkipFloatingChatUpdate(const char *text, bool force_update) {
    if (text == nullptr) {
      return true;
    }
    if (force_update) {
      return false;
    }
    return last_floating_chat_text_ == text;
  }

public:
  XjLcdDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel,
               int width, int height, int offset_x, int offset_y, bool mirror_x,
               bool mirror_y, bool swap_xy)
      : LcdDisplay(panel_io, panel, width, height) {
    // draw white
    std::vector<uint16_t> buffer(width_, 0x0000);
    for (int y = 0; y < height_; y++) {
      esp_lcd_panel_draw_bitmap(panel_, 0, y, width_, y + 1, buffer.data());
    }


    // Set the display to on
    ESP_LOGI(TAG, "Turning display on");
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_, true));

    esp_lv_adapter_config_t cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(esp_lv_adapter_init(&cfg));
    cfg.stack_in_psram = false;
    cfg.task_priority = 6;
    cfg.task_min_delay_ms = 33;
    cfg.task_max_delay_ms = 1000;
    cfg.tick_period_ms = 33;

    esp_lv_adapter_display_config_t disp_cfg =
        ESP_LV_ADAPTER_DISPLAY_SPI_WITH_PSRAM_DEFAULT_CONFIG(
            panel,    // LCD 面板句柄
            panel_io, // LCD 面板 IO 句柄（某些接口可为 NULL）
            (uint16_t)width_,       // 水平分辨率
            (uint16_t)height_,      // 垂直分辨率
            ESP_LV_ADAPTER_ROTATE_0 // 旋转角度
        );
    // display_ = lvgl_port_add_disp(&display_cfg);
    display_ = esp_lv_adapter_register_display(&disp_cfg);
    assert(display_ != NULL);
    // SetTheme(current_theme_);

    ESP_ERROR_CHECK(esp_lv_adapter_start());

    esp_lv_decoder_handle_t decoder_handle = NULL;
    esp_lv_decoder_init(&decoder_handle); // Initialize this after lvgl starts

    if (offset_x != 0 || offset_y != 0) {
      lv_display_set_offset(display_, offset_x, offset_y);
    }

    if (esp_lv_adapter_lock(10000) == ESP_OK) {
      app_init();
      esp_lv_adapter_unlock();
    }

    SetTheme(current_theme_);
  };
  // #ifdef CONFIG_USE_EXTERNAL_APP
  virtual void SetTheme(Theme *theme) override {
    // 保存到设置
    Display::SetTheme(theme);
    // 设置app的ui主题
    if (esp_lv_adapter_lock(6000) == ESP_OK) {
      app_set_theme_dark(theme->name() == "dark");
      lv_obj_set_style_text_font(lv_screen_active(), system_get_text_font(), 0);
      lv_obj_set_style_text_font(lv_layer_top(), system_get_text_font(), 0);
      lv_obj_set_style_text_font(lv_layer_sys(), system_get_text_font(), 0);
      esp_lv_adapter_unlock();
    }
  }

  virtual void SetChatMessage(const char *role, const char *content) override {
    if (role == nullptr || content == nullptr) {
      return;
    }

    if (ai_chat_floating_is_open()) {
      if (strcmp(role, "user") == 0) {
        if (esp_lv_adapter_lock(100) == ESP_OK) {
          ai_chat_floating_set_user_text(content);
          esp_lv_adapter_unlock();
        }
      } else {
        const bool reset_to_guide = (content[0] == '\0');
        const char *text = content;
        if (reset_to_guide) {
          text = GetFloatingGuideText(page_get_current_name());
        }

        if (ShouldSkipFloatingChatUpdate(text, reset_to_guide)) {
          return;
        }

        int lock_timeout_ms = reset_to_guide ? 120 : 80;
        if (esp_lv_adapter_lock(lock_timeout_ms) == ESP_OK) {
          // Ensure text layer is visible after any preview-image update.
          ai_chat_floating_set_preview_image(NULL);
          ai_chat_floating_set_chat_text(text);
          esp_lv_adapter_unlock();
          last_floating_chat_text_ = text;
        }
      }
    } else {
      if (esp_lv_adapter_lock(6000) == ESP_OK) {
        auto current_page = page_get_current_name();
        if (strcmp(current_page, "ai_chat") == 0) {
          ai_chat_set_chat_text(content);
        } else if (strcmp(current_page, "ai_chat_text") == 0) {
          ai_chat_text_set_chat_text(content);
        }
        esp_lv_adapter_unlock();
      }
    }
  }

  virtual void SetPreviewImage(std::unique_ptr<LvglImage> image) override {
    if (esp_lv_adapter_lock(6000) == ESP_OK) {
      auto current_page = page_get_current_name();
      const lv_img_dsc_t *img_dsc = image ? image->image_dsc() : NULL;
      if (ai_chat_floating_is_open() && strcmp(current_page, "camera") != 0) {
        ai_chat_floating_set_preview_image(img_dsc);
        esp_lv_adapter_unlock();
        return;
      }
      // if (strcmp(current_page, "ai_chat") == 0) {
      //   ai_chat_set_preview_image(img_dsc);
      // } else
      if (strcmp(current_page, "ai_chat_text") == 0) {
        ai_chat_text_set_preview_image(img_dsc);
      }
      esp_lv_adapter_unlock();
    }
  }

  virtual void SetEmotion(const char *emotion) override {
    struct Emotion {
      const char *icon;
      const char *text;
    };

    static const std::vector<Emotion> emotions = {
        {"😶", "neutral"},   {"🙂", "happy"},   {"😆", "laughing"},
        {"😂", "funny"},     {"😔", "sad"},     {"😠", "angry"},
        {"😭", "crying"},    {"😍", "loving"},  {"😳", "embarrassed"},
        {"😯", "surprised"}, {"😱", "shocked"}, {"🤔", "thinking"},
        {"😉", "winking"},   {"😎", "cool"},    {"😌", "relaxed"},
        {"🤤", "delicious"}, {"😘", "kissy"},   {"😏", "confident"},
        {"😴", "sleepy"},    {"😜", "silly"},   {"🙄", "confused"}};

    // 查找匹配的表情
    std::string_view emotion_view(emotion);
    auto it = std::find_if(
        emotions.begin(), emotions.end(),
        [&emotion_view](const Emotion &e) { return e.text == emotion_view; });

    if (esp_lv_adapter_lock(6000) == ESP_OK) {
      if (ai_chat_floating_is_open()) {
        if (it != emotions.end()) {
          ai_chat_floating_set_emoji(it->icon);
        } else {
          ai_chat_floating_set_emoji("😶");
        }
      } else if (strcmp(page_get_current_name(), "ai_chat_text") == 0) {
        // ai_chat_text_set_emoji(it->icon);
        // Stop any running GIF animation
        if (gif_controller_) {
          gif_controller_->Stop();
          gif_controller_.reset();
        }

        auto emoji_collection =
            static_cast<LvglTheme *>(current_theme_)->emoji_collection();
        auto image = emoji_collection != nullptr
                         ? emoji_collection->GetEmojiImage(emotion)
                         : nullptr;
        if (image == nullptr) {
          // ESP_LOGE(TAG, "image is null");
          // ai_chat_text_set_emoji(it->icon);
          if (it != emotions.end()) {
            ai_chat_text_set_emoji(it->icon);
          } else {
            ESP_LOGE(TAG, "emoji not found");
            ai_chat_text_set_emoji("");
          }
          esp_lv_adapter_unlock();
          return;
        }

        if (image->IsGif()) {
          ai_chat_text_set_gif_emoji(image->image_dsc());
          // ESP_LOGI(TAG, "GIF detected for emotion: %s", emotion);
          // Create new GIF controller
          // gif_controller_ = std::make_unique<LvglGif>(image->image_dsc());

          // if (gif_controller_->IsLoaded()) {
          //   // ESP_LOGI(TAG, "GIF loaded successfully");
          //   // Set up frame update callback
          //   gif_controller_->SetFrameCallback([this]() {
          //     // lv_image_header_t header;
          //     // lv_image_decoder_get_info(gif_controller_->image_dsc(),
          //     &header);
          //     // ESP_LOGI(TAG, "gif frame updated, header: %d",
          //     header.magic); if (esp_lv_adapter_lock(6000) == ESP_OK) {
          //       ai_chat_text_set_image_emoji(gif_controller_->image_dsc());
          //       esp_lv_adapter_unlock();
          //     }
          //   });

          //   // Set initial frame and start animation
          //   ai_chat_text_set_image_emoji(gif_controller_->image_dsc());
          //   gif_controller_->Start();
          // } else {
          //   ESP_LOGE(TAG, "Failed to load GIF for emotion: %s", emotion);
          //   gif_controller_.reset();
          // }
        } else {
          // 对于非GIF图像，直接使用image对象而不是gif_controller_
          auto img = image->image_dsc();
          if (img == nullptr) {
            ESP_LOGE(TAG, "Failed to load image for emotion: %s", emotion);
          } else {
            ai_chat_text_set_image_emoji(img);
          }
        }
      } else {
        ai_chat_set_emoji(emotion); // 直接给文本
      }
      esp_lv_adapter_unlock();
    }
  }
  virtual void ShowNotification(const std::string &notification,
                                int duration_ms) override {
    ShowNotification(notification.c_str(), duration_ms);
  }

  virtual void ShowNotification(const char *notification,
                                int duration_ms) override {
    if (esp_lv_adapter_lock(6000) == ESP_OK) {
      toast_open(duration_ms > 5000 ? 5000 : duration_ms, notification);
      esp_lv_adapter_unlock();
    }
  }

  virtual void SetStatus(const char *status) override {}

  virtual void UpdateStatusBar(bool update_all = false) override {}

  virtual void SetPowerSaveMode(bool on) override {}

  virtual bool SnapshotToJpeg(std::string &jpeg_data,
                              int quality = 80) override {
    return LvglDisplay::SnapshotToJpeg(jpeg_data, quality);
  }

  virtual bool Lock(int timeout_ms = 4000) override {
    ESP_LOGI(TAG, "Lock");
    return esp_lv_adapter_lock(timeout_ms) == ESP_OK;
  }
  virtual void Unlock() override {
    ESP_LOGI(TAG, "Unlock");
    esp_lv_adapter_unlock();
  }
  // #endif
};
