/*
 * Solisona ADAU1787 control-port framing and loader. Portable C11.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include "adau1787_loader.h"
#include <string.h>

int adau1787_i2c_frame_write(uint8_t addr7, uint16_t reg, const uint8_t *data, size_t len,
			     uint8_t *out, size_t cap)
{
	if (out == NULL || (len > 0u && data == NULL) || cap < 3u + len || addr7 > 0x7Fu) {
		return -1;
	}
	out[0] = (uint8_t)((addr7 << 1) & 0xFEu); /* R/W = 0 (write) */
	out[1] = (uint8_t)(reg >> 8);
	out[2] = (uint8_t)(reg & 0xFFu);
	for (size_t i = 0; i < len; ++i) {
		out[3u + i] = data[i];
	}
	return (int)(3u + len);
}

int adau1787_i2c_frame_read_subaddr(uint8_t addr7, uint16_t reg, uint8_t *out, size_t cap)
{
	if (out == NULL || cap < 3u || addr7 > 0x7Fu) {
		return -1;
	}
	out[0] = (uint8_t)((addr7 << 1) & 0xFEu); /* R/W = 0: subaddress is always written */
	out[1] = (uint8_t)(reg >> 8);
	out[2] = (uint8_t)(reg & 0xFFu);
	return 3;
}

int adau1787_spi_frame_write(uint16_t reg, const uint8_t *data, size_t len, uint8_t *out,
			     size_t cap)
{
	if (out == NULL || (len > 0u && data == NULL) || cap < 4u + len) {
		return -1;
	}
	out[0] = 0x00u; /* 0000000, R/W = 0 (write) */
	out[1] = (uint8_t)(reg >> 8);
	out[2] = (uint8_t)(reg & 0xFFu);
	out[3] = 0x00u; /* dummy byte: subaddress is 24 bits on SPI */
	for (size_t i = 0; i < len; ++i) {
		out[4u + i] = data[i];
	}
	return (int)(4u + len);
}

int adau1787_spi_frame_read_header(uint16_t reg, uint8_t *out, size_t cap)
{
	if (out == NULL || cap < 4u) {
		return -1;
	}
	out[0] = 0x01u; /* R/W = 1 (read) */
	out[1] = (uint8_t)(reg >> 8);
	out[2] = (uint8_t)(reg & 0xFFu);
	out[3] = 0x00u;
	return 4;
}

static int walk_image(const struct adau1787_bus *bus, const uint8_t *image, size_t len,
		      struct adau1787_image_stats *stats)
{
	size_t pos = 0u;
	struct adau1787_image_stats st = {0u, 0u, 0u};

	if (image == NULL) {
		return -1;
	}
	while (pos < len) {
		uint16_t reg;
		uint8_t rlen;

		if (len - pos < 3u) {
			return -2; /* truncated record header */
		}
		reg = (uint16_t)(((uint16_t)image[pos] << 8) | image[pos + 1u]);
		rlen = image[pos + 2u];
		pos += 3u;
		if (rlen == 0u) {
			if (len - pos < 2u) {
				return -2;
			}
			if (bus != NULL && bus->delay_ms != NULL) {
				bus->delay_ms(bus->ctx,
					      (uint32_t)(((uint32_t)image[pos] << 8) | image[pos + 1u]));
			}
			pos += 2u;
			st.delays++;
			continue;
		}
		if (len - pos < rlen) {
			return -2; /* truncated data */
		}
		if (bus != NULL) {
			int rc = bus->write(bus->ctx, reg, &image[pos], rlen);

			if (rc != 0) {
				return -3;
			}
		}
		pos += rlen;
		st.records++;
		st.bytes_written = (uint16_t)(st.bytes_written + rlen);
	}
	if (stats != NULL) {
		*stats = st;
	}
	return 0;
}

int adau1787_image_validate(const uint8_t *image, size_t len, struct adau1787_image_stats *stats)
{
	return walk_image(NULL, image, len, stats);
}

int adau1787_image_load(const struct adau1787_bus *bus, const uint8_t *image, size_t len,
			struct adau1787_image_stats *stats)
{
	if (bus == NULL || bus->write == NULL) {
		return -1;
	}
	return walk_image(bus, image, len, stats);
}

int adau1787_param_write(const struct adau1787_bus *bus, uint16_t reg, const uint8_t *data,
			 size_t len)
{
	if (bus == NULL || bus->write == NULL || len == 0u) {
		return -1;
	}
	return bus->write(bus->ctx, reg, data, len);
}

static void bus_delay(const struct adau1787_bus *bus, uint32_t ms)
{
	if (bus->delay_ms != NULL && ms > 0u) {
		bus->delay_ms(bus->ctx, ms);
	}
}

static int write_u8(const struct adau1787_bus *bus, uint16_t reg, uint8_t v)
{
	return bus->write(bus->ctx, reg, &v, 1u);
}

int adau1787_safemute_ramp_down(const struct adau1787_bus *bus, uint32_t step_delay_ms)
{
	uint8_t ctrl2 = ADAU1787_DAC_CTRL2_RESET;
	int rc;

	if (bus == NULL || bus->write == NULL) {
		return -1;
	}
	for (int step = 1; step <= 8; ++step) {
		/* 0 dB -> about -24 dB in 3 dB steps */
		rc = write_u8(bus, ADAU1787_REG_DAC_VOL0,
			      (uint8_t)(ADAU1787_DAC_VOL_0DB + step * 8));
		if (rc != 0) {
			return rc;
		}
		bus_delay(bus, step_delay_ms);
	}
	if (bus->read != NULL) {
		(void)bus->read(bus->ctx, ADAU1787_REG_DAC_CTRL2, &ctrl2, 1u);
	}
	rc = write_u8(bus, ADAU1787_REG_DAC_CTRL2, (uint8_t)(ctrl2 | ADAU1787_DAC0_MUTE_BIT));
	if (rc != 0) {
		return rc;
	}
	return write_u8(bus, ADAU1787_REG_DAC_VOL0, ADAU1787_DAC_VOL_0DB);
}

int adau1787_unmute_ramp_up(const struct adau1787_bus *bus, uint32_t step_delay_ms)
{
	uint8_t ctrl2 = ADAU1787_DAC_CTRL2_RESET;
	int rc;

	if (bus == NULL || bus->write == NULL) {
		return -1;
	}
	rc = write_u8(bus, ADAU1787_REG_DAC_VOL0, (uint8_t)(ADAU1787_DAC_VOL_0DB + 64));
	if (rc != 0) {
		return rc;
	}
	if (bus->read != NULL) {
		(void)bus->read(bus->ctx, ADAU1787_REG_DAC_CTRL2, &ctrl2, 1u);
	}
	rc = write_u8(bus, ADAU1787_REG_DAC_CTRL2, (uint8_t)(ctrl2 & ~ADAU1787_DAC0_MUTE_BIT));
	if (rc != 0) {
		return rc;
	}
	for (int step = 7; step >= 0; --step) {
		bus_delay(bus, step_delay_ms);
		rc = write_u8(bus, ADAU1787_REG_DAC_VOL0,
			      (uint8_t)(ADAU1787_DAC_VOL_0DB + step * 8));
		if (rc != 0) {
			return rc;
		}
	}
	return 0;
}

int adau1787_hard_mute(const struct adau1787_bus *bus)
{
	uint8_t ctrl2 = ADAU1787_DAC_CTRL2_RESET;

	if (bus == NULL || bus->write == NULL) {
		return -1;
	}
	if (bus->read != NULL) {
		(void)bus->read(bus->ctx, ADAU1787_REG_DAC_CTRL2, &ctrl2, 1u);
	}
	return write_u8(bus, ADAU1787_REG_DAC_CTRL2,
			(uint8_t)(ctrl2 | ADAU1787_DAC0_MUTE_BIT | ADAU1787_DAC1_MUTE_BIT));
}

int adau1787_dac_route_to_spt_route(uint8_t dac_route)
{
	uint8_t src = (uint8_t)(dac_route & 0x7Fu);

	if (src >= 0x20u && src <= 0x3Fu) {
		/* FastDSP 0-15 / SigmaDSP 0-15: DAC code = SPT code + 0x20 */
		return (int)(src - 0x20u);
	}
	if (src >= 0x44u && src <= 0x47u) {
		/* ADC 0-3: DAC 1000100.. -> SPT 100100.. */
		return (int)(ADAU1787_SPT_SRC_ADC0 + (src - 0x44u));
	}
	if (src >= 0x48u && src <= 0x4Fu) {
		/* DMIC 0-7: DAC 1001000.. -> SPT 101000.. */
		return (int)(0x28u + (src - 0x48u));
	}
	return -1;
}

int adau1787_route_post_mpo_tap(const struct adau1787_bus *bus, enum adau1787_diag_layout layout)
{
	uint8_t dac_route = 0u;
	int spt;
	int rc;

	if (bus == NULL || bus->write == NULL || bus->read == NULL) {
		return -1;
	}
	if (layout == ADAU1787_DIAG_OFF) {
		rc = write_u8(bus, ADAU1787_REG_SPT0_ROUTE0, 0x10u); /* reset value */
		return rc;
	}
	rc = bus->read(bus->ctx, ADAU1787_REG_DAC_ROUTE0, &dac_route, 1u);
	if (rc != 0) {
		return rc;
	}
	spt = adau1787_dac_route_to_spt_route(dac_route);
	if (spt < 0) {
		return -4;
	}
	if (layout == ADAU1787_DIAG_STEREO) {
		rc = write_u8(bus, ADAU1787_REG_SPT0_ROUTE0, ADAU1787_SPT_SRC_ADC0);
		if (rc != 0) {
			return rc;
		}
		/* Post-MPO speaker feed in slot 1 (right slot of stereo I2S). */
		return write_u8(bus, ADAU1787_REG_SPT0_ROUTE1, (uint8_t)spt);
	}
	if (layout == ADAU1787_DIAG_SLOT0_POST_MPO) {
		return write_u8(bus, ADAU1787_REG_SPT0_ROUTE0, (uint8_t)spt);
	}
	if (layout == ADAU1787_DIAG_TDM4) {
		rc = write_u8(bus, ADAU1787_REG_SPT0_ROUTE0, ADAU1787_SPT_SRC_ADC0);
		if (rc == 0) {
			rc = write_u8(bus, ADAU1787_REG_SPT0_ROUTE1, ADAU1787_SPT_SRC_ADC2);
		}
		if (rc == 0) {
			rc = write_u8(bus, ADAU1787_REG_SPT0_ROUTE2, (uint8_t)spt);
		}
		return rc;
	}
	return -1;
}

/* ======================================== Q1.23 / 5.23 Safeload & DSP Bridge */

int32_t adau1787_clamp_q1_23(int64_t val)
{
	if (val < (int64_t)SOLISONA_ADAU1787_Q1_23_MIN) {
		return (int32_t)SOLISONA_ADAU1787_Q1_23_MIN;
	}
	if (val > (int64_t)SOLISONA_ADAU1787_Q1_23_MAX) {
		return (int32_t)SOLISONA_ADAU1787_Q1_23_MAX;
	}
	return (int32_t)val;
}

int32_t adau1787_clamp_q5_23(int64_t val)
{
	if (val < (int64_t)SOLISONA_ADAU1787_Q5_23_MIN) {
		return (int32_t)SOLISONA_ADAU1787_Q5_23_MIN;
	}
	if (val > (int64_t)SOLISONA_ADAU1787_Q5_23_MAX) {
		return (int32_t)SOLISONA_ADAU1787_Q5_23_MAX;
	}
	return (int32_t)val;
}

void adau1787_pack_q23_be(int32_t q, uint8_t out[4])
{
	uint32_t u = (uint32_t)q;

	out[0] = (uint8_t)((u >> 24) & 0xFFu);
	out[1] = (uint8_t)((u >> 16) & 0xFFu);
	out[2] = (uint8_t)((u >> 8) & 0xFFu);
	out[3] = (uint8_t)(u & 0xFFu);
}

int32_t adau1787_unpack_q23_be(const uint8_t in[4])
{
	uint32_t u = ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) |
		     ((uint32_t)in[2] << 8) | (uint32_t)in[3];

	return (int32_t)u;
}

static int64_t div_round_nearest(int64_t num, int64_t den)
{
	if (num >= 0) {
		return (num + (den / 2)) / den;
	}
	return (num - (den / 2)) / den;
}

int32_t adau1787_cdb_to_gain_norm_q1_23(int32_t gain_cdb)
{
	/* Clamp hearing-aid band gain to [0.00, 45.00] dB, then normalize by 64.0 dB. */
	if (gain_cdb < 0) {
		gain_cdb = 0;
	} else if (gain_cdb > 4500) {
		gain_cdb = 4500;
	}
	/* (gain_cdb / 100.0 / 64.0) * 8388608 = gain_cdb * 32768 / 25 */
	return adau1787_clamp_q1_23(div_round_nearest((int64_t)gain_cdb * 32768LL, 25LL));
}

int32_t adau1787_dspl_to_level_norm_q1_23(uint16_t level_dspl)
{
	/* (level_dspl / 10.0 / 128.0) * 8388608 = level_dspl * 32768 / 5 */
	return adau1787_clamp_q1_23(div_round_nearest((int64_t)level_dspl * 32768LL, 5LL));
}

int32_t adau1787_cpct_to_q5_23(uint16_t ratio_cpct)
{
	/* (ratio_cpct / 100.0) * 8388608 = ratio_cpct * 2097152 / 25 */
	return adau1787_clamp_q5_23(div_round_nearest((int64_t)ratio_cpct * 2097152LL, 25LL));
}

int32_t adau1787_mpo_dspl_to_linear_q1_23(uint16_t mpo_dspl)
{
	uint16_t clamped = solisona_mpo_lock(mpo_dspl);
	uint16_t rel = (uint16_t)(clamped - SOLISONA_ADAU1787_MPO_MIN_DSPL);
	size_t idx = (size_t)(rel / 10u);
	uint16_t frac = (uint16_t)(rel % 10u);
	int32_t lo;
	int32_t hi;
	int64_t interp;

	if (idx >= (SOLISONA_ADAU1787_MPO_LUT_LEN - 1u)) {
		return (int32_t)SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23;
	}
	lo = solisona_adau1787_mpo_peak_lut_q1_23[idx];
	if (frac == 0u) {
		return lo;
	}
	hi = solisona_adau1787_mpo_peak_lut_q1_23[idx + 1u];
	interp = (int64_t)lo + div_round_nearest((int64_t)(hi - lo) * (int64_t)frac, 10LL);
	if (interp > (int64_t)SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23) {
		interp = (int64_t)SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23;
	}
	return adau1787_clamp_q1_23(interp);
}

int32_t adau1787_fine_tune_band_delta_cdb(size_t band_idx, int8_t gain_db_x2,
					  int8_t brightness_db_x2)
{
	int32_t gain_cdb;
	int32_t bright_cdb;
	int32_t weight_q23;
	int64_t tilt_cdb;

	if (band_idx >= SOLISONA_ADAU1787_NUM_BANDS) {
		return 0;
	}
	if (gain_db_x2 < SOLISONA_MIN_FINE_TUNE_X2) {
		gain_db_x2 = SOLISONA_MIN_FINE_TUNE_X2;
	} else if (gain_db_x2 > SOLISONA_MAX_FINE_TUNE_X2) {
		gain_db_x2 = SOLISONA_MAX_FINE_TUNE_X2;
	}
	if (brightness_db_x2 < SOLISONA_MIN_FINE_TUNE_X2) {
		brightness_db_x2 = SOLISONA_MIN_FINE_TUNE_X2;
	} else if (brightness_db_x2 > SOLISONA_MAX_FINE_TUNE_X2) {
		brightness_db_x2 = SOLISONA_MAX_FINE_TUNE_X2;
	}

	gain_cdb = (int32_t)gain_db_x2 * 50;
	bright_cdb = (int32_t)brightness_db_x2 * 50;
	weight_q23 = solisona_adau1787_tilt_weight_q1_23[band_idx];
	tilt_cdb = div_round_nearest((int64_t)bright_cdb * (int64_t)weight_q23,
				     (int64_t)SOLISONA_ADAU1787_Q23_SCALE);
	return gain_cdb + (int32_t)tilt_cdb;
}

uint32_t adau1787_crc32_ieee(const uint8_t *data, size_t len)
{
	uint32_t crc = 0xFFFFFFFFu;

	if (data == NULL && len > 0u) {
		return 0u;
	}
	for (size_t i = 0; i < len; ++i) {
		crc ^= (uint32_t)data[i];
		for (int b = 0; b < 8; ++b) {
			if ((crc & 1u) != 0u) {
				crc = (crc >> 1) ^ 0xEDB88320u;
			} else {
				crc >>= 1;
			}
		}
	}
	return ~crc;
}

static int32_t pack_preset_flags_word(uint8_t preset_id, uint8_t flags, int16_t pga_backoff_db_x10)
{
	uint32_t u = ((uint32_t)preset_id << 24) | ((uint32_t)flags << 16) |
		     ((uint32_t)(uint16_t)pga_backoff_db_x10);

	return (int32_t)u;
}

static uint32_t compute_bank_crc32(const struct adau1787_dsp_bank *bank)
{
	/* 8 bands * 11 words + 1 MPO word + 1 preset-flags word = 90 words = 360 bytes. */
	uint8_t wire[90u * 4u];
	size_t pos = 0u;

	for (size_t i = 0; i < SOLISONA_ADAU1787_NUM_BANDS; ++i) {
		const struct solisona_adau1787_wdrc_band_q23 *b = &bank->bands[i];

		adau1787_pack_q23_be(b->gain_soft_db_norm_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->gain_conv_db_norm_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->gain_loud_db_norm_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->kneepoint_norm_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->expansion_threshold_norm_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->compression_ratio_q5_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->expansion_ratio_q5_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->max_exp_atten_norm_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->mpo_linear_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->alpha_attack_q1_23, &wire[pos]); pos += 4u;
		adau1787_pack_q23_be(b->alpha_release_q1_23, &wire[pos]); pos += 4u;
	}
	adau1787_pack_q23_be(bank->mpo_linear_peak_q1_23, &wire[pos]); pos += 4u;
	adau1787_pack_q23_be(
		pack_preset_flags_word(bank->active_preset, bank->flags, bank->adc_pga_backoff_db_x10),
		&wire[pos]);
	pos += 4u;
	return adau1787_crc32_ieee(wire, pos);
}

int adau1787_sdsp_safeload_write(const struct adau1787_bus *bus, uint16_t param_addr,
				 const int32_t *words, size_t count)
{
	uint8_t data_buf[5u * 4u];
	uint8_t target_be[4];
	uint8_t count_be[4];
	int rc;

	if (bus == NULL || bus->write == NULL || words == NULL || count == 0u || count > 5u ||
	    param_addr < 0x0008u) {
		return ADAU1787_ERR_ARG;
	}
	for (size_t i = 0; i < count; ++i) {
		adau1787_pack_q23_be(words[i], &data_buf[i * 4u]);
	}
	/* 1. Load 1..5 big-endian 32-bit words into Safeload Data slots 0x0001..0x0005. */
	rc = bus->write(bus->ctx, ADAU1787_SDSP_SL_DATA0, data_buf, count * 4u);
	if (rc != 0) {
		return ADAU1787_ERR_BUS;
	}
	/* 2. Target parameter RAM address with datasheet Table 18 offset of -1. */
	adau1787_pack_q23_be((int32_t)(param_addr - 1u), target_be);
	rc = bus->write(bus->ctx, ADAU1787_SDSP_SL_TARGET, target_be, 4u);
	if (rc != 0) {
		return ADAU1787_ERR_BUS;
	}
	/* 3. Write word count (1..5) to 0x0007 to trigger atomic next-frame swap. */
	adau1787_pack_q23_be((int32_t)count, count_be);
	rc = bus->write(bus->ctx, ADAU1787_SDSP_SL_NUM_WORDS, count_be, 4u);
	if (rc != 0) {
		return ADAU1787_ERR_BUS;
	}
	/* Datasheet p. 45: wait >= 1 sample period (21 us @ 48 kHz) before next safeload. */
	if (bus->delay_ms != NULL) {
		bus->delay_ms(bus->ctx, 1u);
	}
	return ADAU1787_OK;
}

int adau1787_fdsp_safeload_biquad(const struct adau1787_bus *bus, uint8_t instr_idx,
				  const struct solisona_adau1787_biquad_q5_23 *bq)
{
	uint8_t coeffs[20];
	uint8_t trigger = 0x01u;
	int rc;

	if (bus == NULL || bus->write == NULL || bq == NULL || instr_idx >= 64u) {
		return ADAU1787_ERR_ARG;
	}
	adau1787_pack_q23_be(adau1787_clamp_q5_23(bq->b0), &coeffs[0]);
	adau1787_pack_q23_be(adau1787_clamp_q5_23(bq->b1), &coeffs[4]);
	adau1787_pack_q23_be(adau1787_clamp_q5_23(bq->b2), &coeffs[8]);
	adau1787_pack_q23_be(adau1787_clamp_q5_23(bq->a1_sigma), &coeffs[12]);
	adau1787_pack_q23_be(adau1787_clamp_q5_23(bq->a2_sigma), &coeffs[16]);

	rc = bus->write(bus->ctx, ADAU1787_FDSP_SL_ADDR, &instr_idx, 1u);
	if (rc != 0) {
		return ADAU1787_ERR_BUS;
	}
	rc = bus->write(bus->ctx, ADAU1787_FDSP_SL_P0_3, coeffs, sizeof(coeffs));
	if (rc != 0) {
		return ADAU1787_ERR_BUS;
	}
	rc = bus->write(bus->ctx, ADAU1787_FDSP_SL_UPDATE, &trigger, 1u);
	if (rc != 0) {
		return ADAU1787_ERR_BUS;
	}
	return ADAU1787_OK;
}

static int safeload_biquad_sdsp(const struct adau1787_bus *bus, uint16_t base_addr,
				const struct solisona_adau1787_biquad_q5_23 *bq)
{
	int32_t words[5] = {
		adau1787_clamp_q5_23(bq->b0),
		adau1787_clamp_q5_23(bq->b1),
		adau1787_clamp_q5_23(bq->b2),
		adau1787_clamp_q5_23(bq->a1_sigma),
		adau1787_clamp_q5_23(bq->a2_sigma),
	};

	return adau1787_sdsp_safeload_write(bus, base_addr, words, 5u);
}

int adau1787_load_filterbank_safeload(const struct adau1787_bus *bus)
{
	int rc;

	if (bus == NULL || bus->write == NULL) {
		return ADAU1787_ERR_ARG;
	}
	rc = safeload_biquad_sdsp(bus, SOLISONA_ADAU1787_PARAM_HPF_BASE,
				  &solisona_adau1787_hpf_100hz[0]);
	if (rc != ADAU1787_OK) {
		return rc;
	}
	for (size_t c = 0; c < SOLISONA_ADAU1787_NUM_CROSSOVERS; ++c) {
		for (size_t s = 0; s < 2u; ++s) {
			uint16_t lp_addr = (uint16_t)(SOLISONA_ADAU1787_PARAM_LR4_LP_BASE +
						      (c * 2u + s) * 5u);
			uint16_t hp_addr = (uint16_t)(SOLISONA_ADAU1787_PARAM_LR4_HP_BASE +
						      (c * 2u + s) * 5u);

			rc = safeload_biquad_sdsp(bus, lp_addr, &solisona_adau1787_lr4_lp[c][s]);
			if (rc != ADAU1787_OK) {
				return rc;
			}
			rc = safeload_biquad_sdsp(bus, hp_addr, &solisona_adau1787_lr4_hp[c][s]);
			if (rc != ADAU1787_OK) {
				return rc;
			}
		}
	}
	return ADAU1787_OK;
}

int adau1787_build_dsp_bank_from_preset(uint8_t preset_id, struct adau1787_dsp_bank *bank)
{
	const struct solisona_adau1787_preset_q23 *p;

	if (bank == NULL || preset_id >= SOLISONA_ADAU1787_NUM_PRESETS) {
		return ADAU1787_ERR_ARG;
	}
	p = &solisona_adau1787_presets[preset_id];
	memset(bank, 0, sizeof(*bank));
	bank->reg_map_version = SOLISONA_ADAU1787_REG_MAP_VERSION;
	bank->active_preset = p->preset_id;
	bank->flags = p->flags;
	bank->adc_pga_backoff_db_x10 = p->adc_pga_backoff_db_x10;
	bank->mpo_applied_dspl = solisona_mpo_lock(p->mpo.mpo_db_spl_x10);
	bank->mpo_clamped = (p->mpo.mpo_db_spl_x10 > SOLISONA_ADAU1787_MPO_MAX_DSPL);
	bank->mpo_linear_peak_q1_23 = p->mpo.mpo_linear_peak_q1_23;
	if (bank->mpo_linear_peak_q1_23 > SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23) {
		bank->mpo_linear_peak_q1_23 = SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23;
		bank->mpo_clamped = true;
	}
	memcpy(bank->bands, p->bands, sizeof(bank->bands));
	bank->crc32 = compute_bank_crc32(bank);
	return ADAU1787_OK;
}

static int32_t tone_offset_for_band_cdb(size_t band_idx, const int8_t tone_db[3])
{
	/* Bands 0-1: bass, bands 2-4: speech, bands 5-7: treble. */
	if (band_idx <= 1u) {
		return (int32_t)tone_db[0] * 100;
	}
	if (band_idx <= 4u) {
		return (int32_t)tone_db[1] * 100;
	}
	return (int32_t)tone_db[2] * 100;
}

int adau1787_build_dsp_bank(const struct solisona_device *dev, struct adau1787_dsp_bank *bank)
{
	uint8_t preset_id;
	const struct solisona_adau1787_preset_q23 *p;
	uint16_t raw_mpo;
	uint16_t applied_mpo;

	if (dev == NULL || bank == NULL) {
		return ADAU1787_ERR_ARG;
	}
	preset_id = (dev->active_preset < SOLISONA_ADAU1787_NUM_PRESETS) ? dev->active_preset : 0u;
	p = &solisona_adau1787_presets[preset_id];
	(void)adau1787_build_dsp_bank_from_preset(preset_id, bank);

	/* Live beamformer & feedback flags from device state. */
	if (dev->beam_cardioid) {
		bank->flags |= SOLISONA_PRESET_FLAG_BEAM_CARDIOID;
	} else {
		bank->flags &= (uint8_t)~SOLISONA_PRESET_FLAG_BEAM_CARDIOID;
	}

	/* Hard MPO clamp <= 110.0 dB SPL (never exceeded). */
	raw_mpo = dev->mpo_requested_dspl;
	applied_mpo = solisona_device_mpo_applied(dev);
	bank->mpo_clamped = (raw_mpo > SOLISONA_ADAU1787_MPO_MAX_DSPL);
	bank->mpo_applied_dspl = applied_mpo;
	bank->mpo_linear_peak_q1_23 = adau1787_mpo_dspl_to_linear_q1_23(applied_mpo);

	if (dev->fitting_loaded) {
		int32_t vol_cdb = (int32_t)dev->volume_trim_db * 100;

		for (size_t i = 0; i < SOLISONA_ADAU1787_NUM_BANDS; ++i) {
			const struct solisona_band *fb = &dev->fitting.bands[i];
			struct solisona_adau1787_wdrc_band_q23 *out = &bank->bands[i];
			int32_t delta_cdb = vol_cdb + tone_offset_for_band_cdb(i, dev->tone_db) +
					    adau1787_fine_tune_band_delta_cdb(
						    i, dev->fine_tune_gain_db_x2,
						    dev->fine_tune_brightness_db_x2);
			uint16_t band_mpo = fb->band_mpo_dspl;

			if (band_mpo > SOLISONA_ADAU1787_MPO_MAX_DSPL) {
				band_mpo = SOLISONA_ADAU1787_MPO_MAX_DSPL;
				bank->mpo_clamped = true;
			}
			if (band_mpo > applied_mpo) {
				band_mpo = applied_mpo;
			}
			out->gain_soft_db_norm_q1_23 =
				adau1787_cdb_to_gain_norm_q1_23((int32_t)fb->gain_50_cdb + delta_cdb);
			out->gain_conv_db_norm_q1_23 =
				adau1787_cdb_to_gain_norm_q1_23((int32_t)fb->gain_65_cdb + delta_cdb);
			out->gain_loud_db_norm_q1_23 =
				adau1787_cdb_to_gain_norm_q1_23((int32_t)fb->gain_80_cdb + delta_cdb);
			out->kneepoint_norm_q1_23 =
				adau1787_dspl_to_level_norm_q1_23(fb->kneepoint_dspl);
			out->expansion_threshold_norm_q1_23 =
				adau1787_dspl_to_level_norm_q1_23(dev->fitting.expansion_threshold_dspl);
			out->compression_ratio_q5_23 = adau1787_cpct_to_q5_23(fb->ratio_cpct);
			out->mpo_linear_q1_23 = adau1787_mpo_dspl_to_linear_q1_23(band_mpo);
			/* Preset ballistics & expansion mode (e.g. Music headroom vs Speech). */
			out->alpha_attack_q1_23 = p->alpha_attack_q1_23;
			out->alpha_release_q1_23 = p->alpha_release_q1_23;
			out->expansion_enabled = (p->flags & SOLISONA_PRESET_FLAG_EXPANSION) != 0u;
		}
	}

	bank->crc32 = compute_bank_crc32(bank);
	return ADAU1787_OK;
}

int adau1787_apply_dsp_bank(const struct adau1787_bus *bus, const struct solisona_device *dev,
			    const struct adau1787_dsp_bank *bank)
{
	int rc;
	int32_t tail_words[2];

	if (bus == NULL || bus->write == NULL || dev == NULL || bank == NULL) {
		return ADAU1787_ERR_ARG;
	}
	if (dev->fault_active) {
		(void)adau1787_hard_mute(bus);
		return ADAU1787_ERR_FAULT;
	}
	/* Safety Gate 1: Hard MPO <= 110.0 dB SPL check before any I2C write. */
	if (bank->mpo_applied_dspl > SOLISONA_ADAU1787_MPO_MAX_DSPL ||
	    bank->mpo_linear_peak_q1_23 > SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23) {
		(void)adau1787_hard_mute(bus);
		return ADAU1787_ERR_MPO_EXCEEDED;
	}
	/* Safety Gate 2: Mandatory IEC 711 coupler calibration before writing live gains/MPO. */
	if (!dev->calibration_valid) {
		(void)adau1787_hard_mute(bus);
		return ADAU1787_ERR_UNCALIBRATED;
	}

	for (size_t i = 0; i < SOLISONA_ADAU1787_NUM_BANDS; ++i) {
		const struct solisona_adau1787_wdrc_band_q23 *b = &bank->bands[i];
		uint16_t base = (uint16_t)(SOLISONA_ADAU1787_PARAM_WDRC_BASE +
					   i * SOLISONA_ADAU1787_PARAM_WDRC_STRIDE);
		int32_t band_mpo_q23 = b->mpo_linear_q1_23;
		int32_t w0[5];
		int32_t w1[5];
		int32_t w2[1];

		if (band_mpo_q23 > SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23) {
			(void)adau1787_hard_mute(bus);
			return ADAU1787_ERR_MPO_EXCEEDED;
		}
		w0[0] = adau1787_clamp_q1_23(b->gain_soft_db_norm_q1_23);
		w0[1] = adau1787_clamp_q1_23(b->gain_conv_db_norm_q1_23);
		w0[2] = adau1787_clamp_q1_23(b->gain_loud_db_norm_q1_23);
		w0[3] = adau1787_clamp_q1_23(b->kneepoint_norm_q1_23);
		w0[4] = adau1787_clamp_q1_23(b->expansion_threshold_norm_q1_23);
		rc = adau1787_sdsp_safeload_write(bus, base, w0, 5u);
		if (rc != ADAU1787_OK) {
			return rc;
		}

		w1[0] = adau1787_clamp_q5_23(b->compression_ratio_q5_23);
		w1[1] = adau1787_clamp_q5_23(b->expansion_ratio_q5_23);
		w1[2] = adau1787_clamp_q1_23(b->max_exp_atten_norm_q1_23);
		w1[3] = adau1787_clamp_q1_23(band_mpo_q23);
		w1[4] = adau1787_clamp_q1_23(b->alpha_attack_q1_23);
		rc = adau1787_sdsp_safeload_write(bus, (uint16_t)(base + 5u), w1, 5u);
		if (rc != ADAU1787_OK) {
			return rc;
		}

		w2[0] = adau1787_clamp_q1_23(b->alpha_release_q1_23);
		rc = adau1787_sdsp_safeload_write(bus, (uint16_t)(base + 10u), w2, 1u);
		if (rc != ADAU1787_OK) {
			return rc;
		}
	}

	tail_words[0] = adau1787_clamp_q1_23(bank->mpo_linear_peak_q1_23);
	tail_words[1] = pack_preset_flags_word(bank->active_preset, bank->flags,
					       bank->adc_pga_backoff_db_x10);
	return adau1787_sdsp_safeload_write(bus, SOLISONA_ADAU1787_PARAM_MPO_PEAK, tail_words, 2u);
}

int adau1787_unmute_gated(const struct adau1787_bus *bus, const struct solisona_device *dev,
			  uint32_t step_delay_ms)
{
	if (bus == NULL || dev == NULL) {
		return ADAU1787_ERR_ARG;
	}
	if (dev->fault_active) {
		(void)adau1787_hard_mute(bus);
		return ADAU1787_ERR_FAULT;
	}
	if (solisona_device_mpo_applied(dev) > SOLISONA_ADAU1787_MPO_MAX_DSPL) {
		(void)adau1787_hard_mute(bus);
		return ADAU1787_ERR_MPO_EXCEEDED;
	}
	if (!dev->calibration_valid || !solisona_device_output_allowed(dev)) {
		(void)adau1787_hard_mute(bus);
		return ADAU1787_ERR_UNCALIBRATED;
	}
	return adau1787_unmute_ramp_up(bus, step_delay_ms);
}

int solisona_dsp_sync_work(struct solisona_device *dev, const struct adau1787_bus *bus,
			   struct adau1787_dsp_bank *out_bank)
{
	struct adau1787_dsp_bank bank;
	int rc;

	if (dev == NULL || bus == NULL) {
		return ADAU1787_ERR_ARG;
	}
	rc = adau1787_build_dsp_bank(dev, &bank);
	if (rc != ADAU1787_OK) {
		return rc;
	}
	dev->dsp_reg_map_version = bank.reg_map_version;
	dev->dsp_bank_crc32 = bank.crc32;
	dev->dsp_mpo_clamped = bank.mpo_clamped;
	if (out_bank != NULL) {
		*out_bank = bank;
	}

	if (dev->dsp_reload_fitting || dev->dsp_update_mpo || !dev->dsp_synced) {
		rc = adau1787_apply_dsp_bank(bus, dev, &bank);
		if (rc == ADAU1787_OK) {
			dev->dsp_synced = true;
			dev->dsp_reload_fitting = false;
			dev->dsp_update_mpo = false;
		} else {
			dev->dsp_synced = false;
		}
		return rc;
	}
	return ADAU1787_OK;
}
