/*
 * Solisona ADAU1787 control-port framing and loader. Portable C11.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include "adau1787_loader.h"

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
