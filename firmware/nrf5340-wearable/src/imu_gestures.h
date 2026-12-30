/*
 * Solisona BMI270 software tap detector (double / triple tap). Portable C11.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * The BMI270 datasheet (BST-BMI270-DS000-08 rev 1.6) lists motion, wrist and
 * activity features but NO tap detector, so taps are classified here on the
 * nRF5340 from low-power accelerometer samples (docs/hardware-wearable-revA.md
 * section 11.2). This is a scaffold detector: thresholds are starting points to
 * tune on hardware.
 */
#ifndef SOLISONA_IMU_GESTURES_H
#define SOLISONA_IMU_GESTURES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BMI270_I2C_ADDR_7BIT 0x68u
#define BMI270_REG_CHIP_ID 0x00u
#define BMI270_CHIP_ID_VALUE 0x24u
#define BMI270_REG_ACC_DATA_X_LSB 0x0Cu
#define BMI270_REG_ACC_CONF 0x40u
#define BMI270_REG_ACC_RANGE 0x41u
#define BMI270_REG_PWR_CONF 0x7Cu
#define BMI270_REG_PWR_CTRL 0x7Du
#define BMI270_REG_PWR_CONF 0x7Cu
#define BMI270_REG_INT1_IO_CTRL 0x53u
#define BMI270_REG_INT_MAP_DATA 0x58u

/* BMI270_REG_INT1_IO_CTRL: push-pull (0), active-high (bit1), output enable (bit3) = 0x0A */
#define BMI270_INT1_IO_CTRL_OUT_HIGH 0x0Au
/* BMI270_REG_INT_MAP_DATA: map data-ready interrupt to INT1 (bit2) */
#define BMI270_INT_MAP_DATA_DRDY_INT1 0x04u
/* BMI270_REG_PWR_CONF: adv_power_save=1 (bit0), fifo_self_wake_up=0 */
#define BMI270_PWR_CONF_ADV_PS 0x01u

enum solisona_tap_event {
	SOLISONA_TAP_NONE = 0,
	SOLISONA_TAP_DOUBLE = 2,
	SOLISONA_TAP_TRIPLE = 3,
};

enum solisona_tap_action {
	SOLISONA_TAP_ACTION_NONE = 0,
	SOLISONA_TAP_ACTION_CYCLE_BLEND = 1,
	SOLISONA_TAP_ACTION_TOGGLE_SAFEMUTE = 2,
	SOLISONA_TAP_ACTION_TOGGLE_DIAG_RECORDING = 3,
	SOLISONA_TAP_ACTION_SAVE_PRETRIGGER = 4,
};

struct solisona_tap_detector {
	int32_t baseline_mg;       /* slow gravity/orientation estimate of |a| */
	bool baseline_valid;
	bool in_peak;
	uint32_t peak_start_ms;
	uint32_t last_tap_ms;
	uint8_t tap_count;
	bool have_last_tap;
	/* Tunables */
	int32_t peak_threshold_mg; /* deviation from baseline that starts a tap */
	uint32_t max_peak_ms;      /* longer excursions are bumps, not taps */
	uint32_t min_gap_ms;       /* refractory time between taps */
	uint32_t max_gap_ms;       /* max time between taps of one gesture */
	uint32_t settle_ms;        /* wait after the last tap before deciding double */
};

void solisona_tap_init(struct solisona_tap_detector *t);

/* Feed one accelerometer sample (mg) with a millisecond timestamp.
 * Returns SOLISONA_TAP_TRIPLE as soon as the third tap lands. */
enum solisona_tap_event solisona_tap_feed(struct solisona_tap_detector *t, int16_t ax_mg,
					  int16_t ay_mg, int16_t az_mg, uint32_t t_ms);

/* Call periodically: emits SOLISONA_TAP_DOUBLE once the settle window passes
 * after exactly two taps. */
enum solisona_tap_event solisona_tap_tick(struct solisona_tap_detector *t, uint32_t now_ms);

/* Map an event to the action configured in 0x0008 (tap_double / tap_triple). */
enum solisona_tap_action solisona_tap_action_for(enum solisona_tap_event ev, uint8_t tap_double,
						 uint8_t tap_triple);

#ifdef __cplusplus
}
#endif

#endif /* SOLISONA_IMU_GESTURES_H */
