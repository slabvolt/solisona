/*
 * Solisona BMI270 software tap detector + optional Zephyr low-power polling.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include "imu_gestures.h"

#include <stddef.h>

void solisona_tap_init(struct solisona_tap_detector *t)
{
	t->baseline_mg = 1000;
	t->baseline_valid = false;
	t->in_peak = false;
	t->peak_start_ms = 0u;
	t->last_tap_ms = 0u;
	t->tap_count = 0u;
	t->have_last_tap = false;
	t->peak_threshold_mg = 450;
	t->max_peak_ms = 90u;
	t->min_gap_ms = 60u;
	t->max_gap_ms = 450u;
	t->settle_ms = 450u;
}

static int32_t magnitude_mg(int16_t x, int16_t y, int16_t z)
{
	/* Integer approximation of sqrt(x^2+y^2+z^2): max + 3/8 mid + 1/4 min.
	 * Good to a few percent and avoids floating point and libm. */
	int32_t a = x < 0 ? -(int32_t)x : (int32_t)x;
	int32_t b = y < 0 ? -(int32_t)y : (int32_t)y;
	int32_t c = z < 0 ? -(int32_t)z : (int32_t)z;
	int32_t mx, mn, mid, t;

	mx = a;
	mn = a;
	if (b > mx) {
		mx = b;
	}
	if (c > mx) {
		mx = c;
	}
	if (b < mn) {
		mn = b;
	}
	if (c < mn) {
		mn = c;
	}
	mid = a + b + c - mx - mn;
	t = mx + (mid * 3) / 8 + mn / 4;
	return t;
}

static enum solisona_tap_event register_tap(struct solisona_tap_detector *t, uint32_t t_ms)
{
	if (t->have_last_tap) {
		uint32_t gap = t_ms - t->last_tap_ms;

		if (gap < t->min_gap_ms) {
			return SOLISONA_TAP_NONE; /* ringing / bounce */
		}
		if (gap > t->max_gap_ms) {
			t->tap_count = 0u;
		}
	}
	t->tap_count++;
	t->last_tap_ms = t_ms;
	t->have_last_tap = true;
	if (t->tap_count >= 3u) {
		t->tap_count = 0u;
		t->have_last_tap = false;
		return SOLISONA_TAP_TRIPLE;
	}
	return SOLISONA_TAP_NONE;
}

enum solisona_tap_event solisona_tap_feed(struct solisona_tap_detector *t, int16_t ax_mg,
					  int16_t ay_mg, int16_t az_mg, uint32_t t_ms)
{
	int32_t mag = magnitude_mg(ax_mg, ay_mg, az_mg);
	int32_t dev;

	if (!t->baseline_valid) {
		t->baseline_mg = mag;
		t->baseline_valid = true;
		return SOLISONA_TAP_NONE;
	}
	dev = mag - t->baseline_mg;
	if (dev < 0) {
		dev = -dev;
	}

	if (!t->in_peak) {
		if (dev >= t->peak_threshold_mg) {
			t->in_peak = true;
			t->peak_start_ms = t_ms;
		} else {
			/* Track slow orientation changes (1/8 IIR). */
			t->baseline_mg += (mag - t->baseline_mg) / 8;
		}
		return SOLISONA_TAP_NONE;
	}

	if (dev < t->peak_threshold_mg / 2) {
		uint32_t width = t_ms - t->peak_start_ms;

		t->in_peak = false;
		if (width <= t->max_peak_ms) {
			return register_tap(t, t->peak_start_ms);
		}
	}
	return SOLISONA_TAP_NONE;
}

enum solisona_tap_event solisona_tap_tick(struct solisona_tap_detector *t, uint32_t now_ms)
{
	if (t->tap_count == 2u && t->have_last_tap && !t->in_peak &&
	    (now_ms - t->last_tap_ms) > t->settle_ms) {
		t->tap_count = 0u;
		t->have_last_tap = false;
		return SOLISONA_TAP_DOUBLE;
	}
	if (t->tap_count == 1u && t->have_last_tap && (now_ms - t->last_tap_ms) > t->max_gap_ms) {
		t->tap_count = 0u;
		t->have_last_tap = false;
	}
	return SOLISONA_TAP_NONE;
}

enum solisona_tap_action solisona_tap_action_for(enum solisona_tap_event ev, uint8_t tap_double,
						 uint8_t tap_triple)
{
	if (ev == SOLISONA_TAP_DOUBLE) {
		return tap_double == 1u ? SOLISONA_TAP_ACTION_CYCLE_BLEND
					: SOLISONA_TAP_ACTION_NONE;
	}
	if (ev == SOLISONA_TAP_TRIPLE) {
		switch (tap_triple) {
		case 1u:
			return SOLISONA_TAP_ACTION_TOGGLE_SAFEMUTE;
		case 2u:
			return SOLISONA_TAP_ACTION_TOGGLE_DIAG_RECORDING;
		case 3u:
			return SOLISONA_TAP_ACTION_SAVE_PRETRIGGER;
		default:
			return SOLISONA_TAP_ACTION_NONE;
		}
	}
	return SOLISONA_TAP_ACTION_NONE;
}

#if defined(__ZEPHYR__)
/* ------------------------------------------------------------------ Zephyr */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <errno.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "solisona_gatt_codec.h"

LOG_MODULE_REGISTER(solisona_imu, LOG_LEVEL_INF);

#define IMU_NODE DT_NODELABEL(bmi270)

#if DT_NODE_HAS_STATUS(IMU_NODE, okay)
static const struct i2c_dt_spec imu_i2c = I2C_DT_SPEC_GET(IMU_NODE);
#define SOLISONA_HAVE_IMU 1
#else
#define SOLISONA_HAVE_IMU 0
#endif

static struct solisona_tap_detector detector;
static struct k_work_delayable poll_work;
static struct solisona_device *imu_dev;
static void (*imu_notify)(void);

/* Low-power accelerometer-only polling at 100 Hz (proposed). 25 Hz low-power
 * mode saves current but is too coarse for tap widths under 90 ms. */
#define IMU_POLL_PERIOD_MS 10

static int bmi270_read_accel_mg(int16_t *x, int16_t *y, int16_t *z)
{
#if SOLISONA_HAVE_IMU
	uint8_t raw[6];
	int rc = i2c_burst_read_dt(&imu_i2c, BMI270_REG_ACC_DATA_X_LSB, raw, sizeof(raw));

	if (rc != 0) {
		return rc;
	}
	/* +/-4 g range: 8192 LSB/g. */
	for (int i = 0; i < 3; ++i) {
		int16_t v = (int16_t)((uint16_t)raw[2 * i] | ((uint16_t)raw[2 * i + 1] << 8));
		int16_t mg = (int16_t)(((int32_t)v * 1000) / 8192);

		if (i == 0) {
			*x = mg;
		} else if (i == 1) {
			*y = mg;
		} else {
			*z = mg;
		}
	}
	return 0;
#else
	(void)x;
	(void)y;
	(void)z;
	return -ENODEV;
#endif
}

static void apply_action(enum solisona_tap_action action)
{
	if (imu_dev == NULL) {
		return;
	}
	switch (action) {
	case SOLISONA_TAP_ACTION_CYCLE_BLEND:
		solisona_device_cycle_blend_mode(imu_dev);
		break;
	case SOLISONA_TAP_ACTION_TOGGLE_SAFEMUTE:
		solisona_device_toggle_user_mute(imu_dev);
		break;
	case SOLISONA_TAP_ACTION_TOGGLE_DIAG_RECORDING:
	case SOLISONA_TAP_ACTION_SAVE_PRETRIGGER:
		/* Diagnostic recording control is wired during hardware bring-up. */
		LOG_INF("tap action %d (diagnostic recording) not wired yet", (int)action);
		break;
	default:
		return;
	}
	if (imu_notify != NULL) {
		imu_notify();
	}
}

static void poll_handler(struct k_work *work)
{
	int16_t x = 0, y = 0, z = 0;
	uint32_t now = k_uptime_get_32();
	enum solisona_tap_event ev;

	ARG_UNUSED(work);
	if (bmi270_read_accel_mg(&x, &y, &z) == 0) {
		ev = solisona_tap_feed(&detector, x, y, z, now);
		if (ev == SOLISONA_TAP_NONE) {
			ev = solisona_tap_tick(&detector, now);
		}
		if (ev != SOLISONA_TAP_NONE && imu_dev != NULL) {
			apply_action(solisona_tap_action_for(ev, imu_dev->comfort.tap_double,
							     imu_dev->comfort.tap_triple));
		}
	}
	k_work_schedule(&poll_work, K_MSEC(IMU_POLL_PERIOD_MS));
}

int solisona_imu_start(struct solisona_device *dev, void (*notify)(void))
{
	imu_dev = dev;
	imu_notify = notify;
	solisona_tap_init(&detector);
#if SOLISONA_HAVE_IMU
	if (!i2c_is_ready_dt(&imu_i2c)) {
		LOG_WRN("BMI270 bus not ready; tap control disabled (SafeMute stays in the app)");
		return -ENODEV;
	}
	uint8_t id = 0;

	if (i2c_reg_read_byte_dt(&imu_i2c, BMI270_REG_CHIP_ID, &id) != 0 ||
	    id != BMI270_CHIP_ID_VALUE) {
		LOG_WRN("BMI270 CHIP_ID mismatch (0x%02x); tap control disabled", id);
		return -ENODEV;
	}
	/* Accelerometer-only low-power configuration. The BMI270 config blob
	 * upload is only needed for its feature engine, which has no tap feature. */
	(void)i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_PWR_CTRL, 0x04);
	(void)i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_ACC_RANGE, 0x01); /* +/-4 g */
	(void)i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_ACC_CONF, 0xA8);  /* 100 Hz, avg4 */
#endif
	k_work_init_delayable(&poll_work, poll_handler);
	k_work_schedule(&poll_work, K_MSEC(IMU_POLL_PERIOD_MS));
	return 0;
}
#endif /* __ZEPHYR__ */
