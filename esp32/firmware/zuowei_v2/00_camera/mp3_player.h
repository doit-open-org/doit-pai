#pragma once
#include "mp3_file.h"
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef int (*mp3_player_output_cb_t)(uint8_t *data, int data_size, void *arg);

void mp3_player_init(mp3_player_output_cb_t output_cb, void *output_cb_arg);

void mp3_player_play(const char *mp3_path, bool loop);

void mp3_player_pause();

void mp3_player_stop();

void mp3_player_resume();

bool mp3_player_is_playing();

bool mp3_player_is_paused();

bool mp3_player_is_stopped();

// bool mp3_player_is_finnished();

unsigned int mp3_player_get_duration();

unsigned int mp3_player_get_position();

void mp3_player_set_position(unsigned int position);

void mp3_player_deinit();

// void mp3_player_set_volume(int volume);

// int mp3_player_get_volume();

// void mp3_player_set_callback(void (*callback)(int event));

#ifdef __cplusplus
}
#endif