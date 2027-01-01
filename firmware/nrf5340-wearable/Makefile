# Host build for the portable C11 core (no Zephyr needed).
# SPDX-License-Identifier: AGPL-3.0-or-later
CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror
CORE = src/solisona_gatt_codec.c src/adau1787_loader.c src/imu_gestures.c

.PHONY: test clean
test:
	$(CC) $(CFLAGS) -Isrc -Iinclude tests/test_nrf5340_codecs.c $(CORE) -o test_nrf5340_codecs
	./test_nrf5340_codecs

clean:
	rm -f test_nrf5340_codecs
