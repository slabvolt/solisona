/*
 * Host C11 test suite for the portable Solisona nRF5340 core.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Build: gcc -std=c11 -O2 -Wall -Wextra -Werror
 */
#include <stdio.h>
#include <string.h>

#include "adau1787_loader.h"
#include "imu_gestures.h"
#include "solisona_gatt_codec.h"

static int tests_run;
static int tests_failed;

#define CHECK(cond)                                                                      \
	do {                                                                             \
		tests_run++;                                                             \
		if (!(cond)) {                                                           \
			tests_failed++;                                                  \
			printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
		}                                                                        \
	} while (0)

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xFFu);
	p[1] = (uint8_t)(v >> 8);
}

static uint16_t get16(const uint8_t *p)
{
	return (uint16_t)(p[0] | (p[1] << 8));
}

static void fix_crc(uint8_t *buf, size_t len)
{
	solisona_append_crc16_le(buf, len - 2u);
}

/* ------------------------------------------------------------ CRC */

static void test_crc(void)
{
	const uint8_t check[] = "123456789";

	printf("CRC-16/CCITT-FALSE\n");
	CHECK(solisona_crc16_ccitt_false(check, 9) == 0x29B1u);
	CHECK(!solisona_verify_crc16_le(check, 2));
}

/* ------------------------------------------------------------ 0x0001 */

static void test_status(void)
{
	struct solisona_device d;
	struct solisona_status s, r;
	uint8_t buf[SOLISONA_STATUS_LEN];

	printf("0x0001 Device Status & Telemetry\n");
	solisona_device_init(&d, SOLISONA_EAR_LEFT);
	CHECK(d.output_state == SOLISONA_OUT_BOOT_MUTED);
	CHECK(!solisona_device_output_allowed(&d));
	solisona_device_build_status(&d, &s);
	CHECK(solisona_encode_status(&s, buf, sizeof(buf)) == 20);
	CHECK(buf[0] == 1u);
	CHECK(buf[1] == SOLISONA_EAR_LEFT);
	CHECK(buf[2] == SOLISONA_OUT_BOOT_MUTED);
	CHECK(get16(&buf[13]) == 1000u);
	CHECK(buf[8] == 255u);
	CHECK(get16(&buf[9]) == 0xFFFFu);
	CHECK(solisona_verify_crc16_le(buf, sizeof(buf)));
	CHECK(solisona_decode_status(buf, sizeof(buf), &r) == SOLISONA_OK);
	CHECK(r.output_state == 0u && r.ear_side == 1u && r.mpo_applied_dspl == 1000u);
	CHECK((r.flags & SOLISONA_FLAG_FITTING_LOADED) != 0u);
	CHECK((r.flags & SOLISONA_FLAG_FEEDBACK_ON) != 0u);
	buf[5] ^= 0x01u;
	CHECK(solisona_decode_status(buf, sizeof(buf), &r) == SOLISONA_ERR_CRC);
	CHECK(solisona_decode_status(buf, 19, &r) == SOLISONA_ERR_BAD_PACKET);

	/* Status never reports an MPO above the hard ceiling. */
	s.mpo_applied_dspl = 1200u;
	(void)solisona_encode_status(&s, buf, sizeof(buf));
	CHECK(get16(&buf[13]) == SOLISONA_MAX_MPO_DSPL);
}

/* ------------------------------------------------------------ 0x0002 */

static void test_control(void)
{
	struct solisona_device d;
	struct solisona_control c = {.opcode = SOLISONA_OP_VOLUME_TRIM, .arg0 = 0, .txn = 7};
	uint8_t buf[6];

	printf("0x0002 Control & Mode Command\n");
	CHECK(solisona_encode_control(&c, buf, sizeof(buf)) == 6);
	CHECK(buf[0] == 0x08u && buf[4] == 7u && buf[5] == 0u);

	solisona_device_init(&d, SOLISONA_EAR_LEFT);

	/* Arm refused without calibration; stays boot muted. */
	c.opcode = SOLISONA_OP_ARM;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_ARM_REFUSED);
	CHECK(d.output_state == SOLISONA_OUT_BOOT_MUTED);

	/* Volume trim range -20..+10 dB. */
	c.opcode = SOLISONA_OP_VOLUME_TRIM;
	c.arg0 = (uint8_t)(int8_t)-20;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK);
	CHECK(d.volume_trim_db == -20);
	c.arg0 = 10;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK);
	CHECK(d.volume_trim_db == 10);
	c.arg0 = 11;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_OUT_OF_RANGE);
	c.arg0 = (uint8_t)(int8_t)-21;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_OUT_OF_RANGE);
	c.arg0 = (uint8_t)(int8_t)-24; /* old firmware range, now rejected */
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_OUT_OF_RANGE);
	c.arg0 = 12;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_OUT_OF_RANGE);
	CHECK(d.volume_trim_db == 10);

	/* Tone tilt -6..+6. */
	c.opcode = SOLISONA_OP_TONE_TILT;
	c.arg0 = (uint8_t)(int8_t)-6;
	c.arg1 = 6;
	c.arg2 = 0;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK);
	c.arg2 = 7;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_OUT_OF_RANGE);

	/* Preset range. */
	c.opcode = SOLISONA_OP_SET_PRESET;
	c.arg0 = 3;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK && d.active_preset == 3u);
	c.arg0 = 4;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_OUT_OF_RANGE);

	/* Opcode 0x07 sets blend_pct and selects Blend. */
	d.blend.mode = 0u;
	c.opcode = SOLISONA_OP_BT_BLEND;
	c.arg0 = 70;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK);
	CHECK(d.blend.blend_pct == 70u && d.blend.mode == 1u);
	c.arg0 = 101;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_OUT_OF_RANGE);

	/* SafeMute release never arms a boot-muted ear. */
	c.opcode = SOLISONA_OP_SAFEMUTE;
	c.arg0 = 1;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK);
	CHECK(d.output_state == SOLISONA_OUT_SAFEMUTE_USER);
	c.arg0 = 0;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK);
	CHECK(d.output_state != SOLISONA_OUT_ARMED);
	CHECK(!solisona_device_output_allowed(&d));

	/* Arm with calibration, then mute/release returns to armed. */
	d.calibration_valid = true;
	c.opcode = SOLISONA_OP_ARM;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_OK);
	CHECK(d.output_state == SOLISONA_OUT_ARMED);
	CHECK(solisona_device_output_allowed(&d));
	solisona_device_toggle_user_mute(&d);
	CHECK(d.output_state == SOLISONA_OUT_SAFEMUTE_USER);
	solisona_device_toggle_user_mute(&d);
	CHECK(d.output_state == SOLISONA_OUT_ARMED);

	/* Fault mute cannot be released from the app. */
	solisona_device_safemute(&d, SOLISONA_OUT_SAFEMUTE_FAULT);
	c.opcode = SOLISONA_OP_SAFEMUTE;
	c.arg0 = 0;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	(void)solisona_apply_control(&d, buf, 6);
	CHECK(d.output_state == SOLISONA_OUT_SAFEMUTE_FAULT);
	c.opcode = SOLISONA_OP_ARM;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_ARM_REFUSED);

	/* Unknown opcode and bad length. */
	c.opcode = 0x55;
	(void)solisona_encode_control(&c, buf, sizeof(buf));
	CHECK(solisona_apply_control(&d, buf, 6) == SOLISONA_ERR_BAD_PACKET);
	CHECK(solisona_apply_control(&d, buf, 5) == SOLISONA_ERR_BAD_PACKET);
}

/* ------------------------------------------------------------ 0x0003 */

static void mpo_write(uint8_t *buf, uint16_t ceiling, uint16_t token, bool confirm, bool store,
		      int16_t offset)
{
	struct solisona_mpo_write w = {
		.ceiling_dspl = ceiling,
		.coupler_offset_ddb = offset,
		.confirm_token = token,
		.user_confirmed_increase = confirm,
		.store_coupler_offset = store,
	};

	(void)solisona_encode_mpo_write(&w, buf, SOLISONA_MPO_WRITE_LEN);
}

static void test_mpo(void)
{
	struct solisona_device d;
	struct solisona_mpo_read r;
	uint8_t buf[SOLISONA_MPO_WRITE_LEN];
	uint8_t rd[SOLISONA_MPO_READ_LEN];
	uint16_t tok;

	printf("0x0003 MPO Safety Ceiling\n");
	solisona_device_init(&d, SOLISONA_EAR_LEFT);
	CHECK(d.mpo_requested_dspl == 1000u);
	tok = d.confirm_token;

	/* Raise without confirmation -> 0x82, unchanged. */
	mpo_write(buf, 1050u, tok, false, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_BAD_TOKEN);
	CHECK(d.mpo_requested_dspl == 1000u && d.mpo_last_rejected);

	/* Raise with wrong token -> 0x82. */
	mpo_write(buf, 1050u, (uint16_t)(tok ^ 0xFFFFu), true, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_BAD_TOKEN);

	/* Raise with token + confirmation -> accepted, token changes. */
	mpo_write(buf, 1050u, tok, true, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.mpo_requested_dspl == 1050u);
	CHECK(d.confirm_token != tok);
	/* Replay of the same raising write fails. */
	mpo_write(buf, 1080u, tok, true, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_BAD_TOKEN);

	/* 110.0 accepted with fresh token; 110.1 rejected with 0x80. */
	mpo_write(buf, 1100u, d.confirm_token, true, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	mpo_write(buf, 1101u, d.confirm_token, true, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_MPO_ABOVE_MAX);
	CHECK(d.mpo_requested_dspl == 1100u);

	/* Lowering is always allowed; below 60.0 -> 0x84. */
	mpo_write(buf, 600u, 0u, false, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	mpo_write(buf, 599u, 0u, false, false, 0);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	CHECK(d.mpo_requested_dspl == 600u);

	/* Store coupler offset marks calibration valid; out-of-range offset rejected. */
	mpo_write(buf, 600u, 0u, false, true, -125);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.calibration_valid && d.coupler_offset_ddb == -125);
	mpo_write(buf, 600u, 0u, false, true, 301);
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);

	/* CRC rejection. */
	mpo_write(buf, 700u, 0u, false, false, 0);
	buf[2] ^= 0x10u;
	CHECK(solisona_apply_mpo_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_CRC);

	/* Read layout: applied = min(user, lowest band MPO), hard-locked. */
	d.mpo_requested_dspl = 1050u;
	d.fitting.bands[7].band_mpo_dspl = 980u;
	solisona_device_build_mpo_read(&d, &r);
	CHECK(solisona_encode_mpo_read(&r, rd, sizeof(rd)) == 12);
	CHECK(solisona_decode_mpo_read(rd, sizeof(rd), &r) == SOLISONA_OK);
	CHECK(r.ceiling_requested_dspl == 1050u && r.ceiling_applied_dspl == 980u);
	CHECK(r.coupler_offset_ddb == -125 && r.calibration_valid);
	for (size_t i = 0; i < SOLISONA_BAND_COUNT; ++i) {
		d.fitting.bands[i].band_mpo_dspl = 1100u;
	}
	d.mpo_requested_dspl = 5000u; /* corrupted state still cannot exceed 110.0 */
	CHECK(solisona_device_mpo_applied(&d) == SOLISONA_MAX_MPO_DSPL);
	d.fitting.bands[0].band_mpo_dspl = 900u; /* lowest per-band MPO wins */
	CHECK(solisona_device_mpo_applied(&d) == 900u);
	CHECK(solisona_mpo_lock(1101u) == 1100u);
}

/* ------------------------------------------------------------ 0x0004 */

static void fitting_packet(const struct solisona_device *d, uint8_t op, uint8_t *buf)
{
	struct solisona_fitting f = d->fitting;

	f.operation = op;
	(void)solisona_encode_fitting(&f, buf, SOLISONA_FITTING_LEN);
}

static void test_fitting(void)
{
	struct solisona_device d;
	struct solisona_fitting f;
	uint8_t buf[SOLISONA_FITTING_LEN];

	printf("0x0004 8-Band WDRC Fitting Table\n");
	solisona_device_init(&d, SOLISONA_EAR_LEFT);
	fitting_packet(&d, SOLISONA_FIT_READ, buf);
	CHECK(buf[0] == 1u && buf[2] == 1u && buf[3] == 8u);
	/* Default fitting equals sim/dsp mild-sloping-hf: band 3 (1 kHz) gain_50 = 16.11 dB. */
	CHECK((int16_t)get16(&buf[6 + 2 * 16]) == 1611);
	CHECK(get16(&buf[6 + 2 * 16 + 8]) == 156u);
	CHECK(get16(&buf[134]) == 400u);
	CHECK(solisona_decode_fitting(buf, sizeof(buf), &f) == SOLISONA_OK);

	/* Stage + commit. */
	d.fitting.table_id = 42u;
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.staged_valid);
	d.fitting.table_id = 1u;
	fitting_packet(&d, SOLISONA_FIT_COMMIT_PERSIST, buf);
	put16(&buf[4], 43u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_NOTHING_STAGED);
	put16(&buf[4], 42u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.fitting.table_id == 42u && d.persist_fitting && !d.staged_valid);
	fitting_packet(&d, SOLISONA_FIT_COMMIT, buf);
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_NOTHING_STAGED);

	/* Wrong ear. */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	buf[2] = 2u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_BAD_PACKET);

	/* Ratio bounds 1.00..4.00. */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	put16(&buf[6 + 8], 400u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	put16(&buf[6 + 8], 401u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	put16(&buf[6 + 8], 99u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	put16(&buf[6 + 8], 1000u); /* old ratio <= 10.0 allowance */
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);

	/* Attack 0.1..100.0 ms (1..1000 in 0.1 ms). */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	put16(&buf[6 + 10], 1u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	put16(&buf[6 + 10], 1000u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	put16(&buf[6 + 10], 1001u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	put16(&buf[6 + 10], 0u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);

	/* Release 1..2000 ms. */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	put16(&buf[6 + 12], 2000u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	put16(&buf[6 + 12], 2001u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);

	/* Gains -20.00..+60.00 dB. */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	put16(&buf[6 + 0], (uint16_t)(int16_t)-2001);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	put16(&buf[6 + 4], 6001u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);

	/* Band MPO above 110.0 -> 0x80; below 60.0 -> 0x84. */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	put16(&buf[6 + 3 * 16 + 14], 1101u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_MPO_ABOVE_MAX);
	put16(&buf[6 + 3 * 16 + 14], 599u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);

	/* CRC and length. */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	buf[20] ^= 0x01u;
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_CRC);
	CHECK(solisona_apply_fitting_write(&d, buf, 137) == SOLISONA_ERR_BAD_PACKET);

	/* Discard clears staged. */
	fitting_packet(&d, SOLISONA_FIT_STAGE, buf);
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	fitting_packet(&d, SOLISONA_FIT_DISCARD, buf);
	CHECK(solisona_apply_fitting_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(!d.staged_valid);
}

/* ------------------------------------------------------------ 0x0005 */

static void test_sync(void)
{
	struct solisona_device d;
	struct solisona_sync s, r;
	uint8_t buf[SOLISONA_SYNC_LEN];

	printf("0x0005 Binaural Sync Peer State\n");
	memset(&s, 0, sizeof(s));
	s.sync_seq = 0x1234u;
	s.origin = 2u;
	s.preset = 2u;
	s.volume_trim_l = -3;
	s.volume_trim_r = 4;
	s.mute_state = SOLISONA_OUT_SAFEMUTE_USER;
	s.linked_volume = true;
	s.age_ms = 250u;
	CHECK(solisona_encode_sync(&s, buf, sizeof(buf)) == 12);
	CHECK(get16(&buf[0]) == 0x1234u && buf[2] == 2u && (int8_t)buf[4] == -3 && buf[7] == 1u);
	CHECK(solisona_decode_sync(buf, sizeof(buf), &r) == SOLISONA_OK);
	CHECK(r.volume_trim_r == 4 && r.age_ms == 250u && r.linked_volume);
	buf[3] ^= 1u;
	CHECK(solisona_decode_sync(buf, sizeof(buf), &r) == SOLISONA_ERR_CRC);

	solisona_device_init(&d, SOLISONA_EAR_RIGHT);
	d.sync_seq = 10u;
	s.sync_seq = 10u;
	CHECK(!solisona_apply_peer_sync(&d, &s)); /* equal ignored */
	s.sync_seq = 9u;
	CHECK(!solisona_apply_peer_sync(&d, &s)); /* older ignored */
	s.sync_seq = 11u;
	CHECK(solisona_apply_peer_sync(&d, &s));
	CHECK(d.active_preset == 2u && d.volume_trim_db == 4);
	CHECK(d.output_state == SOLISONA_OUT_SAFEMUTE_USER);
	/* Peer "armed" cannot arm a boot-muted ear. */
	solisona_device_init(&d, SOLISONA_EAR_LEFT);
	s.sync_seq = 5u;
	s.mute_state = SOLISONA_OUT_ARMED;
	CHECK(solisona_apply_peer_sync(&d, &s));
	CHECK(d.output_state == SOLISONA_OUT_BOOT_MUTED);
	/* Wrap-around: 0 is newer than 0xFFFF. */
	d.sync_seq = 0xFFFFu;
	s.sync_seq = 0u;
	CHECK(solisona_apply_peer_sync(&d, &s));
}

/* ------------------------------------------------------------ 0x0006 */

static void test_raw(void)
{
	struct solisona_device d;
	struct solisona_raw r, o;
	uint8_t buf[SOLISONA_RAW_LEN];

	printf("0x0006 Raw Audio Stream Control\n");
	solisona_device_init(&d, SOLISONA_EAR_LEFT);
	memset(&r, 0, sizeof(r));
	r.command = 1u;
	r.codec = 0u;
	r.sample_rate_hz = 16000u;
	r.channels = 3u;
	r.source = 3u;
	r.psm = 0x0080u;
	CHECK(solisona_encode_raw(&r, buf, sizeof(buf)) == 16);
	CHECK(buf[6] == 3u && buf[7] == 3u);
	CHECK(solisona_decode_raw(buf, sizeof(buf), &o) == SOLISONA_OK && o.source == 3u);
	CHECK(solisona_apply_raw_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.raw.state == 1u && d.raw.source == 3u && d.raw.channels == 3u);

	/* Channel/source mismatch refused with state 3. */
	r.channels = 1u;
	(void)solisona_encode_raw(&r, buf, sizeof(buf));
	CHECK(solisona_apply_raw_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.raw.state == 3u);

	/* Source 0 with 2 channels (front + rear) is allowed. */
	r.source = 0u;
	r.channels = 2u;
	(void)solisona_encode_raw(&r, buf, sizeof(buf));
	CHECK(solisona_apply_raw_write(&d, buf, sizeof(buf)) == SOLISONA_OK && d.raw.state == 1u);

	/* 48 kHz PCM not offered. */
	r.sample_rate_hz = 48000u;
	(void)solisona_encode_raw(&r, buf, sizeof(buf));
	(void)solisona_apply_raw_write(&d, buf, sizeof(buf));
	CHECK(d.raw.state == 3u);
	r.codec = 1u;
	(void)solisona_encode_raw(&r, buf, sizeof(buf));
	(void)solisona_apply_raw_write(&d, buf, sizeof(buf));
	CHECK(d.raw.state == 1u);

	/* Stop. */
	r.command = 0u;
	(void)solisona_encode_raw(&r, buf, sizeof(buf));
	CHECK(solisona_apply_raw_write(&d, buf, sizeof(buf)) == SOLISONA_OK && d.raw.state == 0u);

	r.command = 9u;
	(void)solisona_encode_raw(&r, buf, sizeof(buf));
	CHECK(solisona_apply_raw_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[4] ^= 1u;
	CHECK(solisona_apply_raw_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_CRC);
}

/* ------------------------------------------------------------ 0x0007 */

static void test_blend(void)
{
	struct solisona_device d;
	struct solisona_blend b, o;
	uint8_t buf[SOLISONA_BLEND_LEN];
	uint8_t wb[SOLISONA_BLEND_LEN];

	printf("0x0007 Mic/Stream Blend Mixer\n");
	solisona_device_init(&d, SOLISONA_EAR_LEFT);
	b = d.blend;
	b.stream_detected = true;
	b.mics_ducked = true;
	b.active_type = 2u;
	b.applied_stream_pct = 65u;
	CHECK(solisona_encode_blend(&b, buf, sizeof(buf)) == 20);
	CHECK(buf[3] == 0x07u && buf[14] == 2u && buf[15] == 65u);
	CHECK(solisona_decode_blend(buf, sizeof(buf), &o) == SOLISONA_OK);
	CHECK(o.stream_detected && o.mics_ducked && o.active_type == 2u && o.applied_stream_pct == 65u);
	CHECK(o.release_ms == 200u && o.attack_ms == 50u && o.duck_db == 6u &&
	      o.rule_notifications == 4u && o.short_sound_ms == 1500u);

	/* Write encoder masks Write: 0 fields. */
	CHECK(solisona_encode_blend_write(&b, wb, sizeof(wb)) == 20);
	CHECK(wb[3] == 0x01u && wb[14] == 0u && wb[15] == 0u && get16(&wb[16]) == 0u);
	CHECK(solisona_verify_crc16_le(wb, sizeof(wb)));

	/* Device masks non-zero Write: 0 fields from a client that echoed a read. */
	d.blend.stream_detected = true;
	d.blend.active_type = 1u;
	buf[1] = 2u; /* Stream Focus */
	buf[2] = 80u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_decode_blend_write(buf, sizeof(buf), &o) == SOLISONA_OK);
	CHECK(!o.stream_detected && !o.mics_ducked && o.active_type == 0u && o.applied_stream_pct == 0u);
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.blend.mode == 2u && d.blend.blend_pct == 80u);
	CHECK(d.blend.stream_detected && d.blend.active_type == 1u); /* telemetry preserved */

	/* Ranges. */
	buf[1] = 3u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[1] = 1u;
	put16(&buf[4], 99u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	put16(&buf[4], 1001u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	put16(&buf[4], 200u);
	put16(&buf[6], 9u);
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	put16(&buf[6], 50u);
	buf[8] = 13u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[8] = 6u;
	buf[11] = 5u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[11] = 4u;
	buf[2] = 101u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[2] = 50u;
	fix_crc(buf, sizeof(buf));
	buf[10] ^= 0x80u;
	CHECK(solisona_apply_blend_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_CRC);
	CHECK(d.blend.mode == 2u); /* rejected writes leave previous settings */

	/* Double-tap cycles Ambient -> Blend -> Stream Focus -> Ambient. */
	d.blend.mode = 0u;
	solisona_device_cycle_blend_mode(&d);
	CHECK(d.blend.mode == 1u);
	solisona_device_cycle_blend_mode(&d);
	CHECK(d.blend.mode == 2u);
	solisona_device_cycle_blend_mode(&d);
	CHECK(d.blend.mode == 0u);
}

/* ------------------------------------------------------------ 0x0008 */

static void test_comfort(void)
{
	struct solisona_device d;
	struct solisona_comfort c, o;
	uint8_t buf[SOLISONA_COMFORT_LEN];
	uint8_t wb[SOLISONA_COMFORT_LEN];

	printf("0x0008 Comfort Features\n");
	solisona_device_init(&d, SOLISONA_EAR_LEFT);
	c = d.comfort;
	CHECK(c.masker_level == 20u && c.tap_double == 1u && c.tap_triple == 1u);
	c.status = 0x0Fu;
	CHECK(solisona_encode_comfort(&c, buf, sizeof(buf)) == 12);
	CHECK(buf[7] == 0x0Fu);
	CHECK(solisona_decode_comfort(buf, sizeof(buf), &o) == SOLISONA_OK && o.status == 0x0Fu);
	CHECK(solisona_encode_comfort_write(&c, wb, sizeof(wb)) == 12 && wb[7] == 0u);

	d.comfort.status = 0x05u;
	buf[1] = 1u;
	buf[3] = 2u;
	buf[4] = 55u;
	buf[6] = 3u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_decode_comfort_write(buf, sizeof(buf), &o) == SOLISONA_OK && o.status == 0u);
	CHECK(solisona_apply_comfort_write(&d, buf, sizeof(buf)) == SOLISONA_OK);
	CHECK(d.comfort.wind_mode == 1u && d.comfort.masker_mode == 2u && d.comfort.masker_level == 55u);
	CHECK(d.comfort.tap_triple == 3u);
	CHECK(d.comfort.status == 0x05u); /* status stays firmware-owned */

	buf[4] = 101u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_comfort_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[4] = 55u;
	buf[3] = 3u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_comfort_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[3] = 2u;
	buf[6] = 4u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_comfort_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[6] = 3u;
	buf[5] = 2u;
	fix_crc(buf, sizeof(buf));
	CHECK(solisona_apply_comfort_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_OUT_OF_RANGE);
	buf[5] = 1u;
	fix_crc(buf, sizeof(buf));
	buf[2] ^= 1u;
	CHECK(solisona_apply_comfort_write(&d, buf, sizeof(buf)) == SOLISONA_ERR_CRC);
	CHECK(d.comfort.masker_level == 55u);
}

/* ------------------------------------------------------------ ADAU1787 */

struct fake_bus {
	uint16_t regs[16];
	uint8_t vals[16];
	int writes;
	uint8_t dac_route;
	uint8_t ctrl2;
	uint8_t vol_log[32];
	int vol_writes;
	uint32_t delays;
};

static int fake_write(void *ctx, uint16_t reg, const uint8_t *data, size_t len)
{
	struct fake_bus *f = ctx;

	if (f->writes < 16 && len >= 1u) {
		f->regs[f->writes] = reg;
		f->vals[f->writes] = data[0];
	}
	f->writes++;
	if (reg == ADAU1787_REG_DAC_CTRL2 && len == 1u) {
		f->ctrl2 = data[0];
	}
	if (reg == ADAU1787_REG_DAC_VOL0 && len == 1u && f->vol_writes < 32) {
		f->vol_log[f->vol_writes++] = data[0];
	}
	return 0;
}

static int fake_read(void *ctx, uint16_t reg, uint8_t *data, size_t len)
{
	struct fake_bus *f = ctx;

	if (len != 1u) {
		return -1;
	}
	if (reg == ADAU1787_REG_DAC_ROUTE0) {
		data[0] = f->dac_route;
	} else if (reg == ADAU1787_REG_DAC_CTRL2) {
		data[0] = f->ctrl2;
	} else {
		data[0] = 0u;
	}
	return 0;
}

static void fake_delay(void *ctx, uint32_t ms)
{
	struct fake_bus *f = ctx;

	f->delays += ms;
}

static void test_adau(void)
{
	uint8_t out[32];
	uint8_t data[2] = {0x12u, 0x34u};
	struct fake_bus f;
	struct adau1787_bus bus = {fake_write, fake_read, fake_delay, &f};
	struct adau1787_image_stats st;
	/* Two writes + one 35 ms delay + one write. */
	static const uint8_t image[] = {
		0xC0, 0x0D, 0x01, 0x11,
		0xC0, 0x04, 0x01, 0x11,
		0x00, 0x00, 0x00, 0x00, 0x23,
		0xC0, 0x3B, 0x01, 0xC4,
	};
	static const uint8_t truncated[] = {0xC0, 0x0D, 0x02, 0x11};

	printf("ADAU1787 SPI/I2C framing, loader, SafeMute ramp, post-MPO tap\n");
	CHECK(adau1787_i2c_frame_write(0x28u, 0xC0B7u, data, 2, out, sizeof(out)) == 5);
	CHECK(out[0] == 0x50u && out[1] == 0xC0u && out[2] == 0xB7u && out[3] == 0x12u && out[4] == 0x34u);
	CHECK(adau1787_i2c_frame_write(0x28u, 0xC0B7u, data, 2, out, 4) == -1);
	CHECK(adau1787_i2c_frame_read_subaddr(0x28u, 0xC03Eu, out, sizeof(out)) == 3);
	CHECK(out[0] == 0x50u && out[1] == 0xC0u && out[2] == 0x3Eu);
	CHECK(adau1787_spi_frame_write(0xC0B7u, data, 2, out, sizeof(out)) == 6);
	CHECK(out[0] == 0x00u && out[1] == 0xC0u && out[2] == 0xB7u && out[3] == 0x00u &&
	      out[4] == 0x12u && out[5] == 0x34u);
	CHECK(adau1787_spi_frame_read_header(0xC03Bu, out, sizeof(out)) == 4);
	CHECK(out[0] == 0x01u && out[1] == 0xC0u && out[2] == 0x3Bu && out[3] == 0x00u);

	memset(&f, 0, sizeof(f));
	CHECK(adau1787_image_validate(image, sizeof(image), &st) == 0);
	CHECK(st.records == 3u && st.delays == 1u && st.bytes_written == 3u);
	CHECK(adau1787_image_validate(truncated, sizeof(truncated), &st) == -2);
	CHECK(adau1787_image_load(&bus, image, sizeof(image), &st) == 0);
	CHECK(f.writes == 3 && f.delays == 35u);
	CHECK(f.regs[0] == 0xC00Du && f.vals[0] == 0x11u);
	CHECK(f.regs[2] == 0xC03Bu && f.vals[2] == 0xC4u);
	CHECK((f.ctrl2 & ADAU1787_DAC0_MUTE_BIT) != 0u); /* image leaves DAC0 muted */

	/* SafeMute ramp: volume steps down, then DAC0_MUTE set, volume restored to 0 dB. */
	memset(&f, 0, sizeof(f));
	f.ctrl2 = 0x84u; /* unmuted */
	CHECK(adau1787_safemute_ramp_down(&bus, 1u) == 0);
	CHECK(f.vol_writes == 9);
	CHECK(f.vol_log[0] == 0x48u && f.vol_log[7] == 0x80u && f.vol_log[8] == ADAU1787_DAC_VOL_0DB);
	CHECK((f.ctrl2 & ADAU1787_DAC0_MUTE_BIT) != 0u);
	CHECK(f.delays == 8u);

	/* Unmute ramp ends at 0 dB with mute cleared. */
	CHECK(adau1787_unmute_ramp_up(&bus, 1u) == 0);
	CHECK((f.ctrl2 & ADAU1787_DAC0_MUTE_BIT) == 0u);
	CHECK(f.vol_log[f.vol_writes - 1] == ADAU1787_DAC_VOL_0DB);

	memset(&f, 0, sizeof(f));
	f.ctrl2 = 0x04u;
	CHECK(adau1787_hard_mute(&bus) == 0);
	CHECK((f.ctrl2 & (ADAU1787_DAC0_MUTE_BIT | ADAU1787_DAC1_MUTE_BIT)) == 0xC0u);

	/* Route translation: DAC codes differ from serial-port codes. */
	CHECK(adau1787_dac_route_to_spt_route(0x20u) == 0x00); /* FastDSP 0 */
	CHECK(adau1787_dac_route_to_spt_route(0x30u) == 0x10); /* SigmaDSP 0 */
	CHECK(adau1787_dac_route_to_spt_route(0x44u) == 0x24); /* ADC 0 */
	CHECK(adau1787_dac_route_to_spt_route(0x00u) == -1);   /* serial port input */

	/* Stereo diagnostic: slot 0 raw front ADC0, slot 1 post-MPO (SigmaDSP 0 -> 0x10). */
	memset(&f, 0, sizeof(f));
	f.dac_route = 0x30u;
	CHECK(adau1787_route_post_mpo_tap(&bus, ADAU1787_DIAG_STEREO) == 0);
	CHECK(f.writes == 2);
	CHECK(f.regs[0] == 0xC0B7u && f.vals[0] == ADAU1787_SPT_SRC_ADC0);
	CHECK(f.regs[1] == 0xC0B8u && f.vals[1] == 0x10u);

	/* TDM4: slot 2 carries post-MPO. */
	memset(&f, 0, sizeof(f));
	f.dac_route = 0x20u;
	CHECK(adau1787_route_post_mpo_tap(&bus, ADAU1787_DIAG_TDM4) == 0);
	CHECK(f.writes == 3 && f.regs[2] == 0xC0B9u && f.vals[2] == 0x00u);
	CHECK(f.regs[1] == 0xC0B8u && f.vals[1] == ADAU1787_SPT_SRC_ADC2);

	/* SPT0_ROUTE0 (0xC0B7) post-MPO tap. */
	memset(&f, 0, sizeof(f));
	f.dac_route = 0x31u;
	CHECK(adau1787_route_post_mpo_tap(&bus, ADAU1787_DIAG_SLOT0_POST_MPO) == 0);
	CHECK(f.writes == 1 && f.regs[0] == ADAU1787_REG_SPT0_ROUTE0 && f.vals[0] == 0x11u);

	/* Unroutable DAC source is refused without writing. */
	memset(&f, 0, sizeof(f));
	f.dac_route = 0x00u;
	CHECK(adau1787_route_post_mpo_tap(&bus, ADAU1787_DIAG_STEREO) == -4);
	CHECK(f.writes == 0);
}

/* ------------------------------------------------------------ BMI270 taps */

static void feed_rest(struct solisona_tap_detector *t, uint32_t *now, int n)
{
	for (int i = 0; i < n; ++i) {
		(void)solisona_tap_feed(t, 0, 0, 1000, *now);
		*now += 10u;
	}
}

static void feed_tap(struct solisona_tap_detector *t, uint32_t *now)
{
	(void)solisona_tap_feed(t, 0, 0, 1900, *now);
	*now += 10u;
	(void)solisona_tap_feed(t, 200, 0, 1700, *now);
	*now += 10u;
	(void)solisona_tap_feed(t, 0, 0, 1000, *now);
	*now += 10u;
}

static void test_taps(void)
{
	struct solisona_tap_detector t;
	uint32_t now = 0u;
	enum solisona_tap_event ev;

	printf("BMI270 software double/triple-tap detection\n");
	CHECK(BMI270_CHIP_ID_VALUE == 0x24u);

	/* Double tap: two taps, then settle -> DOUBLE. */
	solisona_tap_init(&t);
	feed_rest(&t, &now, 5);
	feed_tap(&t, &now);
	feed_rest(&t, &now, 12);
	feed_tap(&t, &now);
	feed_rest(&t, &now, 10);
	CHECK(solisona_tap_tick(&t, now) == SOLISONA_TAP_NONE); /* still inside settle window? */
	now += 500u;
	ev = solisona_tap_tick(&t, now);
	CHECK(ev == SOLISONA_TAP_DOUBLE);
	CHECK(solisona_tap_tick(&t, now + 1000u) == SOLISONA_TAP_NONE); /* emitted once */
	CHECK(solisona_tap_action_for(ev, 1u, 1u) == SOLISONA_TAP_ACTION_CYCLE_BLEND);
	CHECK(solisona_tap_action_for(ev, 0u, 1u) == SOLISONA_TAP_ACTION_NONE);

	/* Triple tap: reported on the third tap. */
	solisona_tap_init(&t);
	now = 0u;
	feed_rest(&t, &now, 5);
	feed_tap(&t, &now);
	feed_rest(&t, &now, 12);
	feed_tap(&t, &now);
	feed_rest(&t, &now, 12);
	(void)solisona_tap_feed(&t, 0, 0, 1900, now);
	now += 10u;
	ev = solisona_tap_feed(&t, 0, 0, 1000, now);
	now += 10u;
	CHECK(ev == SOLISONA_TAP_TRIPLE);
	now += 1000u;
	CHECK(solisona_tap_tick(&t, now) == SOLISONA_TAP_NONE);
	CHECK(solisona_tap_action_for(SOLISONA_TAP_TRIPLE, 1u, 1u) == SOLISONA_TAP_ACTION_TOGGLE_SAFEMUTE);
	CHECK(solisona_tap_action_for(SOLISONA_TAP_TRIPLE, 1u, 2u) ==
	      SOLISONA_TAP_ACTION_TOGGLE_DIAG_RECORDING);
	CHECK(solisona_tap_action_for(SOLISONA_TAP_TRIPLE, 1u, 3u) == SOLISONA_TAP_ACTION_SAVE_PRETRIGGER);
	CHECK(solisona_tap_action_for(SOLISONA_TAP_TRIPLE, 1u, 0u) == SOLISONA_TAP_ACTION_NONE);

	/* Single tap never produces a gesture. */
	solisona_tap_init(&t);
	now = 0u;
	feed_rest(&t, &now, 5);
	feed_tap(&t, &now);
	now += 2000u;
	CHECK(solisona_tap_tick(&t, now) == SOLISONA_TAP_NONE);

	/* Two taps far apart are not a double tap. */
	solisona_tap_init(&t);
	now = 0u;
	feed_rest(&t, &now, 5);
	feed_tap(&t, &now);
	feed_rest(&t, &now, 80);
	feed_tap(&t, &now);
	now += 1000u;
	CHECK(solisona_tap_tick(&t, now) == SOLISONA_TAP_NONE);

	/* A long sustained bump (e.g. putting the aid down) is not a tap. */
	solisona_tap_init(&t);
	now = 0u;
	feed_rest(&t, &now, 5);
	for (int i = 0; i < 30; ++i) {
		(void)solisona_tap_feed(&t, 0, 0, 2000, now);
		now += 10u;
	}
	feed_rest(&t, &now, 5);
	for (int i = 0; i < 30; ++i) {
		(void)solisona_tap_feed(&t, 0, 0, 2000, now);
		now += 10u;
	}
	feed_rest(&t, &now, 5);
	now += 1000u;
	CHECK(solisona_tap_tick(&t, now) == SOLISONA_TAP_NONE);
}

static void test_long_write_and_imu_regs(void)
{
	printf("Long Write reassembly (0x0004) & BMI270 DRDY registers\n");
	struct solisona_lw_buf lw;
	struct solisona_device dev;
	struct solisona_fitting f;
	uint8_t pkt[SOLISONA_FITTING_LEN];

	solisona_device_init(&dev, SOLISONA_EAR_LEFT);
	solisona_device_default_fitting(&f, SOLISONA_EAR_LEFT, 7u);
	f.operation = SOLISONA_FIT_STAGE;
	CHECK(solisona_encode_fitting(&f, pkt, sizeof(pkt)) == (int)sizeof(pkt));

	/* 1. Contiguous 20-byte chunked Long Write -> execute -> apply succeeds. */
	solisona_lw_reset(&lw);
	CHECK(!lw.active && lw.written == 0u);
	for (size_t off = 0; off < sizeof(pkt); off += 20u) {
		size_t chunk = (sizeof(pkt) - off < 20u) ? (sizeof(pkt) - off) : 20u;
		CHECK(solisona_lw_prepare(&lw, (uint16_t)off, &pkt[off], chunk, sizeof(pkt)) ==
		      SOLISONA_OK);
	}
	CHECK(lw.active && lw.written == sizeof(pkt));
	CHECK(solisona_lw_execute(&lw, sizeof(pkt)) == SOLISONA_OK);
	CHECK(!lw.active);
	CHECK(solisona_apply_fitting_write(&dev, lw.data, sizeof(pkt)) == SOLISONA_OK);
	CHECK(dev.staged_valid && dev.staged.table_id == 7u);

	/* 2. Execute without active prepare fails. */
	CHECK(solisona_lw_execute(&lw, sizeof(pkt)) == SOLISONA_ERR_BAD_PACKET);

	/* 3. Partial prepare -> execute fails and clears buffer. */
	CHECK(solisona_lw_prepare(&lw, 0u, pkt, 20u, sizeof(pkt)) == SOLISONA_OK);
	CHECK(solisona_lw_execute(&lw, sizeof(pkt)) == SOLISONA_ERR_BAD_PACKET);
	CHECK(!lw.active && lw.written == 0u);

	/* 4. Gapped offset rejected (0x07) and resets state. */
	CHECK(solisona_lw_prepare(&lw, 0u, pkt, 20u, sizeof(pkt)) == SOLISONA_OK);
	CHECK(solisona_lw_prepare(&lw, 24u, &pkt[24], 20u, sizeof(pkt)) == 0x07u);
	CHECK(!lw.active && lw.written == 0u);

	/* 5. Overlapping offset rejected (0x07) and resets state. */
	CHECK(solisona_lw_prepare(&lw, 0u, pkt, 20u, sizeof(pkt)) == SOLISONA_OK);
	CHECK(solisona_lw_prepare(&lw, 10u, &pkt[10], 20u, sizeof(pkt)) == 0x07u);
	CHECK(!lw.active && lw.written == 0u);

	/* 6. Overflow past expect rejected (0x07). */
	CHECK(solisona_lw_prepare(&lw, 0u, pkt, 120u, sizeof(pkt)) == SOLISONA_OK);
	CHECK(solisona_lw_prepare(&lw, 120u, &pkt[120], 20u, sizeof(pkt)) == 0x07u);
	CHECK(!lw.active && lw.written == 0u);

	/* 7. Restart at offset 0 cleanly overwrites prior partial prepare. */
	CHECK(solisona_lw_prepare(&lw, 0u, pkt, 20u, sizeof(pkt)) == SOLISONA_OK);
	CHECK(solisona_lw_prepare(&lw, 0u, pkt, sizeof(pkt), sizeof(pkt)) == SOLISONA_OK);
	CHECK(solisona_lw_execute(&lw, sizeof(pkt)) == SOLISONA_OK);

	/* 8. Disconnect reset clears in-progress Long Write. */
	CHECK(solisona_lw_prepare(&lw, 0u, pkt, 40u, sizeof(pkt)) == SOLISONA_OK);
	solisona_lw_reset(&lw);
	CHECK(!lw.active && lw.written == 0u);
	CHECK(solisona_lw_execute(&lw, sizeof(pkt)) == SOLISONA_ERR_BAD_PACKET);

	/* 9. BMI270 DRDY / low-power register constants match datasheet. */
	CHECK(BMI270_REG_PWR_CONF == 0x7Cu);
	CHECK(BMI270_REG_INT1_IO_CTRL == 0x53u);
	CHECK(BMI270_REG_INT_MAP_DATA == 0x58u);
	CHECK(BMI270_INT1_IO_CTRL_OUT_HIGH == 0x0Au);
	CHECK(BMI270_INT_MAP_DATA_DRDY_INT1 == 0x04u);
	CHECK(BMI270_PWR_CONF_ADV_PS == 0x01u);
}


/* ------------------------------------ Q1.23 Safeload, IEC 711 & GATT Sync */

struct sl_txn {
	uint16_t reg;
	size_t len;
	uint8_t data[24];
};

struct mock_sl_bus {
	struct sl_txn txns[128];
	size_t count;
	uint32_t delay_ms_total;
	uint8_t dac_ctrl2;
	bool fail_next;
};

static int mock_sl_write(void *ctx, uint16_t reg, const uint8_t *data, size_t len)
{
	struct mock_sl_bus *m = (struct mock_sl_bus *)ctx;

	if (m->fail_next) {
		m->fail_next = false;
		return -1;
	}
	if (reg == ADAU1787_REG_DAC_CTRL2 && len >= 1u) {
		m->dac_ctrl2 = data[0];
	}
	if (m->count < 128u) {
		struct sl_txn *t = &m->txns[m->count++];
		size_t copy = len < sizeof(t->data) ? len : sizeof(t->data);
		t->reg = reg;
		t->len = len;
		if (copy > 0u) {
			memcpy(t->data, data, copy);
		}
	}
	return 0;
}

static int mock_sl_read(void *ctx, uint16_t reg, uint8_t *data, size_t len)
{
	struct mock_sl_bus *m = (struct mock_sl_bus *)ctx;

	if (reg == ADAU1787_REG_DAC_CTRL2 && len >= 1u) {
		data[0] = m->dac_ctrl2;
		return 0;
	}
	memset(data, 0, len);
	return 0;
}

static void mock_sl_delay(void *ctx, uint32_t ms)
{
	struct mock_sl_bus *m = (struct mock_sl_bus *)ctx;

	m->delay_ms_total += ms;
}

static void test_q123_safeload_and_gatt_sync(void)
{
	struct mock_sl_bus m;
	struct adau1787_bus bus = {mock_sl_write, mock_sl_read, mock_sl_delay, &m};
	struct solisona_device dev;
	struct adau1787_dsp_bank bank;
	struct adau1787_dsp_bank bank2;
	uint8_t be[4];

	printf("ADAU1787 Q1.23/5.23 packing, Safeload, IEC 711 gate, 2D pad & GATT sync\n");

	/* 1. Q1.23 / Q5.23 saturation clamping & big-endian packing/unpacking. */
	CHECK(adau1787_clamp_q1_23(99999999LL) == SOLISONA_ADAU1787_Q1_23_MAX);
	CHECK(adau1787_clamp_q1_23(-99999999LL) == SOLISONA_ADAU1787_Q1_23_MIN);
	CHECK(adau1787_clamp_q1_23(0LL) == 0);
	CHECK(adau1787_clamp_q5_23(999999999LL) == SOLISONA_ADAU1787_Q5_23_MAX);
	CHECK(adau1787_clamp_q5_23(-999999999LL) == SOLISONA_ADAU1787_Q5_23_MIN);

	adau1787_pack_q23_be(0x007FFFFF, be);
	CHECK(be[0] == 0x00u && be[1] == 0x7Fu && be[2] == 0xFFu && be[3] == 0xFFu);
	CHECK(adau1787_unpack_q23_be(be) == 0x007FFFFF);

	adau1787_pack_q23_be(-16622642, be); /* HPF b1 from solisona_adau1787_regs.h */
	CHECK(adau1787_unpack_q23_be(be) == -16622642);
	CHECK(be[0] == 0xFFu); /* sign-extended 32-bit big-endian two's complement */

	/* 2. Pure-integer conversions match sim/dsp Q1.23 / 5.23 bit-for-bit. */
	CHECK(adau1787_cdb_to_gain_norm_q1_23(0) == 0);
	CHECK(adau1787_cdb_to_gain_norm_q1_23(-500) == 0); /* clamped >= 0 dB */
	CHECK(adau1787_cdb_to_gain_norm_q1_23(2145) == 2811494); /* 21.45 / 64 * 2^23 */
	CHECK(adau1787_cdb_to_gain_norm_q1_23(9000) ==
	      adau1787_cdb_to_gain_norm_q1_23(4500)); /* clamped <= 45 dB */
	CHECK(adau1787_dspl_to_level_norm_q1_23(500u) == 3276800); /* 50 / 128 * 2^23 */
	CHECK(adau1787_cpct_to_q5_23(200u) == 16777216); /* 2.0 * 2^23 */
	CHECK(adau1787_mpo_dspl_to_linear_q1_23(1100u) == SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23);
	CHECK(adau1787_mpo_dspl_to_linear_q1_23(1250u) ==
	      SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23); /* hard-clamped <= 110 dB SPL */
	CHECK(adau1787_mpo_dspl_to_linear_q1_23(1000u) <
	      adau1787_mpo_dspl_to_linear_q1_23(1100u));

	/* 3. All 4 presets match sim/dsp exported bank_crc32 bit-for-bit. */
	for (uint8_t p = 0u; p < SOLISONA_ADAU1787_NUM_PRESETS; ++p) {
		CHECK(adau1787_build_dsp_bank_from_preset(p, &bank) == ADAU1787_OK);
		CHECK(bank.crc32 == solisona_adau1787_presets[p].bank_crc32);
		CHECK(bank.mpo_applied_dspl <= SOLISONA_ADAU1787_MPO_MAX_DSPL);
		CHECK(bank.mpo_linear_peak_q1_23 <= SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23);
	}
	CHECK(adau1787_build_dsp_bank_from_preset(0u, &bank) == ADAU1787_OK);
	CHECK(bank.crc32 == SOLISONA_ADAU1787_DEFAULT_BANK_CRC32);
	/* Music preset (index 2) carries -9.0 dB PGA backoff & expansion disabled. */
	CHECK(adau1787_build_dsp_bank_from_preset(2u, &bank) == ADAU1787_OK);
	CHECK(bank.adc_pga_backoff_db_x10 == -90);
	CHECK((bank.flags & SOLISONA_PRESET_FLAG_MUSIC_HEADROOM) != 0u);
	CHECK((bank.flags & SOLISONA_PRESET_FLAG_EXPANSION) == 0u);
	CHECK(adau1787_build_dsp_bank_from_preset(4u, &bank) == ADAU1787_ERR_ARG);

	/* 4. SigmaDSP Software Safeload transaction sequence (Table 18, ADAU1787 Rev. A p. 45). */
	memset(&m, 0, sizeof(m));
	{
		const int32_t words[2] = {0x00112233, -0x00445566};
		CHECK(adau1787_sdsp_safeload_write(&bus, 0x0010u, words, 2u) == ADAU1787_OK);
		CHECK(m.count == 3u);
		/* Write 0: 0x0001..0x0002 data slots (8 bytes big-endian). */
		CHECK(m.txns[0].reg == ADAU1787_SDSP_SL_DATA0 && m.txns[0].len == 8u);
		CHECK(adau1787_unpack_q23_be(&m.txns[0].data[0]) == 0x00112233);
		CHECK(adau1787_unpack_q23_be(&m.txns[0].data[4]) == -0x00445566);
		/* Write 1: 0x0006 target address with offset of -1 -> 0x000F. */
		CHECK(m.txns[1].reg == ADAU1787_SDSP_SL_TARGET && m.txns[1].len == 4u);
		CHECK(adau1787_unpack_q23_be(m.txns[1].data) == 0x000F);
		/* Write 2: 0x0007 num words = 2 triggers atomic next-frame swap. */
		CHECK(m.txns[2].reg == ADAU1787_SDSP_SL_NUM_WORDS && m.txns[2].len == 4u);
		CHECK(adau1787_unpack_q23_be(m.txns[2].data) == 2);
		CHECK(m.delay_ms_total >= 1u);
		/* Reject protected safeload slot addresses (< 0x0008) and bad counts. */
		CHECK(adau1787_sdsp_safeload_write(&bus, 0x0007u, words, 1u) == ADAU1787_ERR_ARG);
		CHECK(adau1787_sdsp_safeload_write(&bus, 0x0010u, words, 0u) == ADAU1787_ERR_ARG);
		CHECK(adau1787_sdsp_safeload_write(&bus, 0x0010u, words, 6u) == ADAU1787_ERR_ARG);
	}

	/* 5. FastDSP Hardware Safeload biquad sequence (0xC06A, 0xC06B..0xC07E, 0xC07F=1). */
	memset(&m, 0, sizeof(m));
	CHECK(adau1787_fdsp_safeload_biquad(&bus, 3u, &solisona_adau1787_hpf_100hz[0]) == ADAU1787_OK);
	CHECK(m.count == 3u);
	CHECK(m.txns[0].reg == ADAU1787_FDSP_SL_ADDR && m.txns[0].len == 1u && m.txns[0].data[0] == 3u);
	CHECK(m.txns[1].reg == ADAU1787_FDSP_SL_P0_3 && m.txns[1].len == 20u);
	CHECK(adau1787_unpack_q23_be(&m.txns[1].data[0]) == solisona_adau1787_hpf_100hz[0].b0);
	CHECK(adau1787_unpack_q23_be(&m.txns[1].data[12]) == solisona_adau1787_hpf_100hz[0].a1_sigma);
	CHECK(adau1787_unpack_q23_be(&m.txns[1].data[16]) == solisona_adau1787_hpf_100hz[0].a2_sigma);
	CHECK(m.txns[2].reg == ADAU1787_FDSP_SL_UPDATE && m.txns[2].len == 1u && m.txns[2].data[0] == 1u);
	CHECK(adau1787_fdsp_safeload_biquad(&bus, 64u, &solisona_adau1787_hpf_100hz[0]) == ADAU1787_ERR_ARG);

	/* 6. Static filterbank safeload writes 1 HPF + 28 LR4 biquads = 29 * 3 = 87 I2C txns. */
	memset(&m, 0, sizeof(m));
	CHECK(adau1787_load_filterbank_safeload(&bus) == ADAU1787_OK);
	CHECK(m.count == 87u);
	CHECK(adau1787_unpack_q23_be(m.txns[1].data) == (int32_t)(SOLISONA_ADAU1787_PARAM_HPF_BASE - 1u));

	/* 7. IEC 711 uncalibrated mute lock & <= 110 dB SPL MPO hard-cap enforcement. */
	solisona_device_init(&dev, SOLISONA_EAR_LEFT);
	CHECK(!dev.calibration_valid);
	CHECK(adau1787_build_dsp_bank(&dev, &bank) == ADAU1787_OK);
	memset(&m, 0, sizeof(m));
	m.dac_ctrl2 = 0x04u; /* pretend DAC unmuted */
	CHECK(adau1787_apply_dsp_bank(&bus, &dev, &bank) == ADAU1787_ERR_UNCALIBRATED);
	CHECK((m.dac_ctrl2 & ADAU1787_DAC0_MUTE_BIT) != 0u); /* forced hard mute */
	CHECK(adau1787_unmute_gated(&bus, &dev, 1u) == ADAU1787_ERR_UNCALIBRATED);

	/* Forged bank with MPO > 110.0 dB SPL is refused even when calibrated. */
	dev.calibration_valid = true;
	bank2 = bank;
	bank2.mpo_applied_dspl = 1105u;
	memset(&m, 0, sizeof(m));
	CHECK(adau1787_apply_dsp_bank(&bus, &dev, &bank2) == ADAU1787_ERR_MPO_EXCEEDED);
	CHECK((m.dac_ctrl2 & ADAU1787_DAC0_MUTE_BIT) != 0u);

	bank2 = bank;
	bank2.mpo_linear_peak_q1_23 = SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23 + 1;
	CHECK(adau1787_apply_dsp_bank(&bus, &dev, &bank2) == ADAU1787_ERR_MPO_EXCEEDED);

	/* 8. 2D Gain x Brightness (-6..+6 dB) Q1.23 scaling without clipping or UB. */
	CHECK(adau1787_fine_tune_band_delta_cdb(0u, 0, 0) == 0);
	CHECK(adau1787_fine_tune_band_delta_cdb(7u, 0, 0) == 0);
	/* +6 dB brightness tilts -6 dB at 250 Hz (band 0) to +6 dB at 8 kHz (band 7). */
	CHECK(adau1787_fine_tune_band_delta_cdb(0u, 0, 12) == -600);
	CHECK(adau1787_fine_tune_band_delta_cdb(7u, 0, 12) == 600);
	CHECK(adau1787_fine_tune_band_delta_cdb(0u, 12, 12) == 0);
	CHECK(adau1787_fine_tune_band_delta_cdb(7u, 12, 12) == 1200);
	/* Out-of-range control write for SOLISONA_OP_FINE_TUNE_2D rejected. */
	{
		uint8_t cmd[SOLISONA_CONTROL_LEN];
		struct solisona_control c = {SOLISONA_OP_FINE_TUNE_2D, (uint8_t)(int8_t)13, 0, 0, 1u};
		CHECK(solisona_encode_control(&c, cmd, sizeof(cmd)) == (int)sizeof(cmd));
		CHECK(solisona_apply_control(&dev, cmd, sizeof(cmd)) == SOLISONA_ERR_OUT_OF_RANGE);
	}

	/* 9. Full GATT write -> workqueue dispatch -> ADAU1787 Q1.23 safeload -> NVS -> CRC32 notify. */
	{
		uint8_t cmd[SOLISONA_CONTROL_LEN];
		uint8_t dsp_pkt[SOLISONA_DSP_STATE_LEN];
		struct solisona_control c;
		struct solisona_dsp_state st_in, st_out;
		uint32_t crc_before;

		solisona_device_init(&dev, SOLISONA_EAR_LEFT);
		/* Store IEC 711 coupler offset via 0x0003 MPO write (sets calibration_valid = true). */
		{
			struct solisona_mpo_write mw = {1000u, -15, 0u, false, true};
			uint8_t mpkt[SOLISONA_MPO_WRITE_LEN];
			CHECK(solisona_encode_mpo_write(&mw, mpkt, sizeof(mpkt)) == (int)sizeof(mpkt));
			CHECK(solisona_apply_mpo_write(&dev, mpkt, sizeof(mpkt)) == SOLISONA_OK);
			CHECK(dev.calibration_valid && dev.dsp_update_mpo && dev.persist_settings);
		}
		memset(&m, 0, sizeof(m));
		CHECK(solisona_dsp_sync_work(&dev, &bus, &bank) == ADAU1787_OK);
		CHECK(dev.dsp_synced && !dev.dsp_update_mpo && !dev.dsp_reload_fitting);
		/* 8 bands * 3 safeloads + 1 tail safeload = 25 safeloads * 3 I2C writes = 75 txns. */
		CHECK(m.count == 75u);
		crc_before = dev.dsp_bank_crc32;
		CHECK(crc_before != 0u);

		/* Apply 2D Gain x Brightness (+3.0 dB gain, +4.0 dB brightness) via GATT 0x0002. */
		c = (struct solisona_control){SOLISONA_OP_FINE_TUNE_2D, (uint8_t)(int8_t)6, 8, 0, 2u};
		CHECK(solisona_encode_control(&c, cmd, sizeof(cmd)) == (int)sizeof(cmd));
		CHECK(solisona_apply_control(&dev, cmd, sizeof(cmd)) == SOLISONA_OK);
		CHECK(dev.dsp_reload_fitting && dev.persist_settings);

		/* Workqueue pushes updated Q1.23 bank and updates CRC32. */
		memset(&m, 0, sizeof(m));
		CHECK(solisona_dsp_sync_work(&dev, &bus, &bank2) == ADAU1787_OK);
		CHECK(dev.dsp_synced && !dev.dsp_reload_fitting);
		CHECK(dev.dsp_bank_crc32 != crc_before);
		/* Band 7 (8 kHz) gain increased relative to neutral bank without overflow. */
		CHECK(bank2.bands[7].gain_conv_db_norm_q1_23 > bank.bands[7].gain_conv_db_norm_q1_23);
		CHECK(bank2.bands[7].gain_conv_db_norm_q1_23 <= SOLISONA_ADAU1787_Q1_23_MAX);

		/* Switch to Music preset (2) via GATT 0x0002 and verify CRC32 & ballistics update. */
		c = (struct solisona_control){SOLISONA_OP_SET_PRESET, 2u, 0, 0, 3u};
		CHECK(solisona_encode_control(&c, cmd, sizeof(cmd)) == (int)sizeof(cmd));
		CHECK(solisona_apply_control(&dev, cmd, sizeof(cmd)) == SOLISONA_OK);
		CHECK(solisona_dsp_sync_work(&dev, &bus, &bank2) == ADAU1787_OK);
		CHECK(bank2.active_preset == 2u);
		CHECK((bank2.flags & SOLISONA_PRESET_FLAG_MUSIC_HEADROOM) != 0u);
		CHECK(bank2.bands[0].alpha_attack_q1_23 == solisona_adau1787_presets[2].alpha_attack_q1_23);

		/* Encode & decode 0x0009 DSP State & CRC32 notify packet. */
		solisona_device_build_dsp_state(&dev, &st_in);
		CHECK(solisona_encode_dsp_state(&st_in, dsp_pkt, sizeof(dsp_pkt)) == (int)sizeof(dsp_pkt));
		CHECK(solisona_decode_dsp_state(dsp_pkt, sizeof(dsp_pkt), &st_out) == SOLISONA_OK);
		CHECK(st_out.active_preset == 2u);
		CHECK(st_out.reg_map_version == SOLISONA_ADAU1787_REG_MAP_VERSION);
		CHECK(st_out.bank_crc32 == dev.dsp_bank_crc32);
		CHECK(st_out.mpo_applied_dspl <= SOLISONA_MAX_MPO_DSPL);
		CHECK((st_out.flags & SOLISONA_DSP_FLAG_CAL_VALID) != 0u);
		CHECK((st_out.flags & SOLISONA_DSP_FLAG_SYNCED) != 0u);
		CHECK(st_out.fine_tune_gain_db_x2 == 6 && st_out.fine_tune_brightness_db_x2 == 8);
		/* Flip a bit -> CRC-16 check rejects corrupt 0x0009 packet. */
		dsp_pkt[5] ^= 0x01u;
		CHECK(solisona_decode_dsp_state(dsp_pkt, sizeof(dsp_pkt), &st_out) == SOLISONA_ERR_CRC);
	}
}

int main(void)
{
	test_crc();
	test_status();
	test_control();
	test_mpo();
	test_fitting();
	test_sync();
	test_raw();
	test_blend();
	test_comfort();
	test_adau();
	test_taps();
	test_long_write_and_imu_regs();
	test_q123_safeload_and_gatt_sync();
	printf("\n%d/%d checks passed\n", tests_run - tests_failed, tests_run);
	return tests_failed == 0 ? 0 : 1;
}
