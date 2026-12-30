/*
 * Solisona Stage 2 nRF5340 wearable firmware: boot sequence.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 *   1. SafeMute active: DSP_PD_N held low (ADAU1787 powered down), state = boot muted
 *   2. Release DSP_PD_N and load the ADAU1787 register image (DAC0 muted at reset)
 *   3. Restore the persisted profile from NVS (output state is never restored)
 *   4. Start BLE: HAP / CSIP binaural set + Solisona Control Service
 *   5. Unmute ONLY after an explicit Arm with a valid calibration, a loaded
 *      fitting and an MPO-clamped ceiling (<= 110.0 dB SPL). Never at boot.
 */
#include <errno.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "adau1787_loader.h"
#include "solisona_zephyr.h"

LOG_MODULE_REGISTER(solisona_main, LOG_LEVEL_INF);

/* Build-time ear side. Left by default; right-ear builds set SOLISONA_BUILD_EAR_RIGHT. */
#if defined(SOLISONA_BUILD_EAR_RIGHT)
#define SOLISONA_BUILD_EAR SOLISONA_EAR_RIGHT
#else
#define SOLISONA_BUILD_EAR SOLISONA_EAR_LEFT
#endif

/* Fixed per-device passkey printed on the pairing card (spec section 5).
 * Placeholder for bring-up; provision per device before any real use. */
#define SOLISONA_BRINGUP_PASSKEY 123456u

static const struct gpio_dt_spec dsp_pd = GPIO_DT_SPEC_GET(DT_NODELABEL(solisona_dsp_pd), gpios);
static const struct i2c_dt_spec adau_i2c = I2C_DT_SPEC_GET(DT_NODELABEL(adau1787));

void solisona_safemute_hw(bool powered_down)
{
	if (gpio_is_ready_dt(&dsp_pd)) {
		/* GPIO_ACTIVE_LOW: logical 1 drives the pin low = powered down. */
		(void)gpio_pin_set_dt(&dsp_pd, powered_down ? 1 : 0);
	}
}

static int adau_bus_write(void *ctx, uint16_t reg, const uint8_t *data, size_t len)
{
	uint8_t frame[4 + 64];
	int n;

	ARG_UNUSED(ctx);
	if (len > 64u) {
		return -EINVAL;
	}
	n = adau1787_i2c_frame_write(ADAU1787_I2C_ADDR_7BIT, reg, data, len, &frame[1],
				     sizeof(frame) - 1u);
	if (n < 0) {
		return -EINVAL;
	}
	/* i2c_write_dt sends the 7-bit address itself; skip the address byte. */
	return i2c_write_dt(&adau_i2c, &frame[2], (uint32_t)(n - 1));
}

static int adau_bus_read(void *ctx, uint16_t reg, uint8_t *data, size_t len)
{
	uint8_t sub[2] = {(uint8_t)(reg >> 8), (uint8_t)(reg & 0xFFu)};

	ARG_UNUSED(ctx);
	return i2c_write_read_dt(&adau_i2c, sub, sizeof(sub), data, (uint32_t)len);
}

static void adau_bus_delay(void *ctx, uint32_t ms)
{
	ARG_UNUSED(ctx);
	k_msleep(ms);
}

static const struct adau1787_bus adau_bus = {
	.write = adau_bus_write,
	.read = adau_bus_read,
	.delay_ms = adau_bus_delay,
	.ctx = NULL,
};

/*
 * Boot register image: [addr_hi][addr_lo][len][data...].
 * Placeholder until the SigmaStudio export for the Solisona DSP program exists.
 * It only makes sure DAC0 stays muted (DAC_CTRL2 bit 6) after power-up.
 */
static const uint8_t boot_image[] = {
	0xC0, 0x3B, 0x01, ADAU1787_DAC_CTRL2_RESET,
};

static void pairing_passkey_display(struct bt_conn *conn, unsigned int passkey)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(passkey);
}

static void pairing_cancel(struct bt_conn *conn)
{
	ARG_UNUSED(conn);
	LOG_INF("pairing cancelled");
}

static struct bt_conn_auth_cb auth_cb = {
	.passkey_display = pairing_passkey_display,
	.cancel = pairing_cancel,
};

/* Called after any state change. Unmutes the DAC only when the safety gate passes. */
static int last_allowed = -1;

static void output_gate_update(void)
{
	struct solisona_device *d = solisona_gatt_device();
	bool allowed;

	solisona_gatt_lock();
	allowed = solisona_device_output_allowed(d);
	solisona_gatt_unlock();

	if (last_allowed == (int)allowed) {
		return; /* only ramp on a state change */
	}
	last_allowed = (int)allowed;

	if (allowed) {
		(void)adau1787_unmute_ramp_up(&adau_bus, 2u);
	} else {
		(void)adau1787_safemute_ramp_down(&adau_bus, 2u);
	}
}

int main(void)
{
	struct solisona_device *d;
	struct adau1787_image_stats st;
	int err;

	/* 1. SafeMute active before anything else. */
	if (gpio_is_ready_dt(&dsp_pd)) {
		(void)gpio_pin_configure_dt(&dsp_pd, GPIO_OUTPUT_ACTIVE);
	}
	solisona_safemute_hw(true);
	solisona_gatt_init(SOLISONA_BUILD_EAR);
	d = solisona_gatt_device();
	LOG_INF("boot: SafeMute active, output state %u (boot muted)", d->output_state);

	/* 2. ADAU1787 register image. */
	solisona_safemute_hw(false);
	k_msleep(5);
	if (!i2c_is_ready_dt(&adau_i2c)) {
		LOG_ERR("ADAU1787 I2C bus not ready");
		d->dsp_fault_flags |= 0x0001u;
		d->fault_active = true;
	} else {
		err = adau1787_image_load(&adau_bus, boot_image, sizeof(boot_image), &st);
		if (err != 0) {
			LOG_ERR("ADAU1787 image load failed (%d)", err);
			d->dsp_fault_flags |= 0x0002u;
			d->fault_active = true;
		} else {
			(void)adau1787_hard_mute(&adau_bus);
			LOG_INF("ADAU1787 image loaded (%u records), DAC muted", st.records);
		}
	}
	if (d->fault_active) {
		d->output_state = SOLISONA_OUT_SAFEMUTE_FAULT;
		solisona_safemute_hw(true);
	}

	/* 3. Persisted profile (fitting, blend, comfort, MPO, calibration). */
	err = solisona_gatt_restore_nvs();
	if (err != 0) {
		LOG_WRN("settings restore failed (%d); using defaults", err);
	}
	if (!d->fault_active) {
		d->output_state = SOLISONA_OUT_BOOT_MUTED;
	}
	d->was_armed = false;

	/* 4. BLE. */
	err = bt_enable(NULL);
	if (err != 0) {
		LOG_ERR("bt_enable failed (%d)", err);
		return 0;
	}
	(void)bt_conn_auth_cb_register(&auth_cb);
	bt_passkey_set(SOLISONA_BRINGUP_PASSKEY);

	err = solisona_hap_init(SOLISONA_BUILD_EAR);
	if (err != 0) {
		LOG_ERR("HAP/CSIP init failed (%d)", err);
	}
	err = solisona_hap_start_advertising();
	if (err != 0) {
		LOG_ERR("advertising failed (%d)", err);
	}

	(void)solisona_imu_start(d, solisona_gatt_notify_all);

	/* 5. Stay muted. The output gate is re-evaluated when the app arms the ear. */
	output_gate_update();
	LOG_INF("boot complete: output %s",
		solisona_device_output_allowed(d) ? "allowed" : "muted");

	while (true) {
		k_sleep(K_SECONDS(10));
		output_gate_update();
	}
	return 0;
}
