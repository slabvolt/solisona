/*
 * Solisona ADAU1787 control-port framing, register-image boot loader,
 * SafeMute ramp and post-MPO diagnostic tap. Portable C11, no Zephyr dependency.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Framing from the ADAU1787 datasheet (Rev. A):
 *   I2C: [7-bit addr 0x28 + R/W] [subaddr 15:8] [subaddr 7:0] [data...]
 *   SPI: [0000000, R/W] [subaddr 15:8] [subaddr 7:0] [0x00 dummy] [data...]
 * Register facts used:
 *   DAC_CTRL2  0xC03B reset 0xC4: bit7 DAC1_MUTE, bit6 DAC0_MUTE (muted at reset)
 *   DAC_VOL0   0xC03C reset 0x40 (0 dB), +24..-71.25 dB in 0.375 dB steps
 *   DAC_ROUTE0 0xC03E reset 0x00: bits[6:0] DAC0_ROUTE
 *   SPT0_ROUTE0 0xC0B7 reset 0x10: bits[5:0] slot 0 source
 */
#ifndef SOLISONA_ADAU1787_LOADER_H
#define SOLISONA_ADAU1787_LOADER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ADAU1787_I2C_ADDR_7BIT 0x28u

#define ADAU1787_REG_DAC_CTRL2 0xC03Bu
#define ADAU1787_REG_DAC_VOL0 0xC03Cu
#define ADAU1787_REG_DAC_ROUTE0 0xC03Eu
#define ADAU1787_REG_SPT0_ROUTE0 0xC0B7u
#define ADAU1787_REG_SPT0_ROUTE1 0xC0B8u
#define ADAU1787_REG_SPT0_ROUTE2 0xC0B9u

#define ADAU1787_DAC_CTRL2_RESET 0xC4u
#define ADAU1787_DAC0_MUTE_BIT (1u << 6)
#define ADAU1787_DAC1_MUTE_BIT (1u << 7)
#define ADAU1787_DAC_VOL_0DB 0x40u
#define ADAU1787_SPT_ROUTE_NONE 0x3Fu

/* Bus abstraction: return 0 on success, negative on error. */
struct adau1787_bus {
	int (*write)(void *ctx, uint16_t reg, const uint8_t *data, size_t len);
	int (*read)(void *ctx, uint16_t reg, uint8_t *data, size_t len);
	void (*delay_ms)(void *ctx, uint32_t ms);
	void *ctx;
};

/* Frame builders. Return total bytes written to out, or -1 if cap too small / bad args. */
int adau1787_i2c_frame_write(uint8_t addr7, uint16_t reg, const uint8_t *data, size_t len,
			     uint8_t *out, size_t cap);
/* I2C read, phase 1: address byte with R/W = 0 followed by the 2-byte subaddress.
 * Phase 2 is a repeated start with the address byte R/W = 1, then the data clocks. */
int adau1787_i2c_frame_read_subaddr(uint8_t addr7, uint16_t reg, uint8_t *out, size_t cap);
int adau1787_spi_frame_write(uint16_t reg, const uint8_t *data, size_t len, uint8_t *out,
			     size_t cap);
int adau1787_spi_frame_read_header(uint16_t reg, uint8_t *out, size_t cap);

/* Register image: sequence of records [addr_hi][addr_lo][len][data...], len >= 1.
 * Optional delay records use len == 0 followed by [delay_ms_hi][delay_ms_lo]. */
struct adau1787_image_stats {
	uint16_t records;
	uint16_t bytes_written;
	uint16_t delays;
};

/* Validate without touching the bus. */
int adau1787_image_validate(const uint8_t *image, size_t len, struct adau1787_image_stats *stats);
/* Load an image. Stops at the first bus error. */
int adau1787_image_load(const struct adau1787_bus *bus, const uint8_t *image, size_t len,
			struct adau1787_image_stats *stats);

/* Runtime parameter write (single register or burst). */
int adau1787_param_write(const struct adau1787_bus *bus, uint16_t reg, const uint8_t *data,
			 size_t len);

/* SafeMute ramp: step DAC0_VOL down in 3 dB steps (8 codes of 0.375 dB), then set
 * DAC0_MUTE. Leaves DAC0_VOL restored to 0 dB while muted, so level control stays
 * before the routing point (in-ear-signal-recording.md, Tap 1). */
int adau1787_safemute_ramp_down(const struct adau1787_bus *bus, uint32_t step_delay_ms);
/* Unmute ramp: clear DAC0_MUTE at minimum volume, ramp up to 0 dB.
 * The caller MUST have checked solisona_device_output_allowed() first. */
int adau1787_unmute_ramp_up(const struct adau1787_bus *bus, uint32_t step_delay_ms);
/* Hard mute without ramp (fault path pairs this with DSP_PD_N low). */
int adau1787_hard_mute(const struct adau1787_bus *bus);

/* Translate a 7-bit DAC_ROUTE0 source code into the 6-bit serial-port slot code
 * for the same internal channel. Returns -1 if the source cannot be routed to a
 * serial-port output (serial-port inputs, input ASRCs). */
int adau1787_dac_route_to_spt_route(uint8_t dac_route);

enum adau1787_diag_layout {
	ADAU1787_DIAG_OFF = 0,
	ADAU1787_DIAG_STEREO = 1, /* slot 0 raw front (ADC0), slot 1 post-MPO */
	ADAU1787_DIAG_TDM4 = 2,   /* slot 0 raw front, slot 1 raw rear (ADC2), slot 2 post-MPO */
	ADAU1787_DIAG_SLOT0_POST_MPO = 3, /* slot 0 (SPT0_ROUTE0, 0xC0B7) = post-MPO only */
};

#define ADAU1787_SPT_SRC_ADC0 0x24u
#define ADAU1787_SPT_SRC_ADC2 0x26u

/* Route the post-MPO speaker feed (whatever feeds DAC0) to a serial-port 0 slot,
 * plus raw mic taps, for diagnostic recording. Reads DAC_ROUTE0 first. */
int adau1787_route_post_mpo_tap(const struct adau1787_bus *bus, enum adau1787_diag_layout layout);

#ifdef __cplusplus
}
#endif

#endif /* SOLISONA_ADAU1787_LOADER_H */
