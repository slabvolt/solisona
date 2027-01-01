/*
 * Zephyr HAP (Hearing Access Service) presets + CSIP binaural set member glue.
 * Modelled on the structure of Zephyr samples/bluetooth/audio/hap_ha (Apache-2.0),
 * rewritten for Solisona. SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * HAS preset index 1 Quiet, 2 Restaurant, 3 Music, 4 Calls/Stream
 * (docs/ble-gatt-spec.md section 2). CSIP: one per-pair SIRK, set size 2,
 * rank 1 = left, rank 2 = right.
 */
#include <errno.h>
#include <string.h>

#include <zephyr/bluetooth/audio/cap.h>
#include <zephyr/bluetooth/audio/csip.h>
#include <zephyr/bluetooth/audio/has.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "solisona_zephyr.h"

LOG_MODULE_REGISTER(solisona_hap, LOG_LEVEL_INF);

static uint8_t set_sirk[BT_CSIP_SIRK_SIZE];
static bool sirk_provisioned;

#if defined(CONFIG_SOLISONA_DEV_PLACEHOLDER_SIRK)
/* BENCH ONLY: placeholder SIRK gated behind CONFIG_SOLISONA_DEV_PLACEHOLDER_SIRK. */
static const uint8_t dev_placeholder_sirk[BT_CSIP_SIRK_SIZE] = {
	0x53, 0x4f, 0x4c, 0x49, 0x53, 0x4f, 0x4e, 0x41,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
};
#endif

static struct bt_csip_set_member_svc_inst *csip_inst;
static uint8_t local_ear = SOLISONA_EAR_LEFT;

void solisona_hap_set_sirk(const uint8_t sirk[16])
{
	if (sirk == NULL) {
		return;
	}
	memcpy(set_sirk, sirk, sizeof(set_sirk));
	sirk_provisioned = true;
}

static int preset_select_cb(uint8_t index, bool sync)
{
	struct solisona_device *d = solisona_gatt_device();

	ARG_UNUSED(sync);
	LOG_INF("HAS preset %u selected (sync %d)", index, (int)sync);
	if (index < 1u || index > 4u) {
		return -EINVAL;
	}
	solisona_gatt_lock();
	d->active_preset = (uint8_t)(index - 1u);
	d->dsp_reload_fitting = true;
	d->sync_seq = (uint16_t)(d->sync_seq + 1u);
	d->sync.sync_seq = d->sync_seq;
	d->sync.origin = 4u; /* phone OS (HAS/VCS) */
	d->sync.preset = d->active_preset;
	solisona_gatt_unlock();
	/* Offload notification to system workqueue (never block BLE RX callback). */
	solisona_gatt_schedule_post_write();
	return 0;
}

static const struct bt_has_preset_ops preset_ops = {
	.select = preset_select_cb,
};

static const struct {
	uint8_t index;
	const char *name;
} presets[] = {
	{1u, "Quiet"},
	{2u, "Restaurant"},
	{3u, "Music"},
	{4u, "Calls/Stream"},
};

static void csip_lock_changed(struct bt_conn *conn, struct bt_csip_set_member_svc_inst *inst,
			      bool locked)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(inst);
	ARG_UNUSED(locked);
	LOG_INF("CSIP set %s", locked ? "locked" : "released");
}

static uint8_t csip_sirk_read_req(struct bt_conn *conn, struct bt_csip_set_member_svc_inst *inst)
{
	ARG_UNUSED(inst);
	/* SIRK requires LE Secure Connections + MITM authentication (BT_SECURITY_L4). */
	if (conn != NULL && bt_conn_get_security(conn) >= BT_SECURITY_L4) {
		return BT_CSIP_READ_SIRK_REQ_RSP_ACCEPT;
	}
	return BT_CSIP_READ_SIRK_REQ_RSP_REJECT;
}

static struct bt_csip_set_member_cb csip_cb = {
	.lock_changed = csip_lock_changed,
	.sirk_read_req = csip_sirk_read_req,
};

int solisona_hap_init(uint8_t ear_side)
{
	struct bt_has_features_param features = {
		.type = BT_HAS_HEARING_AID_TYPE_BINAURAL,
		.preset_sync_support = true,
		.independent_presets = false,
	};
	int err;

	local_ear = ear_side;
	err = bt_has_register(&features);
	if (err != 0) {
		LOG_ERR("HAS register failed (%d)", err);
		return err;
	}
	for (size_t i = 0; i < ARRAY_SIZE(presets); i++) {
		struct bt_has_preset_register_param p = {
			.index = presets[i].index,
			.properties = BT_HAS_PROP_AVAILABLE | BT_HAS_PROP_WRITABLE,
			.name = presets[i].name,
			.ops = &preset_ops,
		};

		err = bt_has_preset_register(&p);
		if (err != 0) {
			LOG_ERR("HAS preset %u register failed (%d)", p.index, err);
			return err;
		}
	}

	if (IS_ENABLED(CONFIG_BT_CSIP_SET_MEMBER)) {
		struct bt_csip_set_member_register_param cp = {
			.set_size = 2,
			.rank = (ear_side == SOLISONA_EAR_RIGHT) ? 2u : 1u,
			.lockable = false,
			.cb = &csip_cb,
		};

		if (!sirk_provisioned) {
#if defined(CONFIG_SOLISONA_DEV_PLACEHOLDER_SIRK)
			LOG_WRN("CSIP: using BENCH-ONLY placeholder SIRK");
			memcpy(set_sirk, dev_placeholder_sirk, sizeof(set_sirk));
#else
			LOG_ERR("CSIP: no NVS SIRK provisioned; skipping CSIP registration");
			return -ENOENT;
#endif
		}
		memcpy(cp.sirk, set_sirk, sizeof(set_sirk));
		err = bt_cap_acceptor_register(&cp, &csip_inst);
		if (err != 0) {
			LOG_ERR("CSIP set member register failed (%d)", err);
			return err;
		}
	}
	return 0;
}

int solisona_hap_select_preset_index(uint8_t has_index)
{
	if (has_index < 1u || has_index > 4u) {
		return -EINVAL;
	}
	return bt_has_preset_active_set(has_index);
}

int solisona_hap_start_advertising(void)
{
	static uint8_t rsi[BT_CSIP_RSI_SIZE];
	const struct bt_data ad_base[] = {
		BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
		BT_DATA_BYTES(BT_DATA_UUID16_ALL,
			      BT_UUID_16_ENCODE(BT_UUID_HAS_VAL),
			      BT_UUID_16_ENCODE(BT_UUID_ASCS_VAL)),
		BT_DATA(BT_DATA_NAME_COMPLETE, (const uint8_t *)CONFIG_BT_DEVICE_NAME,
			sizeof(CONFIG_BT_DEVICE_NAME) - 1),
	};
	struct bt_data ad[ARRAY_SIZE(ad_base) + 1];
	size_t n = 0;
	int err;

	for (size_t i = 0; i < ARRAY_SIZE(ad_base); i++) {
		ad[n++] = ad_base[i];
	}
	if (csip_inst != NULL) {
		err = bt_csip_set_member_generate_rsi(csip_inst, rsi);
		if (err != 0) {
			return err;
		}
		ad[n].type = BT_DATA_CSIS_RSI;
		ad[n].data_len = sizeof(rsi);
		ad[n].data = rsi;
		n++;
	}
	ARG_UNUSED(local_ear);
	err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, n, NULL, 0);
	if (err != 0) {
		LOG_ERR("advertising start failed (%d)", err);
	}
	return err;
}
