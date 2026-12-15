/* Copyright 2026 The ChromiumOS Authors
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 *
 * Thermal halt debounce and the record of what tripped it
 */

#ifndef __CROS_EC_THERMAL_HALT_H
#define __CROS_EC_THERMAL_HALT_H

#include "common.h"

#include <stdint.h>

/*
 * A single wrong byte from a sensor read puts one reading over its limit;
 * real heat cannot come and go within a pass.
 */
#define THERMAL_HALT_PASSES 3

#define THERMAL_HALT_SENSORS 5

/* Temperatures in degrees C, clamped to 0..255 */
struct thermal_halt_record {
	/* Halts since the record was created, saturating */
	uint8_t trips;
	uint8_t trip_sensor;
	/* The last reading of every sensor with a halt limit, at the last halt */
	uint8_t trip_temps[THERMAL_HALT_SENSORS];
	/* Over-limit streaks shorter than THERMAL_HALT_PASSES, saturating */
	uint8_t spikes;
	uint8_t spike_sensor;
	/* The highest reading of the last such streak */
	uint8_t spike_temp;
	uint8_t spike_passes;
} __packed;

BUILD_ASSERT(sizeof(struct thermal_halt_record) == 11);

/* The record is kept across EC resets and hibernation */
int thermal_halt_load(struct thermal_halt_record *record);
void thermal_halt_store(const struct thermal_halt_record *record);

#endif /* __CROS_EC_THERMAL_HALT_H */
