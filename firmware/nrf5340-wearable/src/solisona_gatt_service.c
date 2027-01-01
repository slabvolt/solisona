/*
 * Solisona Control Service (Zephyr GATT server).
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Service 557397ea-0000-463c-8dcf-d3ef99a1577e, characteristics 0x0001..0x0008.
 * All packet parsing, validation, CRC, Long Write reassembly and Write: 0
 * masking are handled by the portable solisona_gatt_codec.c.
 *
 * Threading & BLE callback discipline (zephyr-bluetooth-le):
 *   - GATT write callbacks NEVER perform blocking NVS flash I/O, I2C/SPI DSP
 *     transfers, or synchronous notification bursts. They validate and update
 *     in-RAM state under dev_lock, then submit post_write_work to the system
 *     workqueue.
 *   - NVS writes snapshot state under dev_lock and release the mutex BEFORE
 *     calling settings_save_one(), so BLE reads never block on flash erases.
 */
#include <errno.h>
#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include "solisona_gatt_codec.h"
#include "solisona_zephyr.h"

LOG_MODULE_REGISTER(solisona_gatt, LOG_LEVEL_INF);

#define SOLISONA_UUID(id) \
	BT_UUID_128_ENCODE(0x557397ea, (id), 0x463c, 0x8dcf, 0xd3ef99a1577e)

static struct bt_uuid_128 uuid_svc = BT_UUID_INIT_128(SOLISONA_UUID(0x0000));
static struct bt_uuid_128 uuid_status = BT_UUID_INIT_128(SOLISONA_UUID(0x0001));
static struct bt_uuid_128 uuid_control = BT_UUID_INIT_128(SOLISONA_UUID(0x0002));
static struct bt_uuid_128 uuid_mpo = BT_UUID_INIT_128(SOLISONA_UUID(0x0003));
static struct bt_uuid_128 uuid_fitting = BT_UUID_INIT_128(SOLISONA_UUID(0x0004));
static struct bt_uuid_128 uuid_sync = BT_UUID_INIT_128(SOLISONA_UUID(0x0005));
static struct bt_uuid_128 uuid_raw = BT_UUID_INIT_128(SOLISONA_UUID(0x0006));
static struct bt_uuid_128 uuid_blend = BT_UUID_INIT_128(SOLISONA_UUID(0x0007));
static struct bt_uuid_128 uuid_comfort = BT_UUID_INIT_128(SOLISONA_UUID(0x0008));
static struct bt_uuid_128 uuid_dsp_state = BT_UUID_INIT_128(SOLISONA_UUID(0x0009));

static struct solisona_device dev;
static struct k_mutex dev_lock;
static struct solisona_lw_buf fitting_lw;
static void (*state_changed_cb)(void);

static struct k_work post_write_work;
static struct k_work restart_adv_work;

/* Writes that change sound or safety need an encrypted, MITM-authenticated bond. */
#define PERM_READ_STATUS (BT_GATT_PERM_READ_ENCRYPT)
#define PERM_WRITE_MITM (BT_GATT_PERM_WRITE_AUTHEN)

struct solisona_device *solisona_gatt_device(void)
{
	return &dev;
}

void solisona_gatt_register_state_cb(void (*cb)(void))
{
	state_changed_cb = cb;
}

void solisona_gatt_lock(void)
{
	k_mutex_lock(&dev_lock, K_FOREVER);
}

void solisona_gatt_unlock(void)
{
	k_mutex_unlock(&dev_lock);
}

/* ------------------------------------------------------------- persistence */

struct persist_blob {
	uint16_t mpo_requested_dspl;
	int16_t coupler_offset_ddb;
	uint8_t calibration_valid;
	uint8_t active_preset;
	int8_t fine_tune_gain_db_x2;
	int8_t fine_tune_brightness_db_x2;
	uint8_t blend[SOLISONA_BLEND_LEN];
	uint8_t comfort[SOLISONA_COMFORT_LEN];
};

static int persist_save_settings_snapshot(const struct persist_blob *b)
{
	return settings_save_one("solisona/cfg", b, sizeof(*b));
}

static int persist_save_fitting_snapshot(const uint8_t buf[SOLISONA_FITTING_LEN])
{
	return settings_save_one("solisona/fit", buf, SOLISONA_FITTING_LEN);
}

static int solisona_settings_set(const char *name, size_t len, settings_read_cb read_cb,
				 void *cb_arg)
{
	if (strcmp(name, "cfg") == 0 && len == sizeof(struct persist_blob)) {
		struct persist_blob b;

		if (read_cb(cb_arg, &b, sizeof(b)) < 0) {
			return -EIO;
		}
		if (b.mpo_requested_dspl >= SOLISONA_MIN_MPO_DSPL &&
		    b.mpo_requested_dspl <= SOLISONA_MAX_MPO_DSPL) {
			dev.mpo_requested_dspl = b.mpo_requested_dspl;
		}
		dev.coupler_offset_ddb = b.coupler_offset_ddb;
		dev.calibration_valid = b.calibration_valid != 0u;
		if (b.active_preset <= 3u) {
			dev.active_preset = b.active_preset;
		}
		if (b.fine_tune_gain_db_x2 >= SOLISONA_MIN_FINE_TUNE_X2 &&
		    b.fine_tune_gain_db_x2 <= SOLISONA_MAX_FINE_TUNE_X2) {
			dev.fine_tune_gain_db_x2 = b.fine_tune_gain_db_x2;
		}
		if (b.fine_tune_brightness_db_x2 >= SOLISONA_MIN_FINE_TUNE_X2 &&
		    b.fine_tune_brightness_db_x2 <= SOLISONA_MAX_FINE_TUNE_X2) {
			dev.fine_tune_brightness_db_x2 = b.fine_tune_brightness_db_x2;
		}
		dev.dsp_reload_fitting = true;
		(void)solisona_apply_blend_write(&dev, b.blend, sizeof(b.blend));
		(void)solisona_apply_comfort_write(&dev, b.comfort, sizeof(b.comfort));
		return 0;
	}
	if (strcmp(name, "fit") == 0 && len == SOLISONA_FITTING_LEN) {
		uint8_t buf[SOLISONA_FITTING_LEN];
		struct solisona_fitting f;

		if (read_cb(cb_arg, buf, sizeof(buf)) < 0) {
			return -EIO;
		}
		buf[1] = SOLISONA_FIT_STAGE;
		solisona_append_crc16_le(buf, SOLISONA_FITTING_LEN - 2u);
		if (solisona_decode_fitting(buf, sizeof(buf), &f) == SOLISONA_OK) {
			dev.fitting = f;
			dev.fitting.operation = SOLISONA_FIT_READ;
			dev.fitting_loaded = true;
		} else {
			LOG_WRN("stored fitting rejected; keeping default, output stays muted");
		}
		return 0;
	}
	if (strcmp(name, "sirk") == 0 && len == 16u) {
		uint8_t sirk[16];

		if (read_cb(cb_arg, sirk, sizeof(sirk)) < 0) {
			return -EIO;
		}
		solisona_hap_set_sirk(sirk);
		return 0;
	}
	return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(solisona, "solisona", NULL, solisona_settings_set, NULL, NULL);

/* Restore persisted profile. Output state is never restored: every boot is muted. */
int solisona_gatt_restore_nvs(void)
{
	int rc = settings_subsys_init();

	if (rc != 0) {
		return rc;
	}
	rc = settings_load_subtree("solisona");
	solisona_gatt_lock();
	dev.output_state = SOLISONA_OUT_BOOT_MUTED;
	dev.was_armed = false;
	dev.persist_fitting = false;
	dev.persist_settings = false;
	solisona_gatt_unlock();
	return rc;
}

/* Runs on system workqueue: never inside BLE RX callback or ISR. */
static void post_write_work_handler(struct k_work *work)
{
	bool save_fit = false;
	bool save_cfg = false;
	uint8_t fit_buf[SOLISONA_FITTING_LEN];
	struct persist_blob cfg_blob;

	ARG_UNUSED(work);

	/* 1. Apply hardware output-gate update (SafeMute / Arm) immediately. */
	if (state_changed_cb != NULL) {
		state_changed_cb();
	}

	/* 2. Snapshot persistence payloads under lock, then release before NVS flash I/O. */
	solisona_gatt_lock();
	if (dev.persist_fitting) {
		struct solisona_fitting f = dev.fitting;

		f.operation = SOLISONA_FIT_READ;
		(void)solisona_encode_fitting(&f, fit_buf, sizeof(fit_buf));
		dev.persist_fitting = false;
		save_fit = true;
	}
	if (dev.persist_settings) {
		struct solisona_blend bl = dev.blend;
		struct solisona_comfort cf = dev.comfort;

		cfg_blob.mpo_requested_dspl = dev.mpo_requested_dspl;
		cfg_blob.coupler_offset_ddb = dev.coupler_offset_ddb;
		cfg_blob.calibration_valid = dev.calibration_valid ? 1u : 0u;
		cfg_blob.active_preset = dev.active_preset;
		cfg_blob.fine_tune_gain_db_x2 = dev.fine_tune_gain_db_x2;
		cfg_blob.fine_tune_brightness_db_x2 = dev.fine_tune_brightness_db_x2;
		(void)solisona_encode_blend_write(&bl, cfg_blob.blend, sizeof(cfg_blob.blend));
		(void)solisona_encode_comfort_write(&cf, cfg_blob.comfort, sizeof(cfg_blob.comfort));
		dev.persist_settings = false;
		save_cfg = true;
	}
	solisona_gatt_unlock();

	if (save_fit) {
		int rc = persist_save_fitting_snapshot(fit_buf);

		if (rc != 0) {
			LOG_ERR("NVS fitting save failed (%d)", rc);
		}
	}
	if (save_cfg) {
		int rc = persist_save_settings_snapshot(&cfg_blob);

		if (rc != 0) {
			LOG_ERR("NVS settings save failed (%d)", rc);
		}
	}

	/* 3. Notify subscribed GATT clients. */
	solisona_gatt_notify_all();
}

void solisona_gatt_schedule_post_write(void)
{
	(void)k_work_submit(&post_write_work);
}

static void restart_adv_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	(void)solisona_hap_start_advertising();
}

/* ----------------------------------------------------- connection callbacks */

static void on_connected(struct bt_conn *conn, uint8_t err)
{
	ARG_UNUSED(conn);
	if (err != 0u) {
		LOG_WRN("BLE connect failed (0x%02x)", err);
		return;
	}
	LOG_INF("BLE connected");
}

static void on_disconnected(struct bt_conn *conn, uint8_t reason)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(reason);
	LOG_INF("BLE disconnected (reason 0x%02x)", reason);
	solisona_gatt_lock();
	solisona_lw_reset(&fitting_lw);
	solisona_gatt_unlock();
}

static void on_recycled(void)
{
	/* Zephyr 3.7+/4.x: restart advertising only once the conn object is recycled. */
	(void)k_work_submit(&restart_adv_work);
}

static void on_security_changed(struct bt_conn *conn, bt_security_t level, enum bt_security_err err)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(level);
	if (err != 0) {
		LOG_WRN("BLE security failed (level %u, err %d)", (unsigned int)level, (int)err);
	} else {
		LOG_INF("BLE security level L%u", (unsigned int)level);
	}
}

BT_CONN_CB_DEFINE(solisona_conn_cb) = {
	.connected = on_connected,
	.disconnected = on_disconnected,
	.recycled = on_recycled,
	.security_changed = on_security_changed,
};

/* ------------------------------------------------------------- reads */

static ssize_t read_status(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			   uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_STATUS_LEN];
	struct solisona_status s;

	solisona_gatt_lock();
	solisona_device_build_status(&dev, &s);
	solisona_gatt_unlock();
	(void)solisona_encode_status(&s, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_mpo(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_MPO_READ_LEN];
	struct solisona_mpo_read r;

	solisona_gatt_lock();
	solisona_device_build_mpo_read(&dev, &r);
	solisona_gatt_unlock();
	(void)solisona_encode_mpo_read(&r, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_fitting(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			    uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_FITTING_LEN];
	struct solisona_fitting f;

	solisona_gatt_lock();
	f = dev.fitting;
	solisona_gatt_unlock();
	f.operation = SOLISONA_FIT_READ;
	(void)solisona_encode_fitting(&f, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_sync(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			 uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_SYNC_LEN];
	struct solisona_sync s;

	solisona_gatt_lock();
	s = dev.sync;
	solisona_gatt_unlock();
	(void)solisona_encode_sync(&s, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_raw(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_RAW_LEN];
	struct solisona_raw r;

	solisona_gatt_lock();
	r = dev.raw;
	solisona_gatt_unlock();
	r.command = 0u; /* read/notify: command is 0 */
	(void)solisona_encode_raw(&r, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_blend(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			  uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_BLEND_LEN];
	struct solisona_blend b;

	solisona_gatt_lock();
	b = dev.blend;
	solisona_gatt_unlock();
	(void)solisona_encode_blend(&b, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_comfort(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			    uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_COMFORT_LEN];
	struct solisona_comfort c;

	solisona_gatt_lock();
	c = dev.comfort;
	solisona_gatt_unlock();
	(void)solisona_encode_comfort(&c, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_dsp_state(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
			      uint16_t len, uint16_t offset)
{
	uint8_t out[SOLISONA_DSP_STATE_LEN];
	struct solisona_dsp_state s;

	solisona_gatt_lock();
	solisona_device_build_dsp_state(&dev, &s);
	solisona_gatt_unlock();
	(void)solisona_encode_dsp_state(&s, out, sizeof(out));
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

/* ------------------------------------------------------------- writes */

typedef uint8_t (*apply_fn)(struct solisona_device *d, const uint8_t *in, size_t len);

static ssize_t write_common(const void *buf, uint16_t len, uint16_t offset, uint8_t flags,
			    apply_fn apply, size_t expect, struct solisona_lw_buf *lw)
{
	const uint8_t *data = buf;
	uint8_t err;

	if (lw != NULL && (flags & BT_GATT_WRITE_FLAG_PREPARE) != 0u) {
		solisona_gatt_lock();
		err = solisona_lw_prepare(lw, offset, buf, len, expect);
		solisona_gatt_unlock();
		if (err != SOLISONA_OK) {
			return BT_GATT_ERR(err);
		}
		return (ssize_t)len;
	}
	if (lw != NULL && (flags & BT_GATT_WRITE_FLAG_EXECUTE) != 0u) {
		solisona_gatt_lock();
		err = solisona_lw_execute(lw, expect);
		if (err == SOLISONA_OK) {
			err = apply(&dev, lw->data, expect);
			solisona_lw_reset(lw);
		}
		solisona_gatt_unlock();
		if (err != SOLISONA_OK) {
			LOG_INF("long write rejected: app error 0x%02x", err);
			return BT_GATT_ERR(err);
		}
		solisona_gatt_schedule_post_write();
		return (ssize_t)expect;
	}
	if (offset != 0u) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	if (len != expect) {
		return BT_GATT_ERR(SOLISONA_ERR_BAD_PACKET);
	}

	solisona_gatt_lock();
	err = apply(&dev, data, len);
	solisona_gatt_unlock();

	if (err != SOLISONA_OK) {
		LOG_INF("write rejected: app error 0x%02x", err);
		return BT_GATT_ERR(err);
	}
	/* Offload output-gate update, NVS flash writes, and GATT notify to workqueue. */
	solisona_gatt_schedule_post_write();
	return (ssize_t)len;
}

static ssize_t write_control(struct bt_conn *c, const struct bt_gatt_attr *a, const void *b,
			     uint16_t l, uint16_t o, uint8_t f)
{
	ARG_UNUSED(c);
	ARG_UNUSED(a);
	return write_common(b, l, o, f, solisona_apply_control, SOLISONA_CONTROL_LEN, NULL);
}

static ssize_t write_mpo(struct bt_conn *c, const struct bt_gatt_attr *a, const void *b,
			 uint16_t l, uint16_t o, uint8_t f)
{
	ARG_UNUSED(c);
	ARG_UNUSED(a);
	return write_common(b, l, o, f, solisona_apply_mpo_write, SOLISONA_MPO_WRITE_LEN, NULL);
}

static ssize_t write_fitting(struct bt_conn *c, const struct bt_gatt_attr *a, const void *b,
			     uint16_t l, uint16_t o, uint8_t f)
{
	ARG_UNUSED(c);
	ARG_UNUSED(a);
	return write_common(b, l, o, f, solisona_apply_fitting_write, SOLISONA_FITTING_LEN,
			    &fitting_lw);
}

static ssize_t write_raw(struct bt_conn *c, const struct bt_gatt_attr *a, const void *b,
			 uint16_t l, uint16_t o, uint8_t f)
{
	ARG_UNUSED(c);
	ARG_UNUSED(a);
	return write_common(b, l, o, f, solisona_apply_raw_write, SOLISONA_RAW_LEN, NULL);
}

static ssize_t write_blend(struct bt_conn *c, const struct bt_gatt_attr *a, const void *b,
			   uint16_t l, uint16_t o, uint8_t f)
{
	ARG_UNUSED(c);
	ARG_UNUSED(a);
	return write_common(b, l, o, f, solisona_apply_blend_write, SOLISONA_BLEND_LEN, NULL);
}

static ssize_t write_comfort(struct bt_conn *c, const struct bt_gatt_attr *a, const void *b,
			     uint16_t l, uint16_t o, uint8_t f)
{
	ARG_UNUSED(c);
	ARG_UNUSED(a);
	return write_common(b, l, o, f, solisona_apply_comfort_write, SOLISONA_COMFORT_LEN, NULL);
}

static void ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	ARG_UNUSED(value);
}

/* Attribute indexes used by notifications below. */
enum {
	ATTR_STATUS_VALUE = 2,
	ATTR_SYNC_VALUE = 12,
	ATTR_RAW_VALUE = 15,
	ATTR_BLEND_VALUE = 18,
	ATTR_COMFORT_VALUE = 21,
	ATTR_DSP_STATE_VALUE = 24,
};

BT_GATT_SERVICE_DEFINE(solisona_svc,
	BT_GATT_PRIMARY_SERVICE(&uuid_svc),
	/* 0x0001 status: attrs 1 (decl) 2 (value) 3 (ccc) */
	BT_GATT_CHARACTERISTIC(&uuid_status.uuid, BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       PERM_READ_STATUS, read_status, NULL, NULL),
	BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT),
	/* 0x0002 control */
	BT_GATT_CHARACTERISTIC(&uuid_control.uuid, BT_GATT_CHRC_WRITE,
			       PERM_WRITE_MITM, NULL, write_control, NULL),
	/* 0x0003 MPO */
	BT_GATT_CHARACTERISTIC(&uuid_mpo.uuid, BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
			       PERM_READ_STATUS | PERM_WRITE_MITM, read_mpo, write_mpo, NULL),
	/* 0x0004 fitting, long writes accepted */
	BT_GATT_CHARACTERISTIC(&uuid_fitting.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE | BT_GATT_CHRC_EXT_PROP,
			       PERM_READ_STATUS | PERM_WRITE_MITM, read_fitting, write_fitting, NULL),
	BT_GATT_CEP(BT_GATT_CEP_RELIABLE_WRITE),
	/* 0x0005 sync */
	BT_GATT_CHARACTERISTIC(&uuid_sync.uuid, BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       PERM_READ_STATUS, read_sync, NULL, NULL),
	BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT),
	/* 0x0006 raw stream */
	BT_GATT_CHARACTERISTIC(&uuid_raw.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY,
			       PERM_READ_STATUS | PERM_WRITE_MITM, read_raw, write_raw, NULL),
	BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT),
	/* 0x0007 blend */
	BT_GATT_CHARACTERISTIC(&uuid_blend.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY,
			       PERM_READ_STATUS | PERM_WRITE_MITM, read_blend, write_blend, NULL),
	BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT),
	/* 0x0008 comfort */
	BT_GATT_CHARACTERISTIC(&uuid_comfort.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY,
			       PERM_READ_STATUS | PERM_WRITE_MITM, read_comfort, write_comfort, NULL),
	BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT),
	/* 0x0009 DSP Q1.23 register-bank version, CRC32 & IEC 711 lock state */
	BT_GATT_CHARACTERISTIC(&uuid_dsp_state.uuid, BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       PERM_READ_STATUS, read_dsp_state, NULL, NULL),
	BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT),
);

void solisona_gatt_notify_all(void)
{
	uint8_t out[SOLISONA_STATUS_LEN];
	struct solisona_status s;
	struct solisona_blend b;
	struct solisona_comfort c;
	struct solisona_dsp_state dsp;

	solisona_gatt_lock();
	solisona_device_build_status(&dev, &s);
	b = dev.blend;
	c = dev.comfort;
	solisona_device_build_dsp_state(&dev, &dsp);
	solisona_gatt_unlock();

	(void)solisona_encode_status(&s, out, sizeof(out));
	(void)bt_gatt_notify(NULL, &solisona_svc.attrs[ATTR_STATUS_VALUE], out, sizeof(out));

	(void)solisona_encode_blend(&b, out, SOLISONA_BLEND_LEN);
	(void)bt_gatt_notify(NULL, &solisona_svc.attrs[ATTR_BLEND_VALUE], out, SOLISONA_BLEND_LEN);

	(void)solisona_encode_comfort(&c, out, SOLISONA_COMFORT_LEN);
	(void)bt_gatt_notify(NULL, &solisona_svc.attrs[ATTR_COMFORT_VALUE], out, SOLISONA_COMFORT_LEN);

	(void)solisona_encode_dsp_state(&dsp, out, SOLISONA_DSP_STATE_LEN);
	(void)bt_gatt_notify(NULL, &solisona_svc.attrs[ATTR_DSP_STATE_VALUE], out,
			     SOLISONA_DSP_STATE_LEN);
}

void solisona_gatt_init(uint8_t ear_side)
{
	k_mutex_init(&dev_lock);
	k_work_init(&post_write_work, post_write_work_handler);
	k_work_init(&restart_adv_work, restart_adv_work_handler);
	solisona_lw_reset(&fitting_lw);
	solisona_device_init(&dev, ear_side);
}
