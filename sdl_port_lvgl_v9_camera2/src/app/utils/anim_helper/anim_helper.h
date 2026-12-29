#include <src/core/lv_obj_pos.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_types.h>
typedef struct {
  uint32_t start_time;
  lv_obj_t *obj;
  lv_anim_exec_xcb_t exec_cb;
  int32_t start;
  int32_t end;
  uint16_t duration;
  lv_anim_path_cb_t path_cb;
  bool early_apply;
} lv_anim_timeline_wrapper_t;

void lv_anim_timeline_add_wrapper(lv_anim_timeline_t *at,
                                  const lv_anim_timeline_wrapper_t *wrapper);

#define LV_ANIM_EXEC(attr) (lv_anim_exec_xcb_t) lv_obj_set_##attr

#define LV_ANIM_TIMELINE_WRAPPER_END {0, NULL}
