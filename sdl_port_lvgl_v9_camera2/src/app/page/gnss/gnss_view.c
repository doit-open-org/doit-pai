#include "gnss_view.h"

#include "../style_utils.h"

#include <src/core/lv_obj.h>
#include <src/misc/lv_timer.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>

static void update_timer_cb(lv_timer_t *timer) {
  gnss_view_update(lv_timer_get_user_data(timer));
}

enum { GNSS_VIEW_PAGE_COUNT = 4 };

gnss_view_t *gnss_view_create(lv_obj_t *root) {
  gnss_view_t *view = calloc(1, sizeof(gnss_view_t));
  style_utils_set_root_style(root);

  view->cont = lv_obj_create(root);
  style_utils_set_main_cont_style(view->cont);
  lv_obj_set_style_pad_all(view->cont, 5, 0);
  lv_obj_remove_flag(view->cont, LV_OBJ_FLAG_SCROLLABLE);

  view->content = lv_label_create(view->cont);
  lv_obj_set_size(view->content, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_text_font(view->content, system_get_text_font(), 0);
  lv_obj_set_style_text_color(view->content, system_get_text_color(), 0);
  lv_obj_set_style_text_align(view->content, LV_TEXT_ALIGN_LEFT, 0);
  lv_label_set_long_mode(view->content, LV_LABEL_LONG_WRAP);

  view->timer = lv_timer_create(update_timer_cb, 500, view);
  gnss_view_update(view);
  return view;
}

void gnss_view_delete(gnss_view_t *view) {
  if (view == NULL) {
    return;
  }
  if (view->timer != NULL) {
    lv_timer_delete(view->timer);
  }
  free(view);
}

void gnss_view_update(gnss_view_t *view) {
  if (view == NULL) {
    return;
  }
  gnss_status_t status;
  lbs_status_t lbs_status;
  const bool supported = system_gnss_get_status(&status);
  const bool lbs_supported = system_lbs_get_status(&lbs_status);
  char latitude[24];
  char longitude[24];
  view->enabled = supported && status.enabled;

  if (!supported) {
    lv_label_set_text_fmt(view->content,
                          "GNSS UNAVAILABLE  %u/%u\n\n"
                          "No ML307 GNSS receiver was detected.",
                          view->page_index + 1, GNSS_VIEW_PAGE_COUNT);
    return;
  }

  if (view->page_index == 3 && lbs_supported && lbs_status.has_fix) {
    if (lbs_status.radius_m > 0) {
      lv_label_set_text_fmt(view->content,
                            "ONEOS LBS  4/4\n\n"
                            "Status: %d\n"
                            "Latitude: %.6f\n"
                            "Longitude: %.6f\n"
                            "Accuracy: %d m\n\n%s",
                            lbs_status.status, lbs_status.latitude,
                            lbs_status.longitude, lbs_status.radius_m,
                            lbs_status.description[0] ? lbs_status.description
                                                       : "No address detail");
    } else {
      lv_label_set_text_fmt(view->content,
                            "ONEOS LBS  4/4\n\n"
                            "Status: %d\n"
                            "Latitude: %.6f\n"
                            "Longitude: %.6f\n"
                            "Accuracy: unavailable\n\n"
                            "Cell-based position",
                            lbs_status.status, lbs_status.latitude,
                            lbs_status.longitude);
    }
  } else if (view->page_index == 3) {
    lv_label_set_text_fmt(view->content,
                          "ONEOS LBS  4/4\n\n"
                          "No location available\n"
                          "Status: %d\n\n"
                          "The position is cell-based when available.",
                          lbs_status.status);
  } else if (view->page_index == 1) {
    lv_label_set_text_fmt(view->content,
                          "GNSS QUALITY  2/4\n\n"
                          "Status: %s\n"
                          "Fix type: %d\n"
                          "Differential: %d\n"
                          "Used/Visible: %d/%d\n"
                          "HDOP: %.2f\nVDOP: %.2f\nPDOP: %.2f\n"
                          "Altitude: %.1f m\n"
                          "Speed: %.1f km/h\n"
                          "Course: %.1f deg",
                          status.has_fix ? "FIX" : (status.enabled ? "SEARCHING" : "DISABLED"),
                          status.fix_type, status.differential_type,
                          status.satellites, status.visible_satellites,
                          status.hdop, status.vdop, status.pdop,
                          status.altitude_m, status.speed_kmh, status.course_deg);
  } else if (view->page_index == 2) {
    lv_label_set_text_fmt(view->content,
                          "GNSS NMEA  3/4\n\n"
                          "UTC: %s %s\n\n"
                          "%s",
                          status.utc_date[0] ? status.utc_date : "--",
                          status.utc_time[0] ? status.utc_time : "--",
                          status.last_nmea[0] ? status.last_nmea : "No NMEA data");
  } else {
    if (status.has_fix) {
      snprintf(latitude, sizeof(latitude), "%.6f", status.latitude);
      snprintf(longitude, sizeof(longitude), "%.6f", status.longitude);
    } else {
      snprintf(latitude, sizeof(latitude), "--");
      snprintf(longitude, sizeof(longitude), "--");
    }
    lv_label_set_text_fmt(view->content,
                          "GNSS POSITION  1/4\n\n"
                          "Status: %s\n"
                          "Latitude: %s\n"
                          "Longitude: %s\n\n"
                          "UTC: %s %s\n"
                          "Used/Visible: %d/%d\n"
                          "Fix type: %d",
                          status.has_fix ? "FIX" : (status.enabled ? "SEARCHING" : "DISABLED"),
                          latitude, longitude,
                          status.utc_date[0] ? status.utc_date : "--",
                          status.utc_time[0] ? status.utc_time : "--",
                          status.satellites, status.visible_satellites,
                          status.fix_type);
  }
}

void gnss_view_toggle_power(gnss_view_t *view) {
  if (view == NULL) {
    return;
  }
  if (view->enabled) {
    system_gnss_stop();
  } else {
    system_gnss_start();
  }
  gnss_view_update(view);
}

void gnss_view_refresh(gnss_view_t *view) {
  if (view == NULL) {
    return;
  }
  view->page_index = 0;
  system_gnss_refresh();
  gnss_view_update(view);
}

void gnss_view_refresh_lbs(gnss_view_t *view) {
  if (view == NULL) {
    return;
  }
  // ML307N uses the modem's built-in OneOS PID. Initial configuration is cached.
  view->page_index = 3;
  system_lbs_refresh();
  gnss_view_update(view);
}

void gnss_view_page_up(gnss_view_t *view) {
  if (view == NULL) {
    return;
  }
  view->page_index = (view->page_index + GNSS_VIEW_PAGE_COUNT - 1) %
                     GNSS_VIEW_PAGE_COUNT;
  gnss_view_update(view);
}

void gnss_view_page_down(gnss_view_t *view) {
  if (view == NULL) {
    return;
  }
  view->page_index = (view->page_index + 1) % GNSS_VIEW_PAGE_COUNT;
  gnss_view_update(view);
}
