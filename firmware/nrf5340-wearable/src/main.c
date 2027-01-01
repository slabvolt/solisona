/*
 * Solisona Stage 2 nRF5340 wearable firmware: boot sequence.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 *   1. SafeMute active: DSP_PD_N held low (ADAU1787 powered down), state = boot muted
 *   2. Release DSP_PD_N and load the ADAU1787 register image (DAC0 muted at reset)
 *   3. Restore the persisted profile from NVS (output state is never restored)
 *   4. Start BLE: HAP / CSIP binaural set + Solisona Control Service
 *   5. Confirm MCUboot image once critical init succeeds; sleep in tickless idle.
 *   6. Unmute ONLY after an explicit Arm with a valid calibration, a loaded
 *      fitting and an MPO-clamped ceiling (<= 110.0 dB SPL). Never at boot.
 */
#include <errno.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device_runtime.h>
#if defined(CONFIG_BOOTLOADER_MCUBOOT)
#include <zephyr/dfu/mcuboot.h>
#endif

#include "adau1787_loader.h"
#include "solisona_zephyr.h"

LOG_MODULE_REGISTER(solisona_main, LOG_LEVEL_INF);

/* Build-time ear side: Kconfig CONFIG_SOLISONA_EAR_RIGHT or legacy CMake macro. */
#if defined(CONFIG_SOLISONA_EAR_RIGHT) || defined(SOLISONA_BUILD_EAR_RIGHT)
#define SOLISONA_BUILD_EAR SOLISONA_EAR_RIGHT
#else
#define SOLISONA_BUILD_EAR SOLISONA_EAR_LEFT
#endif

static const struct gpio_dt_spec dsp_pd = GPIO_DT_SPEC_GET(DT_NODELABEL(solisona_dsp_pd), gpios);

#if DT_NODE_HAS_STATUS(DT_NODELABEL(adau1787_spi), okay)
#define SOLISONA_ADAU_USE_SPI 1
static const struct spi_dt_spec adau_spi = SPI_DT_SPEC_GET(
	DT_NODELABEL(adau1787_spi),
	SPI_OP_MODE_MASTER | SPI_WORD_SET(8) | SPI_TRANSFER_MSB, 0);
#else
#define SOLISONA_ADAU_USE_SPI 0
static const struct i2c_dt_spec adau_i2c = I2C_DT_SPEC_GET(DT_NODELABEL(adau1787));
#endif

void solisona_safemute_hw(bool powered_down)
{
	if (gpio_is_ready_dt(&dsp_pd)) {
		/* GPIO_ACTIVE_LOW: logical 1 drives the pin low = powered down. */
		(void)gpio_pin_set_dt(&dsp_pd, powered_down ? 1 : 0);
	}
}

static bool adau_bus_is_ready(void)
{
#if SOLISONA_ADAU_USE_SPI
	return spi_is_ready_dt(&adau_spi);
#else
	return i2c_is_ready_dt(&adau_i2c);
#endif
}

static int adau_bus_write(void *ctx, uint16_t reg, const uint8_t *data, size_t len)
{
	ARG_UNUSED(ctx);
	if (len > 64u) {
		return -EINVAL;
	}
#if SOLISONA_ADAU_USE_SPI
	uint8_t frame[4 + 64];
	int n = adau1787_spi_frame_write(reg, data, len, frame, sizeof(frame));
	struct spi_buf tx_buf = {.buf = frame, .len = (size_t)n};
	struct spi_buf_set tx = {.buffers = &tx_buf, .count = 1};
	int rc;

	if (n < 0) {
		return -EINVAL;
	}
	(void)pm_device_runtime_get(adau_spi.bus);
	rc = spi_write_dt(&adau_spi, &tx);
	(void)pm_device_runtime_put(adau_spi.bus);
	return rc;
#else
	uint8_t frame[4 + 64];
	int n = adau1787_i2c_frame_write(ADAU1787_I2C_ADDR_7BIT, reg, data, len, &frame[1],
					 sizeof(frame) - 1u);
	int rc;

	if (n < 0) {
		return -EINVAL;
	}
	/* i2c_write_dt sends the 7-bit address itself; skip the address byte. */
	(void)pm_device_runtime_get(adau_i2c.bus);
	rc = i2c_write_dt(&adau_i2c, &frame[2], (uint32_t)(n - 1));
	(void)pm_device_runtime_put(adau_i2c.bus);
	return rc;
#endif
}

static int adau_bus_read(void *ctx, uint16_t reg, uint8_t *data, size_t len)
{
	ARG_UNUSED(ctx);
	if (len > 64u) {
		return -EINVAL;
	}
#if SOLISONA_ADAU_USE_SPI
	uint8_t hdr[4];
	uint8_t rx_hdr[4];
	int n = adau1787_spi_frame_read_header(reg, hdr, sizeof(hdr));
	struct spi_buf tx_bufs[2] = {
		{.buf = hdr, .len = sizeof(hdr)},
		{.buf = NULL, .len = len},
	};
	struct spi_buf rx_bufs[2] = {
		{.buf = rx_hdr, .len = sizeof(rx_hdr)},
		{.buf = data, .len = len},
	};
	struct spi_buf_set tx = {.buffers = tx_bufs, .count = 2};
	struct spi_buf_set rx = {.buffers = rx_bufs, .count = 2};
	int rc;

	if (n != 4) {
		return -EINVAL;
	}
	(void)pm_device_runtime_get(adau_spi.bus);
	rc = spi_transceive_dt(&adau_spi, &tx, &rx);
	(void)pm_device_runtime_put(adau_spi.bus);
	return rc;
#else
	uint8_t sub[2] = {(uint8_t)(reg >> 8), (uint8_t)(reg & 0xFFu)};
	int rc;

	(void)pm_device_runtime_get(adau_i2c.bus);
	rc = i2c_write_read_dt(&adau_i2c, sub, sizeof(sub), data, (uint32_t)len);
	(void)pm_device_runtime_put(adau_i2c.bus);
	return rc;
#endif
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

/* Runs on system workqueue via solisona_gatt_register_state_cb (never in BLE RX or ISR). */
static int last_allowed = -1;

static void output_gate_update(void)
{
	struct solisona_device *d = solisona_gatt_device();
	struct solisona_device snap;
	struct adau1787_dsp_bank bank;
	bool allowed;
	bool fault;
	int sync_rc;

	solisona_gatt_lock();

	snap = *d;
	allowed = solisona_device_output_allowed(d);
	fault = d->fault_active;
	solisona_gatt_unlock();

	/* Run ADAU1787 Q1.23 safeload strictly on system workqueue, outside dev_lock. */
	sync_rc = solisona_dsp_sync_work(&snap, &adau_bus, &bank);
	solisona_gatt_lock();
	d->dsp_reg_map_version = snap.dsp_reg_map_version;
	d->dsp_bank_crc32 = snap.dsp_bank_crc32;
	d->dsp_mpo_clamped = snap.dsp_mpo_clamped;
	d->dsp_synced = snap.dsp_synced;
	if (sync_rc == ADAU1787_OK) {
		d->dsp_reload_fitting = false;
		d->dsp_update_mpo = false;
	}
	solisona_gatt_unlock();

	if (fault) {
		solisona_safemute_hw(true);
	}
	if (last_allowed == (int)allowed) {
		return; /* only ramp on a state change */
	}
	last_allowed = (int)allowed;

	if (allowed) {
		(void)adau1787_unmute_gated(&adau_bus, &snap, 2u);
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
	solisona_gatt_register_state_cb(output_gate_update);
	d = solisona_gatt_device();
	LOG_INF("boot: SafeMute active, output state %u (boot muted)", d->output_state);

	/* 2. ADAU1787 register image. */
	solisona_safemute_hw(false);
	k_msleep(5);
	if (!adau_bus_is_ready()) {
		LOG_ERR("ADAU1787 control bus not ready");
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
			err = adau1787_load_filterbank_safeload(&adau_bus);
			if (err != ADAU1787_OK) {
				LOG_ERR("ADAU1787 Q5.23 filterbank safeload failed (%d)", err);
				d->dsp_fault_flags |= 0x0004u;
				d->fault_active = true;
			} else {
				LOG_INF("ADAU1787 image (%u records) + Q5.23 filterbank loaded, DAC muted",
					st.records);
			}
		}
	}
	if (d->fault_active) {
		d->output_state = SOLISONA_OUT_SAFEMUTE_FAULT;
		solisona_safemute_hw(true);
	}

	/* 3. Persisted profile (fitting, blend, comfort, MPO, calibration, SIRK). */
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
#if defined(CONFIG_SOLISONA_DEV_FIXED_PASSKEY)
	LOG_WRN("BENCH ONLY: fixed BLE passkey enabled via Kconfig");
	(void)bt_passkey_set((unsigned int)CONFIG_SOLISONA_DEV_PASSKEY_VALUE);
#endif

	err = solisona_hap_init(SOLISONA_BUILD_EAR);
	if (err != 0) {
		LOG_ERR("HAP/CSIP init failed (%d)", err);
	}
	err = solisona_hap_start_advertising();
	if (err != 0) {
		LOG_ERR("advertising failed (%d)", err);
	}

	(void)solisona_imu_start(d, solisona_gatt_schedule_post_write);

	/* 5. Confirm MCUboot image once critical init passes (prevents bad OTA lock-in). */
#if defined(CONFIG_BOOTLOADER_MCUBOOT)
	if (!boot_is_img_confirmed()) {
		err = boot_write_img_confirmed();
		if (err != 0) {
			LOG_ERR("MCUboot image confirm failed (%d)", err);
		} else {
			LOG_INF("MCUboot image confirmed");
		}
	}
#endif

	/* 6. Stay muted; all state transitions run immediately on system workqueue. */
	output_gate_update();
	LOG_INF("boot complete: output %s",
		solisona_device_output_allowed(d) ? "allowed" : "muted");

	/* Yield forever so the SoC enters tickless idle between BLE / IMU interrupts. */
	k_sleep(K_FOREVER);
	return 0;
}
