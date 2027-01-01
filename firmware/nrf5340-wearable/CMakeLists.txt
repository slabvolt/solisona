# Solisona Stage 2 nRF5340 wearable firmware (Zephyr / nRF Connect SDK sysbuild).
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Multi-image sysbuild (app + signed MCUboot + cpunet ipc_radio):
#   west build -b nrf5340_audio_dk/nrf5340/cpuapp --sysbuild -p always firmware/nrf5340-wearable
#
# Host tests for the portable C11 core: see README.md and the Makefile.

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(solisona_nrf5340_wearable C)

target_sources(app PRIVATE
  src/main.c
  src/solisona_gatt_codec.c
  src/solisona_gatt_service.c
  src/adau1787_loader.c
  src/hap_binaural.c
  src/imu_gestures.c
)

target_include_directories(app PRIVATE src include)
