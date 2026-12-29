#include "style_utils.h"
 
void style_utils_set_root_style(lv_obj_t *root) {
  lv_obj_set_style_pad_all(root, 0, 0);
  lv_obj_set_style_border_width(root, 0, 0);
  lv_obj_set_style_radius(root, 0, 0);
}

void style_utils_set_main_cont_style(lv_obj_t *cont) {
  lv_obj_set_style_bg_opa(cont, 0, 0);
  lv_obj_set_style_radius(cont, 0, 0);
  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(cont, LV_HOR_RES, LV_VER_RES);
}

void style_utils_set_no_scroll(lv_obj_t *obj) {
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}
