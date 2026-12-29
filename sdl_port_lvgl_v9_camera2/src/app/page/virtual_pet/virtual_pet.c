#include "virtual_pet.h"
#include "virtual_pet_key.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include <stdio.h>

static virtual_pet_t virtual_pet;

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

static void on_view_load(page_base_t *self) {
  virtual_pet.view = virtual_pet_view_create(self->root);
  virtual_pet_key_bind_view(virtual_pet.view);
  statusbar_appear(false);
  printf("virtual_pet页面，加载:page:%p, view:%p\n", self, virtual_pet.view);
}

static void on_view_did_load(page_base_t *self) { (void)self; }

static void on_view_will_appear(page_base_t *self) { (void)self; }

static void on_view_did_appear(page_base_t *self) {
  (void)self;
  virtual_pet_key_bind_view(virtual_pet.view);
  virtual_pet_key_event_init();
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
  if (virtual_pet.view) {
    virtual_pet_view_start_game(virtual_pet.view);
  }
}

static void on_view_will_disappear(page_base_t *self) {
  (void)self;
  virtual_pet_key_event_deinit();
}

static void on_view_did_disappear(page_base_t *self) {
  (void)self;
  system_set_ai_chat_state(AI_CHAT_STATE_IDLE);
}

static void on_view_did_unload(page_base_t *self) {
  (void)self;
  virtual_pet_view_delete(virtual_pet.view);
  virtual_pet.view = NULL;
  virtual_pet_key_bind_view(NULL);
  printf("Virtual_pet页面，卸载:page:%p\n", self);
}

static page_vtable_t page_param = {
    .on_custom_attr_config = on_custom_attr_config,
    .on_view_load = on_view_load,
    .on_view_did_load = on_view_did_load,
    .on_view_will_appear = on_view_will_appear,
    .on_view_did_appear = on_view_did_appear,
    .on_view_will_disappear = on_view_will_disappear,
    .on_view_did_disappear = on_view_did_disappear,
    .on_view_did_unload = on_view_did_unload,
};

page_vtable_t *virtual_pet_create(const char *name) {
  virtual_pet.page_param = &page_param;
  virtual_pet.name = name;
  return &page_param;
}
