/*
 * Shared declarations for the Zephyr-side Solisona modules.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef SOLISONA_ZEPHYR_H
#define SOLISONA_ZEPHYR_H

#include <stdbool.h>
#include <stdint.h>

#include "solisona_gatt_codec.h"

/* solisona_gatt_service.c */
void solisona_gatt_init(uint8_t ear_side);
void solisona_gatt_register_state_cb(void (*cb)(void));
int solisona_gatt_restore_nvs(void);
/* Non-blocking: schedules workqueue job for output-gate update, NVS save, and GATT notify. */
void solisona_gatt_schedule_post_write(void);
/* Sends GATT notifications from thread/workqueue context only (never ISR). */
void solisona_gatt_notify_all(void);
struct solisona_device *solisona_gatt_device(void);
void solisona_gatt_lock(void);
void solisona_gatt_unlock(void);

/* hap_binaural.c */
int solisona_hap_init(uint8_t ear_side);
int solisona_hap_start_advertising(void);
void solisona_hap_set_sirk(const uint8_t sirk[16]);
/* HAS preset index 1..4 -> Solisona preset 0..3. Returns 0 on success. */
int solisona_hap_select_preset_index(uint8_t has_index);

/* imu_gestures.c */
int solisona_imu_start(struct solisona_device *dev, void (*on_state_changed)(void));

/* main.c: drive DSP_PD_N. powered_down = true holds the ADAU1787 in power-down. */
void solisona_safemute_hw(bool powered_down);

#endif /* SOLISONA_ZEPHYR_H */
