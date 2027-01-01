/*
 * Solisona Stage 2 nRF5340 wearable firmware: portable Solisona Control Service codec.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include "solisona_gatt_codec.h"

#include <string.h>

/* ------------------------------------------------------------ helpers */

static void put_u16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xFFu);
	p[1] = (uint8_t)(v >> 8);
}

static uint16_t get_u16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int16_t get_i16(const uint8_t *p)
{
	return (int16_t)get_u16(p);
}

uint16_t solisona_crc16_ccitt_false(const uint8_t *data, size_t len)
{
	uint16_t crc = 0xFFFFu;

	for (size_t i = 0; i < len; ++i) {
		crc ^= (uint16_t)((uint16_t)data[i] << 8);
		for (int bit = 0; bit < 8; ++bit) {
			if ((crc & 0x8000u) != 0u) {
				crc = (uint16_t)((uint16_t)(crc << 1) ^ 0x1021u);
			} else {
				crc = (uint16_t)(crc << 1);
			}
		}
	}
	return crc;
}

void solisona_append_crc16_le(uint8_t *buf, size_t body_len)
{
	put_u16(&buf[body_len], solisona_crc16_ccitt_false(buf, body_len));
}

bool solisona_verify_crc16_le(const uint8_t *buf, size_t total_len)
{
	if (total_len < 3u) {
		return false;
	}
	return get_u16(&buf[total_len - 2u]) == solisona_crc16_ccitt_false(buf, total_len - 2u);
}

/* Check exact length, then CRC. Returns SOLISONA_OK or an error. */
static uint8_t check_frame(const uint8_t *in, size_t len, size_t expect)
{
	if (in == NULL || len != expect) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	if (!solisona_verify_crc16_le(in, len)) {
		return SOLISONA_ERR_CRC;
	}
	return SOLISONA_OK;
}

uint16_t solisona_mpo_lock(uint16_t v_dspl)
{
	if (v_dspl > SOLISONA_MAX_MPO_DSPL) {
		return SOLISONA_MAX_MPO_DSPL;
	}
	if (v_dspl < SOLISONA_MIN_MPO_DSPL) {
		return SOLISONA_MIN_MPO_DSPL;
	}
	return v_dspl;
}

/* ------------------------------------------------------------ 0x0001 */

int solisona_encode_status(const struct solisona_status *s, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_STATUS_LEN) {
		return -1;
	}
	memset(out, 0, SOLISONA_STATUS_LEN);
	out[0] = s->protocol_version;
	out[1] = s->ear_side;
	out[2] = s->output_state;
	out[3] = s->active_preset;
	out[4] = (uint8_t)(s->flags & 0x7Fu);
	out[5] = s->sled_type;
	put_u16(&out[6], s->batt_mv);
	out[8] = s->battery_pct;
	put_u16(&out[9], s->runtime_min);
	put_u16(&out[11], s->dsp_fault_flags);
	put_u16(&out[13], solisona_mpo_lock(s->mpo_applied_dspl));
	out[15] = (uint8_t)s->volume_trim_db;
	put_u16(&out[16], s->sync_seq);
	solisona_append_crc16_le(out, SOLISONA_STATUS_LEN - 2u);
	return (int)SOLISONA_STATUS_LEN;
}

int solisona_decode_status(const uint8_t *in, size_t len, struct solisona_status *out)
{
	uint8_t err = check_frame(in, len, SOLISONA_STATUS_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	out->protocol_version = in[0];
	out->ear_side = in[1];
	out->output_state = in[2];
	out->active_preset = in[3];
	out->flags = in[4];
	out->sled_type = in[5];
	out->batt_mv = get_u16(&in[6]);
	out->battery_pct = in[8];
	out->runtime_min = get_u16(&in[9]);
	out->dsp_fault_flags = get_u16(&in[11]);
	out->mpo_applied_dspl = get_u16(&in[13]);
	out->volume_trim_db = (int8_t)in[15];
	out->sync_seq = get_u16(&in[16]);
	return SOLISONA_OK;
}

/* ------------------------------------------------------------ 0x0002 */

int solisona_encode_control(const struct solisona_control *c, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_CONTROL_LEN) {
		return -1;
	}
	out[0] = c->opcode;
	out[1] = c->arg0;
	out[2] = (uint8_t)c->arg1;
	out[3] = (uint8_t)c->arg2;
	out[4] = c->txn;
	out[5] = 0u;
	return (int)SOLISONA_CONTROL_LEN;
}

int solisona_decode_control(const uint8_t *in, size_t len, struct solisona_control *out)
{
	if (in == NULL || len != SOLISONA_CONTROL_LEN) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	out->opcode = in[0];
	out->arg0 = in[1];
	out->arg1 = (int8_t)in[2];
	out->arg2 = (int8_t)in[3];
	out->txn = in[4];
	return SOLISONA_OK;
}

/* ------------------------------------------------------------ 0x0003 */

int solisona_encode_mpo_write(const struct solisona_mpo_write *w, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_MPO_WRITE_LEN) {
		return -1;
	}
	out[0] = SOLISONA_PROTOCOL_VERSION;
	put_u16(&out[1], w->ceiling_dspl);
	put_u16(&out[3], (uint16_t)w->coupler_offset_ddb);
	put_u16(&out[5], w->confirm_token);
	out[7] = (uint8_t)((w->user_confirmed_increase ? 1u : 0u) |
			   (w->store_coupler_offset ? 2u : 0u));
	solisona_append_crc16_le(out, SOLISONA_MPO_WRITE_LEN - 2u);
	return (int)SOLISONA_MPO_WRITE_LEN;
}

int solisona_decode_mpo_write(const uint8_t *in, size_t len, struct solisona_mpo_write *out)
{
	uint8_t err = check_frame(in, len, SOLISONA_MPO_WRITE_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	if (in[0] != SOLISONA_PROTOCOL_VERSION) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	out->ceiling_dspl = get_u16(&in[1]);
	out->coupler_offset_ddb = get_i16(&in[3]);
	out->confirm_token = get_u16(&in[5]);
	out->user_confirmed_increase = (in[7] & 1u) != 0u;
	out->store_coupler_offset = (in[7] & 2u) != 0u;
	return SOLISONA_OK;
}

int solisona_encode_mpo_read(const struct solisona_mpo_read *r, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_MPO_READ_LEN) {
		return -1;
	}
	out[0] = SOLISONA_PROTOCOL_VERSION;
	put_u16(&out[1], r->ceiling_requested_dspl);
	put_u16(&out[3], solisona_mpo_lock(r->ceiling_applied_dspl));
	put_u16(&out[5], (uint16_t)r->coupler_offset_ddb);
	out[7] = (uint8_t)((r->calibration_valid ? 1u : 0u) | (r->last_write_rejected ? 2u : 0u));
	put_u16(&out[8], r->confirm_token);
	solisona_append_crc16_le(out, SOLISONA_MPO_READ_LEN - 2u);
	return (int)SOLISONA_MPO_READ_LEN;
}

int solisona_decode_mpo_read(const uint8_t *in, size_t len, struct solisona_mpo_read *out)
{
	uint8_t err = check_frame(in, len, SOLISONA_MPO_READ_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	out->ceiling_requested_dspl = get_u16(&in[1]);
	out->ceiling_applied_dspl = get_u16(&in[3]);
	out->coupler_offset_ddb = get_i16(&in[5]);
	out->calibration_valid = (in[7] & 1u) != 0u;
	out->last_write_rejected = (in[7] & 2u) != 0u;
	out->confirm_token = get_u16(&in[8]);
	return SOLISONA_OK;
}

/* ------------------------------------------------------------ 0x0004 */

int solisona_encode_fitting(const struct solisona_fitting *f, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_FITTING_LEN) {
		return -1;
	}
	memset(out, 0, SOLISONA_FITTING_LEN);
	out[0] = SOLISONA_PROTOCOL_VERSION;
	out[1] = f->operation;
	out[2] = f->ear;
	out[3] = (uint8_t)SOLISONA_BAND_COUNT;
	put_u16(&out[4], f->table_id);
	for (size_t i = 0; i < SOLISONA_BAND_COUNT; ++i) {
		const struct solisona_band *b = &f->bands[i];
		size_t o = 6u + i * 16u;

		put_u16(&out[o + 0], (uint16_t)b->gain_50_cdb);
		put_u16(&out[o + 2], (uint16_t)b->gain_65_cdb);
		put_u16(&out[o + 4], (uint16_t)b->gain_80_cdb);
		put_u16(&out[o + 6], b->kneepoint_dspl);
		put_u16(&out[o + 8], b->ratio_cpct);
		put_u16(&out[o + 10], b->attack_dms);
		put_u16(&out[o + 12], b->release_ms);
		put_u16(&out[o + 14], b->band_mpo_dspl);
	}
	put_u16(&out[134], f->expansion_threshold_dspl);
	solisona_append_crc16_le(out, SOLISONA_FITTING_LEN - 2u);
	return (int)SOLISONA_FITTING_LEN;
}

int solisona_decode_fitting(const uint8_t *in, size_t len, struct solisona_fitting *out)
{
	uint8_t err = check_frame(in, len, SOLISONA_FITTING_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	if (in[0] != SOLISONA_PROTOCOL_VERSION || in[3] != SOLISONA_BAND_COUNT) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	if (in[2] != SOLISONA_EAR_LEFT && in[2] != SOLISONA_EAR_RIGHT) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	if (in[1] > SOLISONA_FIT_DISCARD) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	out->operation = in[1];
	out->ear = in[2];
	out->table_id = get_u16(&in[4]);
	out->expansion_threshold_dspl = get_u16(&in[134]);
	for (size_t i = 0; i < SOLISONA_BAND_COUNT; ++i) {
		struct solisona_band *b = &out->bands[i];
		size_t o = 6u + i * 16u;

		b->gain_50_cdb = get_i16(&in[o + 0]);
		b->gain_65_cdb = get_i16(&in[o + 2]);
		b->gain_80_cdb = get_i16(&in[o + 4]);
		b->kneepoint_dspl = get_u16(&in[o + 6]);
		b->ratio_cpct = get_u16(&in[o + 8]);
		b->attack_dms = get_u16(&in[o + 10]);
		b->release_ms = get_u16(&in[o + 12]);
		b->band_mpo_dspl = get_u16(&in[o + 14]);
	}

	/* Range checks only matter for a table that will be staged. */
	if (out->operation != SOLISONA_FIT_STAGE) {
		return SOLISONA_OK;
	}
	if (out->expansion_threshold_dspl < 100u || out->expansion_threshold_dspl > 800u) {
		return SOLISONA_ERR_OUT_OF_RANGE;
	}
	for (size_t i = 0; i < SOLISONA_BAND_COUNT; ++i) {
		const struct solisona_band *b = &out->bands[i];

		if (b->band_mpo_dspl > SOLISONA_MAX_MPO_DSPL) {
			return SOLISONA_ERR_MPO_ABOVE_MAX;
		}
		if (b->band_mpo_dspl < SOLISONA_MIN_MPO_DSPL ||
		    b->gain_50_cdb < -2000 || b->gain_50_cdb > 6000 ||
		    b->gain_65_cdb < -2000 || b->gain_65_cdb > 6000 ||
		    b->gain_80_cdb < -2000 || b->gain_80_cdb > 6000 ||
		    b->ratio_cpct < 100u || b->ratio_cpct > 400u ||
		    b->attack_dms < 1u || b->attack_dms > 1000u ||
		    b->release_ms < 1u || b->release_ms > 2000u) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
	}
	return SOLISONA_OK;
}

/* ------------------------------------------------------------ 0x0005 */

int solisona_encode_sync(const struct solisona_sync *s, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_SYNC_LEN) {
		return -1;
	}
	put_u16(&out[0], s->sync_seq);
	out[2] = s->origin;
	out[3] = s->preset;
	out[4] = (uint8_t)s->volume_trim_l;
	out[5] = (uint8_t)s->volume_trim_r;
	out[6] = s->mute_state;
	out[7] = s->linked_volume ? 1u : 0u;
	put_u16(&out[8], s->age_ms);
	solisona_append_crc16_le(out, SOLISONA_SYNC_LEN - 2u);
	return (int)SOLISONA_SYNC_LEN;
}

int solisona_decode_sync(const uint8_t *in, size_t len, struct solisona_sync *out)
{
	uint8_t err = check_frame(in, len, SOLISONA_SYNC_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	out->sync_seq = get_u16(&in[0]);
	out->origin = in[2];
	out->preset = in[3];
	out->volume_trim_l = (int8_t)in[4];
	out->volume_trim_r = (int8_t)in[5];
	out->mute_state = in[6];
	out->linked_volume = (in[7] & 1u) != 0u;
	out->age_ms = get_u16(&in[8]);
	return SOLISONA_OK;
}

/* ------------------------------------------------------------ 0x0006 */

int solisona_encode_raw(const struct solisona_raw *r, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_RAW_LEN) {
		return -1;
	}
	out[0] = SOLISONA_PROTOCOL_VERSION;
	out[1] = r->command;
	out[2] = r->state;
	out[3] = r->codec;
	put_u16(&out[4], r->sample_rate_hz);
	out[6] = r->channels;
	out[7] = r->source;
	put_u16(&out[8], r->lc3_bitrate_kbps);
	put_u16(&out[10], r->psm);
	put_u16(&out[12], r->dropped_frames);
	solisona_append_crc16_le(out, SOLISONA_RAW_LEN - 2u);
	return (int)SOLISONA_RAW_LEN;
}

int solisona_decode_raw(const uint8_t *in, size_t len, struct solisona_raw *out)
{
	uint8_t err = check_frame(in, len, SOLISONA_RAW_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	if (in[0] != SOLISONA_PROTOCOL_VERSION) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	out->command = in[1];
	out->state = in[2];
	out->codec = in[3];
	out->sample_rate_hz = get_u16(&in[4]);
	out->channels = in[6];
	out->source = in[7];
	out->lc3_bitrate_kbps = get_u16(&in[8]);
	out->psm = get_u16(&in[10]);
	out->dropped_frames = get_u16(&in[12]);
	return SOLISONA_OK;
}

/* ------------------------------------------------------------ 0x0007 */

int solisona_encode_blend(const struct solisona_blend *b, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_BLEND_LEN) {
		return -1;
	}
	out[0] = SOLISONA_PROTOCOL_VERSION;
	out[1] = b->mode;
	out[2] = b->blend_pct;
	out[3] = (uint8_t)((b->auto_duck ? 1u : 0u) | (b->stream_detected ? 2u : 0u) |
			   (b->mics_ducked ? 4u : 0u));
	put_u16(&out[4], b->release_ms);
	put_u16(&out[6], b->attack_ms);
	out[8] = b->duck_db;
	out[9] = b->rule_calls;
	out[10] = b->rule_media;
	out[11] = b->rule_notifications;
	put_u16(&out[12], b->short_sound_ms);
	out[14] = b->active_type;
	out[15] = b->applied_stream_pct;
	put_u16(&out[16], 0u);
	solisona_append_crc16_le(out, SOLISONA_BLEND_LEN - 2u);
	return (int)SOLISONA_BLEND_LEN;
}

int solisona_encode_blend_write(const struct solisona_blend *b, uint8_t *out, size_t cap)
{
	struct solisona_blend w = *b;

	w.stream_detected = false;
	w.mics_ducked = false;
	w.active_type = 0u;
	w.applied_stream_pct = 0u;
	return solisona_encode_blend(&w, out, cap);
}

static int decode_blend_common(const uint8_t *in, size_t len, struct solisona_blend *out,
			       bool is_write)
{
	uint8_t err = check_frame(in, len, SOLISONA_BLEND_LEN);
	uint8_t flags;

	if (err != SOLISONA_OK) {
		return err;
	}
	if (in[0] != SOLISONA_PROTOCOL_VERSION) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	flags = in[3];
	out->mode = in[1];
	out->blend_pct = in[2];
	out->auto_duck = (flags & 1u) != 0u;
	out->stream_detected = !is_write && (flags & 2u) != 0u;
	out->mics_ducked = !is_write && (flags & 4u) != 0u;
	out->release_ms = get_u16(&in[4]);
	out->attack_ms = get_u16(&in[6]);
	out->duck_db = in[8];
	out->rule_calls = in[9];
	out->rule_media = in[10];
	out->rule_notifications = in[11];
	out->short_sound_ms = get_u16(&in[12]);
	out->active_type = is_write ? 0u : in[14];
	out->applied_stream_pct = is_write ? 0u : in[15];

	if (out->mode > 2u || out->blend_pct > 100u ||
	    out->release_ms < 100u || out->release_ms > 1000u ||
	    out->attack_ms < 10u || out->attack_ms > 500u ||
	    out->duck_db > 12u ||
	    out->rule_calls > 4u || out->rule_media > 4u || out->rule_notifications > 4u ||
	    out->short_sound_ms < 100u || out->short_sound_ms > 10000u) {
		return SOLISONA_ERR_OUT_OF_RANGE;
	}
	return SOLISONA_OK;
}

int solisona_decode_blend(const uint8_t *in, size_t len, struct solisona_blend *out)
{
	return decode_blend_common(in, len, out, false);
}

int solisona_decode_blend_write(const uint8_t *in, size_t len, struct solisona_blend *out)
{
	return decode_blend_common(in, len, out, true);
}

/* ------------------------------------------------------------ 0x0008 */

int solisona_encode_comfort(const struct solisona_comfort *c, uint8_t *out, size_t cap)
{
	if (cap < SOLISONA_COMFORT_LEN) {
		return -1;
	}
	out[0] = SOLISONA_PROTOCOL_VERSION;
	out[1] = c->wind_mode;
	out[2] = c->own_voice;
	out[3] = c->masker_mode;
	out[4] = c->masker_level;
	out[5] = c->tap_double;
	out[6] = c->tap_triple;
	out[7] = (uint8_t)(c->status & 0x0Fu);
	put_u16(&out[8], 0u);
	solisona_append_crc16_le(out, SOLISONA_COMFORT_LEN - 2u);
	return (int)SOLISONA_COMFORT_LEN;
}

int solisona_encode_comfort_write(const struct solisona_comfort *c, uint8_t *out, size_t cap)
{
	struct solisona_comfort w = *c;

	w.status = 0u;
	return solisona_encode_comfort(&w, out, cap);
}

static int decode_comfort_common(const uint8_t *in, size_t len, struct solisona_comfort *out,
				 bool is_write)
{
	uint8_t err = check_frame(in, len, SOLISONA_COMFORT_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	if (in[0] != SOLISONA_PROTOCOL_VERSION) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	out->wind_mode = in[1];
	out->own_voice = in[2];
	out->masker_mode = in[3];
	out->masker_level = in[4];
	out->tap_double = in[5];
	out->tap_triple = in[6];
	out->status = is_write ? 0u : (uint8_t)(in[7] & 0x0Fu);

	if (out->wind_mode > 1u || out->own_voice > 1u || out->masker_mode > 2u ||
	    out->masker_level > 100u || out->tap_double > 1u || out->tap_triple > 3u) {
		return SOLISONA_ERR_OUT_OF_RANGE;
	}
	return SOLISONA_OK;
}

int solisona_decode_comfort(const uint8_t *in, size_t len, struct solisona_comfort *out)
{
	return decode_comfort_common(in, len, out, false);
}

int solisona_decode_comfort_write(const uint8_t *in, size_t len, struct solisona_comfort *out)
{
	return decode_comfort_common(in, len, out, true);
}

/* ------------------------------------------------------------ 0x0009 */

static void put_u32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xFFu);
	p[1] = (uint8_t)((v >> 8) & 0xFFu);
	p[2] = (uint8_t)((v >> 16) & 0xFFu);
	p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t get_u32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[3] << 24);
}

int solisona_encode_dsp_state(const struct solisona_dsp_state *s, uint8_t *out, size_t cap)
{
	if (s == NULL || out == NULL || cap < SOLISONA_DSP_STATE_LEN) {
		return -1;
	}
	out[0] = s->protocol_version;
	out[1] = s->active_preset;
	put_u16(&out[2], s->reg_map_version);
	put_u32(&out[4], s->bank_crc32);
	put_u16(&out[8], solisona_mpo_lock(s->mpo_applied_dspl));
	out[10] = (uint8_t)(s->flags & 0x0Fu);
	out[11] = (uint8_t)s->fine_tune_gain_db_x2;
	out[12] = (uint8_t)s->fine_tune_brightness_db_x2;
	out[13] = 0u;
	solisona_append_crc16_le(out, SOLISONA_DSP_STATE_LEN - 2u);
	return (int)SOLISONA_DSP_STATE_LEN;
}

int solisona_decode_dsp_state(const uint8_t *in, size_t len, struct solisona_dsp_state *out)
{
	uint8_t err = check_frame(in, len, SOLISONA_DSP_STATE_LEN);

	if (err != SOLISONA_OK) {
		return err;
	}
	if (in[0] != SOLISONA_PROTOCOL_VERSION) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	out->protocol_version = in[0];
	out->active_preset = in[1];
	out->reg_map_version = get_u16(&in[2]);
	out->bank_crc32 = get_u32(&in[4]);
	out->mpo_applied_dspl = get_u16(&in[8]);
	out->flags = (uint8_t)(in[10] & 0x0Fu);
	out->fine_tune_gain_db_x2 = (int8_t)in[11];
	out->fine_tune_brightness_db_x2 = (int8_t)in[12];
	if (out->active_preset > 3u ||
	    out->mpo_applied_dspl < SOLISONA_MIN_MPO_DSPL ||
	    out->mpo_applied_dspl > SOLISONA_MAX_MPO_DSPL ||
	    out->fine_tune_gain_db_x2 < SOLISONA_MIN_FINE_TUNE_X2 ||
	    out->fine_tune_gain_db_x2 > SOLISONA_MAX_FINE_TUNE_X2 ||
	    out->fine_tune_brightness_db_x2 < SOLISONA_MIN_FINE_TUNE_X2 ||
	    out->fine_tune_brightness_db_x2 > SOLISONA_MAX_FINE_TUNE_X2) {
		return SOLISONA_ERR_OUT_OF_RANGE;
	}
	return SOLISONA_OK;
}

/* ============================================================ device state */

/* Default mild-sloping-hf fitting, identical to make_default_fitting() in
 * firmware/teensy-bench/src/solisona_types.h and sim/dsp/output/fitting.json. */
static const int16_t k_def_g50[SOLISONA_BAND_COUNT] = {375, 482, 1611, 1841, 2145, 2530, 2717, 2901};
static const int16_t k_def_g65[SOLISONA_BAND_COUNT] = {0, 20, 1075, 1185, 1395, 1705, 1860, 2015};
static const int16_t k_def_g80[SOLISONA_BAND_COUNT] = {0, 0, 539, 529, 645, 880, 1003, 1129};
static const uint16_t k_def_cr[SOLISONA_BAND_COUNT] = {133, 144, 156, 178, 200, 222, 233, 244};

void solisona_device_default_fitting(struct solisona_fitting *f, uint8_t ear, uint16_t table_id)
{
	memset(f, 0, sizeof(*f));
	f->operation = SOLISONA_FIT_READ;
	f->ear = ear;
	f->table_id = table_id;
	f->expansion_threshold_dspl = 400u;
	for (size_t i = 0; i < SOLISONA_BAND_COUNT; ++i) {
		f->bands[i].gain_50_cdb = k_def_g50[i];
		f->bands[i].gain_65_cdb = k_def_g65[i];
		f->bands[i].gain_80_cdb = k_def_g80[i];
		f->bands[i].kneepoint_dspl = 500u;
		f->bands[i].ratio_cpct = k_def_cr[i];
		f->bands[i].attack_dms = 50u;
		f->bands[i].release_ms = 80u;
		f->bands[i].band_mpo_dspl = SOLISONA_DEFAULT_MPO_DSPL;
	}
}

void solisona_device_init(struct solisona_device *d, uint8_t ear_side)
{
	memset(d, 0, sizeof(*d));
	d->ear_side = ear_side;
	d->output_state = SOLISONA_OUT_BOOT_MUTED; /* boot muted, always */
	d->was_armed = false;
	d->feedback_on = true;
	d->sled_type = 0u; /* unknown until the SLED_ID resistor map is chosen */
	d->battery_pct = 255u;
	d->runtime_min = 0xFFFFu;
	d->mpo_requested_dspl = SOLISONA_DEFAULT_MPO_DSPL;
	d->confirm_token = 0x5A17u;

	solisona_device_default_fitting(&d->fitting, ear_side, 1u);
	d->fitting_loaded = true;

	d->raw.codec = 0u;
	d->raw.sample_rate_hz = 16000u;
	d->raw.channels = 1u;
	d->raw.source = 0u;
	d->raw.psm = 0x0080u;

	d->blend.mode = 1u;
	d->blend.blend_pct = 50u;
	d->blend.auto_duck = true;
	d->blend.duck_db = 6u;
	d->blend.release_ms = 200u;
	d->blend.attack_ms = 50u;
	d->blend.rule_calls = 0u;
	d->blend.rule_media = 0u;
	d->blend.rule_notifications = 4u;
	d->blend.short_sound_ms = 1500u;
	d->blend_prev_ambient_mode = 1u;

	d->comfort.masker_level = 20u;
	d->comfort.tap_double = 1u;
	d->comfort.tap_triple = 1u;

	d->sync.origin = 3u;
	d->sync.linked_volume = true;
}

uint16_t solisona_device_mpo_applied(const struct solisona_device *d)
{
	uint16_t applied = d->mpo_requested_dspl;

	if (d->fitting_loaded) {
		for (size_t i = 0; i < SOLISONA_BAND_COUNT; ++i) {
			if (d->fitting.bands[i].band_mpo_dspl < applied) {
				applied = d->fitting.bands[i].band_mpo_dspl;
			}
		}
	}
	return solisona_mpo_lock(applied);
}

bool solisona_device_output_allowed(const struct solisona_device *d)
{
	return d->output_state == SOLISONA_OUT_ARMED && d->fitting_loaded &&
	       d->calibration_valid && !d->fault_active &&
	       solisona_device_mpo_applied(d) <= SOLISONA_MAX_MPO_DSPL;
}

void solisona_device_build_status(const struct solisona_device *d, struct solisona_status *s)
{
	memset(s, 0, sizeof(*s));
	s->protocol_version = SOLISONA_PROTOCOL_VERSION;
	s->ear_side = d->ear_side;
	s->output_state = d->output_state;
	s->active_preset = d->active_preset;
	s->flags = (uint8_t)(((d->raw.state == 1u) ? SOLISONA_FLAG_RAW_RECORDING : 0u) |
			     (d->beam_cardioid ? SOLISONA_FLAG_BEAM_CARDIOID : 0u) |
			     (d->feedback_on ? SOLISONA_FLAG_FEEDBACK_ON : 0u) |
			     (d->calibration_valid ? SOLISONA_FLAG_CAL_VALID : 0u) |
			     (d->peer_in_sync ? SOLISONA_FLAG_PEER_IN_SYNC : 0u) |
			     (d->le_audio_stream_active ? SOLISONA_FLAG_LE_AUDIO_STREAM : 0u) |
			     (d->fitting_loaded ? SOLISONA_FLAG_FITTING_LOADED : 0u));
	s->sled_type = d->sled_type;
	s->batt_mv = d->batt_mv;
	s->battery_pct = d->battery_pct;
	s->runtime_min = d->runtime_min;
	s->dsp_fault_flags = d->dsp_fault_flags;
	s->mpo_applied_dspl = solisona_device_mpo_applied(d);
	s->volume_trim_db = d->volume_trim_db;
	s->sync_seq = d->sync_seq;
}

void solisona_device_build_mpo_read(const struct solisona_device *d, struct solisona_mpo_read *r)
{
	r->ceiling_requested_dspl = d->mpo_requested_dspl;
	r->ceiling_applied_dspl = solisona_device_mpo_applied(d);
	r->coupler_offset_ddb = d->coupler_offset_ddb;
	r->calibration_valid = d->calibration_valid;
	r->last_write_rejected = d->mpo_last_rejected;
	r->confirm_token = d->confirm_token;
}

void solisona_device_build_dsp_state(const struct solisona_device *d, struct solisona_dsp_state *s)
{
	memset(s, 0, sizeof(*s));
	s->protocol_version = SOLISONA_PROTOCOL_VERSION;
	s->active_preset = d->active_preset;
	s->reg_map_version = d->dsp_reg_map_version;
	s->bank_crc32 = d->dsp_bank_crc32;
	s->mpo_applied_dspl = solisona_device_mpo_applied(d);
	s->flags = (uint8_t)((d->calibration_valid ? SOLISONA_DSP_FLAG_CAL_VALID : 0u) |
			     (solisona_device_output_allowed(d) ? SOLISONA_DSP_FLAG_OUTPUT_ALLOWED : 0u) |
			     (d->dsp_synced ? SOLISONA_DSP_FLAG_SYNCED : 0u) |
			     (d->dsp_mpo_clamped ? SOLISONA_DSP_FLAG_MPO_CLAMPED : 0u));
	s->fine_tune_gain_db_x2 = d->fine_tune_gain_db_x2;
	s->fine_tune_brightness_db_x2 = d->fine_tune_brightness_db_x2;
}

static void bump_sync(struct solisona_device *d, uint8_t origin)
{
	d->sync_seq = (uint16_t)(d->sync_seq + 1u);
	d->sync.sync_seq = d->sync_seq;
	d->sync.origin = origin;
	d->sync.preset = d->active_preset;
	if (d->ear_side == SOLISONA_EAR_RIGHT) {
		d->sync.volume_trim_r = d->volume_trim_db;
	} else {
		d->sync.volume_trim_l = d->volume_trim_db;
	}
	d->sync.mute_state = d->output_state;
	d->sync.age_ms = 0u;
}

void solisona_device_safemute(struct solisona_device *d, uint8_t state)
{
	if (state == SOLISONA_OUT_SAFEMUTE_FAULT) {
		d->fault_active = true;
	}
	/* A fault or low-battery mute outranks a user mute. */
	if ((d->output_state == SOLISONA_OUT_SAFEMUTE_FAULT ||
	     d->output_state == SOLISONA_OUT_SAFEMUTE_LOW_BATT) &&
	    state == SOLISONA_OUT_SAFEMUTE_USER) {
		return;
	}
	d->output_state = state;
	bump_sync(d, (d->ear_side == SOLISONA_EAR_RIGHT) ? 2u : 1u);
}

void solisona_device_toggle_user_mute(struct solisona_device *d)
{
	if (d->output_state == SOLISONA_OUT_ARMED) {
		solisona_device_safemute(d, SOLISONA_OUT_SAFEMUTE_USER);
	} else if (d->output_state == SOLISONA_OUT_SAFEMUTE_USER && d->was_armed &&
		   !d->fault_active) {
		d->output_state = SOLISONA_OUT_ARMED;
		bump_sync(d, (d->ear_side == SOLISONA_EAR_RIGHT) ? 2u : 1u);
	}
	/* Boot-muted, fault, low-battery and OTA states are never released here. */
}

void solisona_device_cycle_blend_mode(struct solisona_device *d)
{
	d->blend.mode = (uint8_t)((d->blend.mode + 1u) % 3u);
	if (d->blend.mode != 2u) {
		d->blend_prev_ambient_mode = d->blend.mode;
	}
	d->persist_settings = true;
	bump_sync(d, (d->ear_side == SOLISONA_EAR_RIGHT) ? 2u : 1u);
}

uint8_t solisona_apply_control(struct solisona_device *d, const uint8_t *in, size_t len)
{
	struct solisona_control c;
	int rc = solisona_decode_control(in, len, &c);

	if (rc != SOLISONA_OK) {
		return (uint8_t)rc;
	}
	if (d->ota_in_progress && c.opcode != SOLISONA_OP_SAFEMUTE) {
		return SOLISONA_ERR_BUSY;
	}

	switch (c.opcode) {
	case SOLISONA_OP_SAFEMUTE:
		if (c.arg0 > 1u) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		if (c.arg0 == 1u) {
			if (d->output_state != SOLISONA_OUT_SAFEMUTE_FAULT &&
			    d->output_state != SOLISONA_OUT_SAFEMUTE_LOW_BATT) {
				d->output_state = SOLISONA_OUT_SAFEMUTE_USER;
			}
		} else if (d->output_state == SOLISONA_OUT_SAFEMUTE_USER && d->was_armed &&
			   !d->fault_active) {
			/* Release returns to armed only if the ear was armed. Never arms boot mute. */
			d->output_state = SOLISONA_OUT_ARMED;
		}
		break;
	case SOLISONA_OP_ARM:
		if (!d->calibration_valid || d->fault_active || !d->fitting_loaded ||
		    solisona_device_mpo_applied(d) > SOLISONA_MAX_MPO_DSPL) {
			return SOLISONA_ERR_ARM_REFUSED;
		}
		d->output_state = SOLISONA_OUT_ARMED;
		d->was_armed = true;
		break;
	case SOLISONA_OP_DISARM:
		d->output_state = SOLISONA_OUT_BOOT_MUTED;
		d->was_armed = false;
		break;
	case SOLISONA_OP_SET_PRESET:
		if (c.arg0 > 3u) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		d->active_preset = c.arg0;
		d->dsp_reload_fitting = true;
		break;
	case SOLISONA_OP_BEAMFORMER:
		if (c.arg0 > 1u) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		d->beam_cardioid = c.arg0 == 1u;
		d->dsp_reload_fitting = true;
		break;
	case SOLISONA_OP_FEEDBACK:
		if (c.arg0 > 1u) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		d->feedback_on = c.arg0 == 1u;
		d->dsp_reload_fitting = true;
		break;
	case SOLISONA_OP_BT_BLEND:
		if (c.arg0 > 100u) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		d->blend.blend_pct = c.arg0;
		if (d->blend.mode != 1u) {
			/* Older apps: writing 0x07 also selects Blend. */
			d->blend.mode = 1u;
		}
		break;
	case SOLISONA_OP_VOLUME_TRIM: {
		int8_t v = (int8_t)c.arg0;

		if (v < SOLISONA_MIN_VOLUME_DB || v > SOLISONA_MAX_VOLUME_DB) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		d->volume_trim_db = v;
		d->dsp_reload_fitting = true;
		break;
	}
	case SOLISONA_OP_TONE_TILT: {
		int8_t bass = (int8_t)c.arg0;
		int8_t speech = c.arg1;
		int8_t treble = c.arg2;

		if (bass < SOLISONA_MIN_TONE_DB || bass > SOLISONA_MAX_TONE_DB ||
		    speech < SOLISONA_MIN_TONE_DB || speech > SOLISONA_MAX_TONE_DB ||
		    treble < SOLISONA_MIN_TONE_DB || treble > SOLISONA_MAX_TONE_DB) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		d->tone_db[0] = bass;
		d->tone_db[1] = speech;
		d->tone_db[2] = treble;
		d->dsp_reload_fitting = true;
		break;
	}
	case SOLISONA_OP_FINE_TUNE_2D: {
		int8_t gain_x2 = (int8_t)c.arg0;
		int8_t bright_x2 = c.arg1;

		if (gain_x2 < SOLISONA_MIN_FINE_TUNE_X2 || gain_x2 > SOLISONA_MAX_FINE_TUNE_X2 ||
		    bright_x2 < SOLISONA_MIN_FINE_TUNE_X2 || bright_x2 > SOLISONA_MAX_FINE_TUNE_X2) {
			return SOLISONA_ERR_OUT_OF_RANGE;
		}
		d->fine_tune_gain_db_x2 = gain_x2;
		d->fine_tune_brightness_db_x2 = bright_x2;
		d->dsp_reload_fitting = true;
		break;
	}
	default:
		return SOLISONA_ERR_BAD_PACKET;
	}
	d->persist_settings = true;
	bump_sync(d, 3u);
	return SOLISONA_OK;
}

static uint16_t next_token(uint16_t t)
{
	/* xorshift16: changes after every accepted write so old writes cannot replay. */
	t ^= (uint16_t)(t << 7);
	t ^= (uint16_t)(t >> 9);
	t ^= (uint16_t)(t << 8);
	return t == 0u ? 0x5A17u : t;
}

uint8_t solisona_apply_mpo_write(struct solisona_device *d, const uint8_t *in, size_t len)
{
	struct solisona_mpo_write w;
	int rc = solisona_decode_mpo_write(in, len, &w);
	uint8_t err = SOLISONA_OK;

	if (rc != SOLISONA_OK) {
		err = (uint8_t)rc;
	} else if (w.ceiling_dspl > SOLISONA_MAX_MPO_DSPL) {
		err = SOLISONA_ERR_MPO_ABOVE_MAX;
	} else if (w.ceiling_dspl < SOLISONA_MIN_MPO_DSPL) {
		err = SOLISONA_ERR_OUT_OF_RANGE;
	} else if (w.store_coupler_offset &&
		   (w.coupler_offset_ddb < SOLISONA_MIN_CAL_OFFSET_DDB ||
		    w.coupler_offset_ddb > SOLISONA_MAX_CAL_OFFSET_DDB)) {
		err = SOLISONA_ERR_OUT_OF_RANGE;
	} else if (w.ceiling_dspl > d->mpo_requested_dspl &&
		   (!w.user_confirmed_increase || w.confirm_token != d->confirm_token)) {
		err = SOLISONA_ERR_BAD_TOKEN;
	} else if (d->ota_in_progress) {
		err = SOLISONA_ERR_BUSY;
	}

	if (err != SOLISONA_OK) {
		d->mpo_last_rejected = true;
		return err; /* previous ceiling unchanged */
	}

	d->mpo_requested_dspl = w.ceiling_dspl;
	if (w.store_coupler_offset) {
		d->coupler_offset_ddb = w.coupler_offset_ddb;
		d->calibration_valid = true;
	}
	d->confirm_token = next_token(d->confirm_token);
	d->mpo_last_rejected = false;
	d->dsp_update_mpo = true;
	d->persist_settings = true;
	return SOLISONA_OK;
}

uint8_t solisona_apply_fitting_write(struct solisona_device *d, const uint8_t *in, size_t len)
{
	struct solisona_fitting f;
	int rc = solisona_decode_fitting(in, len, &f);

	if (rc != SOLISONA_OK) {
		if (rc != SOLISONA_ERR_CRC && in != NULL && len == SOLISONA_FITTING_LEN) {
			d->staged_valid = false;
		}
		return (uint8_t)rc;
	}
	if (d->ear_side != SOLISONA_EAR_UNASSIGNED && f.ear != d->ear_side) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	if (d->ota_in_progress) {
		return SOLISONA_ERR_BUSY;
	}

	switch (f.operation) {
	case SOLISONA_FIT_STAGE:
		d->staged = f;
		d->staged_valid = true;
		return SOLISONA_OK;
	case SOLISONA_FIT_COMMIT:
	case SOLISONA_FIT_COMMIT_PERSIST:
		if (!d->staged_valid || d->staged.table_id != f.table_id) {
			return SOLISONA_ERR_NOTHING_STAGED;
		}
		d->fitting = d->staged;
		d->fitting.operation = SOLISONA_FIT_READ;
		d->fitting_loaded = true;
		d->staged_valid = false;
		d->dsp_reload_fitting = true;
		d->dsp_update_mpo = true;
		d->persist_fitting = (f.operation == SOLISONA_FIT_COMMIT_PERSIST);
		return SOLISONA_OK;
	case SOLISONA_FIT_DISCARD:
		d->staged_valid = false;
		return SOLISONA_OK;
	default:
		return SOLISONA_ERR_BAD_PACKET;
	}
}

static bool raw_format_supported(const struct solisona_raw *r)
{
	bool rate_ok;

	if (r->codec == 0u) { /* 16-bit PCM */
		rate_ok = r->sample_rate_hz == 16000u || r->sample_rate_hz == 24000u;
	} else if (r->codec == 1u) { /* LC3 */
		rate_ok = r->sample_rate_hz == 16000u || r->sample_rate_hz == 24000u ||
			  r->sample_rate_hz == 48000u;
	} else if (r->codec == 2u) { /* IMA-ADPCM (proposed) */
		rate_ok = r->sample_rate_hz == 16000u || r->sample_rate_hz == 24000u;
	} else {
		return false;
	}
	if (!rate_ok) {
		return false;
	}
	switch (r->source) {
	case 0u: /* raw front (1) or front + rear raw taps (2) */
		return r->channels == 1u || r->channels == 2u;
	case 1u: /* post-MPO DAC input */
		return r->channels == 1u;
	case 2u: /* raw front + post-MPO */
		return r->channels == 2u;
	case 3u: /* golden diagnostic: raw front, raw rear, post-MPO */
		return r->channels == 3u;
	default:
		return false;
	}
}

uint8_t solisona_apply_raw_write(struct solisona_device *d, const uint8_t *in, size_t len)
{
	struct solisona_raw r;
	int rc = solisona_decode_raw(in, len, &r);

	if (rc != SOLISONA_OK) {
		return (uint8_t)rc;
	}
	switch (r.command) {
	case 0u: /* stop */
		d->raw.state = 0u;
		return SOLISONA_OK;
	case 2u: /* query */
		return SOLISONA_OK;
	case 1u: /* start */
		if (!raw_format_supported(&r) || d->output_state == SOLISONA_OUT_SAFEMUTE_LOW_BATT ||
		    d->ota_in_progress) {
			d->raw.state = 3u; /* refused */
			return SOLISONA_OK;
		}
		d->raw.codec = r.codec;
		d->raw.sample_rate_hz = r.sample_rate_hz;
		d->raw.channels = r.channels;
		d->raw.source = r.source;
		d->raw.lc3_bitrate_kbps = r.lc3_bitrate_kbps;
		d->raw.dropped_frames = 0u;
		d->raw.state = 1u;
		return SOLISONA_OK;
	default:
		return SOLISONA_ERR_OUT_OF_RANGE;
	}
}

uint8_t solisona_apply_blend_write(struct solisona_device *d, const uint8_t *in, size_t len)
{
	struct solisona_blend b;
	int rc = solisona_decode_blend_write(in, len, &b);

	if (rc != SOLISONA_OK) {
		return (uint8_t)rc;
	}
	/* Keep live telemetry; only settings come from the write. */
	b.stream_detected = d->blend.stream_detected;
	b.mics_ducked = d->blend.mics_ducked;
	b.active_type = d->blend.active_type;
	b.applied_stream_pct = d->blend.applied_stream_pct;
	d->blend = b;
	if (b.mode != 2u) {
		d->blend_prev_ambient_mode = b.mode;
	}
	d->persist_settings = true;
	bump_sync(d, 3u);
	return SOLISONA_OK;
}

uint8_t solisona_apply_comfort_write(struct solisona_device *d, const uint8_t *in, size_t len)
{
	struct solisona_comfort c;
	int rc = solisona_decode_comfort_write(in, len, &c);

	if (rc != SOLISONA_OK) {
		return (uint8_t)rc;
	}
	c.status = d->comfort.status; /* telemetry stays owned by firmware */
	d->comfort = c;
	d->persist_settings = true;
	return SOLISONA_OK;
}

bool solisona_apply_peer_sync(struct solisona_device *d, const struct solisona_sync *peer)
{
	int16_t delta = (int16_t)(peer->sync_seq - d->sync_seq);

	if (delta <= 0) {
		return false; /* older or equal: ignore */
	}
	d->sync_seq = peer->sync_seq;
	d->sync = *peer;
	if (peer->preset <= 3u) {
		d->active_preset = peer->preset;
	}
	d->volume_trim_db = (d->ear_side == SOLISONA_EAR_RIGHT) ? peer->volume_trim_r
							       : peer->volume_trim_l;
	if (d->volume_trim_db < SOLISONA_MIN_VOLUME_DB) {
		d->volume_trim_db = SOLISONA_MIN_VOLUME_DB;
	}
	if (d->volume_trim_db > SOLISONA_MAX_VOLUME_DB) {
		d->volume_trim_db = SOLISONA_MAX_VOLUME_DB;
	}
	/* Peer mute can mute this ear, but a peer can never arm a boot-muted ear. */
	if (peer->mute_state >= SOLISONA_OUT_SAFEMUTE_USER &&
	    peer->mute_state <= SOLISONA_OUT_SAFEMUTE_LOW_BATT) {
		d->output_state = peer->mute_state;
	} else if (peer->mute_state == SOLISONA_OUT_ARMED &&
		   d->output_state == SOLISONA_OUT_SAFEMUTE_USER && d->was_armed) {
		d->output_state = SOLISONA_OUT_ARMED;
	}
	d->peer_in_sync = true;
	return true;
}

/* ---------------------------------------- Long Write reassembly (0x0004) */

void solisona_lw_reset(struct solisona_lw_buf *lw)
{
	if (lw == NULL) {
		return;
	}
	memset(lw->data, 0, sizeof(lw->data));
	lw->written = 0u;
	lw->active = false;
}

uint8_t solisona_lw_prepare(struct solisona_lw_buf *lw, uint16_t offset, const uint8_t *chunk,
			    size_t len, size_t expect)
{
	if (lw == NULL || chunk == NULL || expect > sizeof(lw->data) || len == 0u) {
		if (lw != NULL) {
			solisona_lw_reset(lw);
		}
		return SOLISONA_ERR_BAD_PACKET;
	}
	if (offset == 0u) {
		solisona_lw_reset(lw);
	} else if (!lw->active || (size_t)offset != lw->written) {
		/* Reject out-of-order, gapped, or overlapping prepare writes. */
		solisona_lw_reset(lw);
		return 0x07u; /* BT_ATT_ERR_INVALID_OFFSET */
	}
	if ((size_t)offset + len > expect) {
		solisona_lw_reset(lw);
		return 0x07u; /* BT_ATT_ERR_INVALID_OFFSET */
	}
	memcpy(&lw->data[offset], chunk, len);
	lw->written = (size_t)offset + len;
	lw->active = true;
	return SOLISONA_OK;
}

uint8_t solisona_lw_execute(struct solisona_lw_buf *lw, size_t expect)
{
	if (lw == NULL || !lw->active) {
		return SOLISONA_ERR_BAD_PACKET;
	}
	lw->active = false;
	if (lw->written != expect) {
		solisona_lw_reset(lw);
		return SOLISONA_ERR_BAD_PACKET;
	}
	return SOLISONA_OK;
}
