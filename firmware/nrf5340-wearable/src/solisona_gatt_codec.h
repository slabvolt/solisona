/*
 * Solisona Stage 2 nRF5340 wearable firmware: portable Solisona Control Service codec.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Pure C11 with no Zephyr dependency, so the same source builds on the host test
 * runner and on the nRF5340. Layouts follow docs/ble-gatt-spec.md section 3 and
 * app/src/protocol/gatt.ts byte-for-byte:
 *   - all multi-byte integers little-endian
 *   - CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, no reflection, no final XOR),
 *     stored little-endian over all preceding bytes
 *   - "Write: 0" telemetry fields are masked (ignored) on writes
 */
#ifndef SOLISONA_GATT_CODEC_H
#define SOLISONA_GATT_CODEC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* UUID base 557397ea-XXXX-463c-8dcf-d3ef99a1577e (spec section 3). */
#define SOLISONA_UUID_BASE_STR "557397ea-XXXX-463c-8dcf-d3ef99a1577e"

#define SOLISONA_PROTOCOL_VERSION 1u
#define SOLISONA_BAND_COUNT 8u

#define SOLISONA_STATUS_LEN 20u   /* 0x0001 */
#define SOLISONA_CONTROL_LEN 6u   /* 0x0002 */
#define SOLISONA_MPO_WRITE_LEN 10u /* 0x0003 write */
#define SOLISONA_MPO_READ_LEN 12u  /* 0x0003 read */
#define SOLISONA_FITTING_LEN 138u  /* 0x0004 */
#define SOLISONA_SYNC_LEN 12u      /* 0x0005 */
#define SOLISONA_RAW_LEN 16u       /* 0x0006 */
#define SOLISONA_BLEND_LEN 20u     /* 0x0007 */
#define SOLISONA_COMFORT_LEN 12u   /* 0x0008 */
#define SOLISONA_DSP_STATE_LEN 16u /* 0x0009 DSP Q1.23 bank version + CRC32 + IEC 711 lock */

/* Safety constants (SAFETY.md, sim/dsp/solisona_dsp/mpo.py), 0.1 dB SPL units. */
#define SOLISONA_MIN_MPO_DSPL 600u
#define SOLISONA_DEFAULT_MPO_DSPL 1000u
#define SOLISONA_MAX_MPO_DSPL 1100u /* Hard firmware maximum, never exceeded. */

#define SOLISONA_MIN_VOLUME_DB (-20)
#define SOLISONA_MAX_VOLUME_DB 10
#define SOLISONA_MIN_TONE_DB (-6)
#define SOLISONA_MAX_TONE_DB 6
/* 2D Gain x Brightness pad (-6.0..+6.0 dB in 0.5 dB steps -> -12..+12). */
#define SOLISONA_MIN_FINE_TUNE_X2 (-12)
#define SOLISONA_MAX_FINE_TUNE_X2 12
#define SOLISONA_MIN_CAL_OFFSET_DDB (-300)
#define SOLISONA_MAX_CAL_OFFSET_DDB 300

/* ATT application error codes (spec section 3.8). */
#define SOLISONA_OK 0x00u
#define SOLISONA_ERR_MPO_ABOVE_MAX 0x80u
#define SOLISONA_ERR_CRC 0x81u
#define SOLISONA_ERR_BAD_TOKEN 0x82u
#define SOLISONA_ERR_ARM_REFUSED 0x83u
#define SOLISONA_ERR_OUT_OF_RANGE 0x84u
#define SOLISONA_ERR_BAD_PACKET 0x85u
#define SOLISONA_ERR_NOTHING_STAGED 0x86u
#define SOLISONA_ERR_BUSY 0x87u

enum solisona_ear {
	SOLISONA_EAR_UNASSIGNED = 0,
	SOLISONA_EAR_LEFT = 1,
	SOLISONA_EAR_RIGHT = 2,
};

enum solisona_output_state {
	SOLISONA_OUT_BOOT_MUTED = 0,
	SOLISONA_OUT_ARMED = 1,
	SOLISONA_OUT_SAFEMUTE_USER = 2,
	SOLISONA_OUT_SAFEMUTE_FAULT = 3,
	SOLISONA_OUT_SAFEMUTE_LOW_BATT = 4,
	SOLISONA_OUT_MUTED_OTA = 5,
};

enum solisona_opcode {
	SOLISONA_OP_SAFEMUTE = 0x01,
	SOLISONA_OP_ARM = 0x02,
	SOLISONA_OP_DISARM = 0x03,
	SOLISONA_OP_SET_PRESET = 0x04,
	SOLISONA_OP_BEAMFORMER = 0x05,
	SOLISONA_OP_FEEDBACK = 0x06,
	SOLISONA_OP_BT_BLEND = 0x07,
	SOLISONA_OP_VOLUME_TRIM = 0x08,
	SOLISONA_OP_TONE_TILT = 0x09,
	SOLISONA_OP_FINE_TUNE_2D = 0x0A, /* arg0: gain_db_x2 (-12..12), arg1: brightness_db_x2 (-12..12) */
};

enum solisona_fitting_op {
	SOLISONA_FIT_READ = 0,
	SOLISONA_FIT_STAGE = 1,
	SOLISONA_FIT_COMMIT = 2,
	SOLISONA_FIT_COMMIT_PERSIST = 3,
	SOLISONA_FIT_DISCARD = 4,
};

/* ---------------------------------------------------------------- CRC-16 */

uint16_t solisona_crc16_ccitt_false(const uint8_t *data, size_t len);
void solisona_append_crc16_le(uint8_t *buf, size_t body_len);
bool solisona_verify_crc16_le(const uint8_t *buf, size_t total_len);

/* ------------------------------------------------ 0x0001 Device Status */

struct solisona_status {
	uint8_t protocol_version;
	uint8_t ear_side;
	uint8_t output_state;
	uint8_t active_preset;
	uint8_t flags;
	uint8_t sled_type;
	uint16_t batt_mv;
	uint8_t battery_pct;   /* 255 = unknown */
	uint16_t runtime_min;  /* 0xFFFF = unknown */
	uint16_t dsp_fault_flags;
	uint16_t mpo_applied_dspl;
	int8_t volume_trim_db;
	uint16_t sync_seq;
};

#define SOLISONA_FLAG_RAW_RECORDING (1u << 0)
#define SOLISONA_FLAG_BEAM_CARDIOID (1u << 1)
#define SOLISONA_FLAG_FEEDBACK_ON (1u << 2)
#define SOLISONA_FLAG_CAL_VALID (1u << 3)
#define SOLISONA_FLAG_PEER_IN_SYNC (1u << 4)
#define SOLISONA_FLAG_LE_AUDIO_STREAM (1u << 5)
#define SOLISONA_FLAG_FITTING_LOADED (1u << 6)

/* ------------------------------------------------ 0x0002 Control Command */

struct solisona_control {
	uint8_t opcode;
	uint8_t arg0;
	int8_t arg1;
	int8_t arg2;
	uint8_t txn;
};

/* ------------------------------------------------ 0x0003 MPO Ceiling */

struct solisona_mpo_write {
	uint16_t ceiling_dspl;
	int16_t coupler_offset_ddb;
	uint16_t confirm_token;
	bool user_confirmed_increase;
	bool store_coupler_offset;
};

struct solisona_mpo_read {
	uint16_t ceiling_requested_dspl;
	uint16_t ceiling_applied_dspl;
	int16_t coupler_offset_ddb;
	bool calibration_valid;
	bool last_write_rejected;
	uint16_t confirm_token;
};

/* ------------------------------------------------ 0x0004 Fitting Table */

struct solisona_band {
	int16_t gain_50_cdb;     /* 0.01 dB */
	int16_t gain_65_cdb;
	int16_t gain_80_cdb;
	uint16_t kneepoint_dspl; /* 0.1 dB SPL */
	uint16_t ratio_cpct;     /* 0.01 */
	uint16_t attack_dms;     /* 0.1 ms */
	uint16_t release_ms;     /* ms */
	uint16_t band_mpo_dspl;  /* 0.1 dB SPL */
};

struct solisona_fitting {
	uint8_t operation;
	uint8_t ear;
	uint16_t table_id;
	struct solisona_band bands[SOLISONA_BAND_COUNT];
	uint16_t expansion_threshold_dspl;
};

/* ------------------------------------------------ 0x0005 Sync */

struct solisona_sync {
	uint16_t sync_seq;
	uint8_t origin;
	uint8_t preset;
	int8_t volume_trim_l;
	int8_t volume_trim_r;
	uint8_t mute_state;
	bool linked_volume;
	uint16_t age_ms;
};

/* ------------------------------------------------ 0x0006 Raw Stream */

struct solisona_raw {
	uint8_t command; /* write: 0 stop, 1 start, 2 query; read/notify: 0 */
	uint8_t state;
	uint8_t codec;
	uint16_t sample_rate_hz;
	uint8_t channels;
	uint8_t source;
	uint16_t lc3_bitrate_kbps;
	uint16_t psm;
	uint16_t dropped_frames;
};

/* ------------------------------------------------ 0x0007 Blend */

struct solisona_blend {
	uint8_t mode;
	uint8_t blend_pct;
	bool auto_duck;
	bool stream_detected;  /* telemetry, Write: 0 */
	bool mics_ducked;      /* telemetry, Write: 0 */
	uint16_t release_ms;
	uint16_t attack_ms;
	uint8_t duck_db;
	uint8_t rule_calls;
	uint8_t rule_media;
	uint8_t rule_notifications;
	uint16_t short_sound_ms;
	uint8_t active_type;        /* telemetry, Write: 0 */
	uint8_t applied_stream_pct; /* telemetry, Write: 0 */
};

/* ------------------------------------------------ 0x0008 Comfort */

struct solisona_comfort {
	uint8_t wind_mode;
	uint8_t own_voice;
	uint8_t masker_mode;
	uint8_t masker_level;
	uint8_t tap_double;
	uint8_t tap_triple;
	uint8_t status; /* telemetry bits, Write: 0 */
};

/* ------------------------------------------------ 0x0009 DSP Bank State */

#define SOLISONA_DSP_FLAG_CAL_VALID (1u << 0)
#define SOLISONA_DSP_FLAG_OUTPUT_ALLOWED (1u << 1)
#define SOLISONA_DSP_FLAG_SYNCED (1u << 2)
#define SOLISONA_DSP_FLAG_MPO_CLAMPED (1u << 3)

struct solisona_dsp_state {
	uint8_t protocol_version;
	uint8_t active_preset;
	uint16_t reg_map_version;
	uint32_t bank_crc32;
	uint16_t mpo_applied_dspl;
	uint8_t flags;
	int8_t fine_tune_gain_db_x2;
	int8_t fine_tune_brightness_db_x2;
};

/* ------------------------------------------------ encode / decode */

int solisona_encode_status(const struct solisona_status *s, uint8_t *out, size_t cap);
int solisona_decode_status(const uint8_t *in, size_t len, struct solisona_status *out);

int solisona_encode_control(const struct solisona_control *c, uint8_t *out, size_t cap);
int solisona_decode_control(const uint8_t *in, size_t len, struct solisona_control *out);

int solisona_encode_mpo_write(const struct solisona_mpo_write *w, uint8_t *out, size_t cap);
int solisona_decode_mpo_write(const uint8_t *in, size_t len, struct solisona_mpo_write *out);
int solisona_encode_mpo_read(const struct solisona_mpo_read *r, uint8_t *out, size_t cap);
int solisona_decode_mpo_read(const uint8_t *in, size_t len, struct solisona_mpo_read *out);

int solisona_encode_fitting(const struct solisona_fitting *f, uint8_t *out, size_t cap);
/* CRC, version, band_count, ear code, and every range check from spec 3.5. */
int solisona_decode_fitting(const uint8_t *in, size_t len, struct solisona_fitting *out);

int solisona_encode_sync(const struct solisona_sync *s, uint8_t *out, size_t cap);
int solisona_decode_sync(const uint8_t *in, size_t len, struct solisona_sync *out);

int solisona_encode_raw(const struct solisona_raw *r, uint8_t *out, size_t cap);
int solisona_decode_raw(const uint8_t *in, size_t len, struct solisona_raw *out);

/* encode_blend writes telemetry as held; encode_blend_write masks Write: 0 fields. */
int solisona_encode_blend(const struct solisona_blend *b, uint8_t *out, size_t cap);
int solisona_encode_blend_write(const struct solisona_blend *b, uint8_t *out, size_t cap);
/* Decode for reads/notifications (keeps telemetry). */
int solisona_decode_blend(const uint8_t *in, size_t len, struct solisona_blend *out);
/* Decode for writes: masks flags bits 1-2, active_type, applied_stream_pct to 0. */
int solisona_decode_blend_write(const uint8_t *in, size_t len, struct solisona_blend *out);

int solisona_encode_comfort(const struct solisona_comfort *c, uint8_t *out, size_t cap);
int solisona_encode_comfort_write(const struct solisona_comfort *c, uint8_t *out, size_t cap);
int solisona_decode_comfort(const uint8_t *in, size_t len, struct solisona_comfort *out);
/* Decode for writes: masks status byte 7 to 0. */
int solisona_decode_comfort_write(const uint8_t *in, size_t len, struct solisona_comfort *out);

int solisona_encode_dsp_state(const struct solisona_dsp_state *s, uint8_t *out, size_t cap);
int solisona_decode_dsp_state(const uint8_t *in, size_t len, struct solisona_dsp_state *out);

/* Hard MPO ceiling lock: returns v clamped to <= 1100 (and >= 600). */
uint16_t solisona_mpo_lock(uint16_t v_dspl);

/* ------------------------------------------------ device state + apply */

struct solisona_device {
	uint8_t ear_side;
	uint8_t output_state;
	bool was_armed; /* ear has been armed since boot; user-mute release needs it */
	uint8_t active_preset;
	bool beam_cardioid;
	bool feedback_on;
	bool calibration_valid;
	bool fault_active;
	uint8_t sled_type;
	uint16_t batt_mv;
	uint8_t battery_pct;
	uint16_t runtime_min;
	uint16_t dsp_fault_flags;
	int8_t volume_trim_db;
	int8_t tone_db[3];
	int8_t fine_tune_gain_db_x2;
	int8_t fine_tune_brightness_db_x2;
	uint16_t dsp_reg_map_version;
	uint32_t dsp_bank_crc32;
	bool dsp_synced;
	bool dsp_mpo_clamped;
	uint16_t sync_seq;

	uint16_t mpo_requested_dspl;
	int16_t coupler_offset_ddb;
	uint16_t confirm_token;
	bool mpo_last_rejected;

	bool fitting_loaded;
	struct solisona_fitting fitting;
	bool staged_valid;
	struct solisona_fitting staged;

	struct solisona_sync sync;
	bool peer_in_sync;

	struct solisona_raw raw;
	bool le_audio_stream_active;
	bool ota_in_progress;

	struct solisona_blend blend;
	uint8_t blend_prev_ambient_mode; /* for Stream Focus "return to the room" */

	struct solisona_comfort comfort;

	/* Side effects requested by the last accepted write, consumed by the caller. */
	bool persist_fitting;
	bool persist_settings;
	bool dsp_reload_fitting;
	bool dsp_update_mpo;
};

void solisona_device_init(struct solisona_device *d, uint8_t ear_side);
void solisona_device_default_fitting(struct solisona_fitting *f, uint8_t ear, uint16_t table_id);

/* Applied ceiling: min(user ceiling, lowest band MPO if loaded), hard-locked <= 1100. */
uint16_t solisona_device_mpo_applied(const struct solisona_device *d);
/* True only when the output may be unmuted: armed, fitting loaded, calibration valid,
 * no fault, and applied MPO <= 110.0 dB SPL. */
bool solisona_device_output_allowed(const struct solisona_device *d);

void solisona_device_build_status(const struct solisona_device *d, struct solisona_status *s);
void solisona_device_build_mpo_read(const struct solisona_device *d, struct solisona_mpo_read *r);
void solisona_device_build_dsp_state(const struct solisona_device *d, struct solisona_dsp_state *s);

/* Apply a GATT write. Return SOLISONA_OK or an ATT application error. A rejected
 * write leaves the previous state unchanged. */
uint8_t solisona_apply_control(struct solisona_device *d, const uint8_t *in, size_t len);
uint8_t solisona_apply_mpo_write(struct solisona_device *d, const uint8_t *in, size_t len);
uint8_t solisona_apply_fitting_write(struct solisona_device *d, const uint8_t *in, size_t len);
uint8_t solisona_apply_raw_write(struct solisona_device *d, const uint8_t *in, size_t len);
uint8_t solisona_apply_blend_write(struct solisona_device *d, const uint8_t *in, size_t len);
uint8_t solisona_apply_comfort_write(struct solisona_device *d, const uint8_t *in, size_t len);

/* Peer sync: newest sync_seq wins; older or equal is ignored. Returns true if adopted. */
bool solisona_apply_peer_sync(struct solisona_device *d, const struct solisona_sync *peer);

/* Local SafeMute (SW1, tap, VCS mute, fault, low battery). state is 2, 3 or 4. */
void solisona_device_safemute(struct solisona_device *d, uint8_t state);
/* Cycle Ambient Only -> Blend -> Stream Focus -> Ambient Only (double-tap action). */
void solisona_device_cycle_blend_mode(struct solisona_device *d);
/* Toggle user SafeMute; never arms a boot-muted ear. */
void solisona_device_toggle_user_mute(struct solisona_device *d);

/* ---------------------------------------- Long Write reassembly (0x0004) */

/* Bounded, contiguous Long Write reassembly buffer for 0x0004 fitting tables.
 * Enforces offset == 0 start, rejects gaps/overlaps/overflows, and requires
 * exact expected length before execute succeeds. Always reset on disconnect. */
struct solisona_lw_buf {
	uint8_t data[SOLISONA_FITTING_LEN];
	size_t written;
	bool active;
};

void solisona_lw_reset(struct solisona_lw_buf *lw);
/* Returns SOLISONA_OK on accepted chunk, or SOLISONA_ERR_BAD_PACKET / 0x07 (invalid offset). */
uint8_t solisona_lw_prepare(struct solisona_lw_buf *lw, uint16_t offset, const uint8_t *chunk,
			    size_t len, size_t expect);
/* Returns SOLISONA_OK if active && written == expect (and resets active), else error. */
uint8_t solisona_lw_execute(struct solisona_lw_buf *lw, size_t expect);

#ifdef __cplusplus
}
#endif

#endif /* SOLISONA_GATT_CODEC_H */
