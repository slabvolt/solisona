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

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device_runtime.h>

#include "solisona_gatt_codec.h"
#include "solisona_zephyr.h"

LOG_MODULE_REGISTER(solisona_imu, LOG_LEVEL_INF);

#define IMU_NODE DT_NODELABEL(bmi270)

#if DT_NODE_HAS_STATUS(IMU_NODE, okay)
static const struct i2c_dt_spec imu_i2c = I2C_DT_SPEC_GET(IMU_NODE);
#define SOLISONA_HAVE_IMU 1
#if defined(CONFIG_SOLISONA_IMU_USE_DRDY_INT) && DT_NODE_HAS_PROP(IMU_NODE, int1_gpios)
static const struct gpio_dt_spec imu_int1 = GPIO_DT_SPEC_GET(IMU_NODE, int1_gpios);
#define SOLISONA_HAVE_IMU_INT1 1
#else
#define SOLISONA_HAVE_IMU_INT1 0
#endif
#else
#define SOLISONA_HAVE_IMU 0
#define SOLISONA_HAVE_IMU_INT1 0
#endif

static struct solisona_tap_detector detector;
static struct k_work drdy_work;
static struct k_work_delayable poll_work;
static struct solisona_device *imu_dev;
static void (*imu_on_state_changed)(void);
static bool using_drdy_int;

#if SOLISONA_HAVE_IMU_INT1
static struct gpio_callback imu_int1_cb;
#endif

/* Fallback polling period when INT1 DRDY is absent (100 Hz). */
#define IMU_POLL_PERIOD_MS 10

static int bmi270_read_accel_mg(int16_t *x, int16_t *y, int16_t *z)
{
#if SOLISONA_HAVE_IMU
	uint8_t raw[6];
	int rc;

	(void)pm_device_runtime_get(imu_i2c.bus);
	rc = i2c_burst_read_dt(&imu_i2c, BMI270_REG_ACC_DATA_X_LSB, raw, sizeof(raw));
	(void)pm_device_runtime_put(imu_i2c.bus);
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
	bool mutated = false;

	if (imu_dev == NULL) {
		return;
	}
	solisona_gatt_lock();
	switch (action) {
	case SOLISONA_TAP_ACTION_CYCLE_BLEND:
		solisona_device_cycle_blend_mode(imu_dev);
		mutated = true;
		break;
	case SOLISONA_TAP_ACTION_TOGGLE_SAFEMUTE:
		solisona_device_toggle_user_mute(imu_dev);
		mutated = true;
		break;
	case SOLISONA_TAP_ACTION_TOGGLE_DIAG_RECORDING:
	case SOLISONA_TAP_ACTION_SAVE_PRETRIGGER:
		/* Diagnostic recording control is wired during hardware bring-up. */
		LOG_INF("tap action %d (diagnostic recording) not wired yet", (int)action);
		break;
	default:
		break;
	}
	solisona_gatt_unlock();

	if (mutated && imu_on_state_changed != NULL) {
		imu_on_state_changed();
	}
}

static void sample_and_process(void)
{
	int16_t x = 0, y = 0, z = 0;
	uint32_t now = k_uptime_get_32();
	enum solisona_tap_event ev;

	if (bmi270_read_accel_mg(&x, &y, &z) != 0) {
		return;
	}
	ev = solisona_tap_feed(&detector, x, y, z, now);
	if (ev == SOLISONA_TAP_NONE) {
		ev = solisona_tap_tick(&detector, now);
	}
	if (ev != SOLISONA_TAP_NONE && imu_dev != NULL) {
		uint8_t tap_d, tap_t;

		solisona_gatt_lock();
		tap_d = imu_dev->comfort.tap_double;
		tap_t = imu_dev->comfort.tap_triple;
		solisona_gatt_unlock();
		apply_action(solisona_tap_action_for(ev, tap_d, tap_t));
	}
}

static void drdy_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	sample_and_process();
}

static void poll_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	sample_and_process();
	if (!using_drdy_int) {
		k_work_schedule(&poll_work, K_MSEC(IMU_POLL_PERIOD_MS));
	}
}

#if SOLISONA_HAVE_IMU_INT1
/* GPIO ISR: strictly non-blocking — zero I2C, zero mutexes, zero logging. */
static void imu_int1_isr(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
	ARG_UNUSED(port);
	ARG_UNUSED(cb);
	ARG_UNUSED(pins);
	(void)k_work_submit(&drdy_work);
}
#endif

int solisona_imu_start(struct solisona_device *dev, void (*on_state_changed)(void))
{
	imu_dev = dev;
	imu_on_state_changed = on_state_changed;
	using_drdy_int = false;
	solisona_tap_init(&detector);
	k_work_init(&drdy_work, drdy_work_handler);
	k_work_init_delayable(&poll_work, poll_handler);

#if SOLISONA_HAVE_IMU
	int rc;
	uint8_t id = 0;

	if (!i2c_is_ready_dt(&imu_i2c)) {
		LOG_WRN("BMI270 bus not ready; tap control disabled (SafeMute stays in the app)");
		return -ENODEV;
	}

	(void)pm_device_runtime_get(imu_i2c.bus);
	rc = i2c_reg_read_byte_dt(&imu_i2c, BMI270_REG_CHIP_ID, &id);
	if (rc != 0 || id != BMI270_CHIP_ID_VALUE) {
		(void)pm_device_runtime_put(imu_i2c.bus);
		LOG_WRN("BMI270 CHIP_ID mismatch (rc=%d, id=0x%02x); tap control disabled", rc, id);
		return -ENODEV;
	}

	/* Accelerometer-only low-power configuration. The BMI270 config blob
	 * upload is only needed for its feature engine, which has no tap feature. */
	rc = i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_PWR_CONF, BMI270_PWR_CONF_ADV_PS);
	if (rc == 0) {
		rc = i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_PWR_CTRL, 0x04u);
	}
	if (rc == 0) {
		rc = i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_ACC_RANGE, 0x01u); /* +/-4 g */
	}
	if (rc == 0) {
		rc = i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_ACC_CONF, 0xA8u); /* 100 Hz, avg4 */
	}

#if SOLISONA_HAVE_IMU_INT1
	if (rc == 0 && gpio_is_ready_dt(&imu_int1)) {
		int irc = i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_INT1_IO_CTRL,
						BMI270_INT1_IO_CTRL_OUT_HIGH);
		if (irc == 0) {
			irc = i2c_reg_write_byte_dt(&imu_i2c, BMI270_REG_INT_MAP_DATA,
						    BMI270_INT_MAP_DATA_DRDY_INT1);
		}
		if (irc == 0) {
			irc = gpio_pin_configure_dt(&imu_int1, GPIO_INPUT);
		}
		if (irc == 0) {
			gpio_init_callback(&imu_int1_cb, imu_int1_isr, BIT(imu_int1.pin));
			irc = gpio_add_callback(imu_int1.port, &imu_int1_cb);
		}
		if (irc == 0) {
			irc = gpio_pin_interrupt_configure_dt(&imu_int1, GPIO_INT_EDGE_TO_ACTIVE);
		}
		if (irc == 0) {
			using_drdy_int = true;
			LOG_INF("BMI270 INT1 DRDY interrupt enabled (ISR -> k_work)");
		} else {
			LOG_WRN("BMI270 INT1 setup failed (%d); falling back to polling", irc);
		}
	}
#endif
	(void)pm_device_runtime_put(imu_i2c.bus);

	if (rc != 0) {
		LOG_ERR("BMI270 init write failed (%d); tap control disabled", rc);
		return rc;
	}
#endif

	if (!using_drdy_int) {
		k_work_schedule(&poll_work, K_MSEC(IMU_POLL_PERIOD_MS));
	}
	return 0;
}
#endif /* __ZEPHYR__ */
